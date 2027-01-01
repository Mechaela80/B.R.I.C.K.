/**
 * @file Head.cpp
 * @layer Hardware drivers
 * @brief Draw the face off-screen and move the neck gently between poses.
 * @conventions Positive tilt increases pulse width. Check direction before fitting the horn.
 */
#include "Head.h"
#include "EyeRenderer.h"
#include "PinMap.h"
#include <Adafruit_ST7789.h>
#include <driver/touch_sens.h>

namespace Head
{
    Adafruit_ST7789 panel(&SPI, Pins::CS, Pins::DC, Pins::RESET);
    GFXcanvas16 face(240, 240);
    EyeRenderer eyes(face);
    Touch pad;
    uint32_t reading, baseline, until;
    String feeling = "calm";
    int strength = 45, target, direction, lastSide, sameSideCount;
    bool moving;
    constexpr int CENTER_US = 1500, RANGE_US = 380;
    constexpr uint16_t CYAN = 0x37bf, GOLD = 0xfe26;
    uint16_t eyeColor = CYAN;
    int lastStyle = -1;
    String lastHex;

    uint16_t parseHex565(const char *hex)
    {
        if (!hex || hex[0] != '#' || strlen(hex) != 7)
            return CYAN;
        auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            if (c >= 'A' && c <= 'F')
                return c - 'A' + 10;
            return -1;
        };
        int vals[6];
        for (int i = 0; i < 6; ++i)
        {
            vals[i] = nibble(hex[i + 1]);
            if (vals[i] < 0)
                return CYAN;
        }
        uint8_t r = (vals[0] << 4) | vals[1];
        uint8_t g = (vals[2] << 4) | vals[3];
        uint8_t b = (vals[4] << 4) | vals[5];
        return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
    }

    void setAppearance(int style, const char *hexColor)
    {
        int clamped = constrain(style, 0, int(Eyes::Style::COUNT) - 1);
        if (clamped != lastStyle)
        {
            lastStyle = clamped;
            eyes.setStyle(static_cast<Eyes::Style>(clamped));
        }
        String h = hexColor ? String(hexColor) : String("#33f7ff");
        if (h != lastHex)
        {
            lastHex = h;
            eyeColor = parseHex565(h.c_str());
        }
    }

    // Arduino 4.0's touchRead() returns zero on this build. S3 channel 3 is GPIO3.
    touch_channel_handle_t channel;
    uint32_t readPad()
    {
        uint32_t value = 0;
        if (!channel || touch_channel_read_data(channel, TOUCH_CHAN_DATA_TYPE_SMOOTH, &value) != ESP_OK)
            return 0;
        return value;
    }

    void beginPad()
    {
        touch_sensor_handle_t controller;
        static touch_sensor_sample_config_t sample =
            TOUCH_SENSOR_V2_DEFAULT_SAMPLE_CONFIG(500, TOUCH_VOLT_LIM_L_0V5, TOUCH_VOLT_LIM_H_2V2);
        touch_sensor_config_t config = TOUCH_SENSOR_DEFAULT_BASIC_CONFIG(1, &sample);
        touch_sensor_filter_config_t filter = TOUCH_SENSOR_DEFAULT_FILTER_CONFIG();
        touch_channel_config_t padConfig = TOUCH_CHANNEL_DEFAULT_CONFIG();
        if (touch_sensor_new_controller(&config, &controller) != ESP_OK ||
            touch_sensor_config_filter(controller, &filter) != ESP_OK ||
            touch_sensor_new_channel(controller, Pins::TOUCH, &padConfig, &channel) != ESP_OK ||
            touch_sensor_enable(controller) != ESP_OK ||
            touch_sensor_start_continuous_scanning(controller) != ESP_OK)
        {
            channel = nullptr;
            return;
        }
        delay(50);
        int valid = 0;
        for (int i = 0; i < 16; ++i)
        {
            uint32_t value = readPad();
            if (value)
            {
                baseline += value;
                ++valid;
            }
            delay(5);
        }
        if (valid)
            baseline /= valid;
    }

    void begin()
    {
        pinMode(Pins::LED, OUTPUT);
        pinMode(Pins::BOOT, INPUT_PULLUP);
        SPI.begin(Pins::SCK, -1, Pins::MOSI, Pins::CS);
        panel.init(240, 240);
        panel.setRotation(2); // 180 degrees
        panel.fillScreen(0);
        ledcAttach(Pins::BACKLIGHT, 5000, 8);
        eyes.begin();
        beginPad();
    }

    Gesture touch()
    {
        reading = readPad();
        if (!baseline)
            baseline = reading;
        bool pressed = baseline && reading > baseline * (pad.down ? 112 : 120) / 100;
        if (!pressed && reading)
            baseline = (baseline * 127 + reading) / 128;
        // BOOT doubles as a physical fallback once startup has finished.
        return pad.update(pressed || digitalRead(Pins::BOOT) == LOW, millis());
    }

    void motion(bool enabled)
    {
        if (enabled == moving)
            return;
        if (enabled)
            moving = ledcAttach(Pins::SERVO, 50, 14);
        else
        {
            ledcDetach(Pins::SERVO);
            pinMode(Pins::SERVO, INPUT);
            moving = false;
        }
    }

    int balanceDir(int dir)
    {
        if (dir == 0)
            return 0;
        if (dir == lastSide)
        {
            if (++sameSideCount >= 2)
            {
                dir = -dir;
                sameSideCount = 1;
            }
        }
        else
            sameSideCount = 1;
        lastSide = dir;
        return dir;
    }

    void react(String emotion, int intensity, int tilt)
    {
        feeling = emotion;
        strength = constrain(intensity, 0, 100);
        int dir = balanceDir(constrain(tilt, -1, 1));
        if (dir != 0)
            direction = dir;
        int amp = RANGE_US * (30 + strength * 70 / 100) / 100;
        target = dir * amp;
        until = millis() + 2200;
    }

    void line(String text, int y, int size, uint16_t color)
    {
        face.setTextSize(size);
        face.setTextColor(color);
        face.setCursor(120 - text.length() * 3 * size, y);
        face.print(text);
    }

    void render(Mode mode, const String &message, bool muted, int brightness,
                const String &setupPassword)
    {
        static uint32_t last, glance, gazeAt, beatDur = 1800, holdDur = 1000, gazeDur = 2200;
        static float look, pulse;
        static int beatAmp = 0, gazeY = 0;
        uint32_t now = millis();
        if (now - last < 33)
            return;
        last = now;
        bool asleep = mode == Mode::Sleep;
        bool active = mode == Mode::Speak || mode == Mode::Listen;
        bool offline = mode == Mode::Offline;
        bool posing = int32_t(until - now) > 0 && !offline;
        bool lively = feeling == "happy" || feeling == "love" || strength >= 70;
        bool inquisitive = feeling == "skeptical";
        bool calmTone = feeling == "calm" && strength < 45;
        if (now - glance >= beatDur)
        {
            glance = now;
            if (mode == Mode::Speak)
            {
                int prevDir = direction;
                int roll = random(100);
                if (calmTone)
                {
                    direction = balanceDir(roll < 45 ? 0 : (roll < 72 ? 1 : -1));
                    beatAmp = RANGE_US * random(20, 46) / 100;
                    beatDur = random(1800, 2800);
                    holdDur = beatDur * 55 / 100;
                }
                else if (inquisitive)
                {
                    direction = balanceDir(
                        roll < 20 ? 0 : (prevDir != 0 && roll < 75 ? -prevDir : (roll & 1 ? 1 : -1)));
                    beatAmp = RANGE_US * random(45, 90) / 100;
                    beatDur = random(1600, 2400);
                    holdDur = beatDur * 65 / 100;
                }
                else if (lively)
                {
                    direction = balanceDir(
                        roll < 15 ? 0 : (prevDir != 0 && roll < 80 ? -prevDir : (roll & 1 ? 1 : -1)));
                    // Mix subtle nods with wider expressive tilts for natural variation.
                    int pct = random(100) < 40 ? random(28, 52) : random(70, 101);
                    beatAmp = RANGE_US * pct / 100;
                    beatDur = random(1100, 2000);
                    holdDur = beatDur * 65 / 100;
                }
                else
                {
                    direction = balanceDir(
                        roll < 25 ? 0 : (prevDir != 0 && roll < 75 ? -prevDir : (roll & 1 ? 1 : -1)));
                    int pct = random(100) < 50 ? random(25, 50) : random(55, 88);
                    beatAmp = RANGE_US * pct / 100;
                    beatDur = random(1400, 2400);
                    holdDur = beatDur * 60 / 100;
                }
            }
            else if (mode == Mode::Listen)
            {
                direction = balanceDir(random(-1, 2));
                beatAmp = RANGE_US * random(20, 46) / 100;
                beatDur = random(2200, 3400);
                holdDur = random(800, 1300);
            }
            else
            {
                direction = 0;
                beatAmp = 0;
                beatDur = 2400;
                holdDur = 0;
            }
        }
        int idleTilt = (active && now - glance < holdDur) ? direction * beatAmp : 0;
        int goal = posing ? target : idleTilt;
        float ease = calmTone ? 0.08f : (lively ? 0.15f : 0.12f);
        pulse += (goal - pulse) * ease;
        if (moving)
            ledcWrite(Pins::SERVO, int((CENTER_US + pulse) * 16384 / 20000));
        digitalWrite(Pins::LED,
                     mode == Mode::Listen
                         ? HIGH
                         : (now % (mode == Mode::Speak ? 600 : mode == Mode::Offline ? 240 : 3000) < 85));
        // Full brightness during setup; keep sleep at the configured brightness without dimming.
        int duty = brightness * (200 - brightness) * 255 / 10000;
        ledcWrite(Pins::BACKLIGHT, mode == Mode::Setup ? 255 : duty);

        face.fillScreen(0);
        // Keep all steps visible while the owner switches between phone settings and browser.
        if (mode == Mode::Setup && message.isEmpty() && setupPassword.length())
        {
            int h = now % 4350 < 125 ? 4 : 20;
            for (int x : {92, 136})
                face.fillRoundRect(x, 20 - h / 2, 12, h, 6, CYAN);
            line("1. On your phone", 39, 2, 0xffff);
            line("Settings > Wi-Fi", 59, 2, CYAN);
            line("2. Join network", 84, 2, 0xffff);
            line("BRICK Setup", 104, 3, GOLD);
            line("Wi-Fi password", 134, 2, 0xffff);
            line(setupPassword, 154, 3, GOLD);
            line("3. In browser open", 187, 2, 0xffff);
            line("brick.local", 207, 3, CYAN);
            if (muted)
                line("MIC OFF", 1, 1, GOLD);
            if (face.getBuffer())
                panel.drawRGBBitmap(0, 0, face.getBuffer(), 240, 240);
            return;
        }
        look += ((asleep ? 0 : direction * 12) - look) * 0.2f;
        if (now - gazeAt >= gazeDur)
        {
            gazeAt = now;
            gazeDur = random(1600, 3200);
            gazeY = asleep ? 3 : (offline ? 2 : random(-4, 4));
        }
        Eyes::Mood targetMood = Eyes::Mood::NEUTRAL;
        if (offline)
            targetMood = Eyes::Mood::SAD;
        else if (asleep)
            targetMood = Eyes::Mood::SLEEPY;
        else if (posing)
        {
            if (feeling == "happy")
                targetMood = Eyes::Mood::HAPPY;
            else if (feeling == "sad")
                targetMood = Eyes::Mood::SAD;
            else if (feeling == "angry")
                targetMood = Eyes::Mood::ANGRY;
            else if (feeling == "surprised")
                targetMood = Eyes::Mood::SURPRISED;
            else if (feeling == "sleepy")
                targetMood = Eyes::Mood::SLEEPY;
            else if (feeling == "focused")
                targetMood = Eyes::Mood::FOCUSED;
            else if (feeling == "skeptical" || feeling == "confused")
                targetMood = Eyes::Mood::CONFUSED;
            else
                targetMood = Eyes::Mood::NEUTRAL;
        }
        else if (mode == Mode::Think)
            targetMood = Eyes::Mood::FOCUSED;

        eyes.setMood(targetMood);
        eyes.setColor(muted ? GOLD : eyeColor);
        int8_t lookX = asleep || offline ? 0 : int8_t(constrain(direction * 9, -12, 12));
        eyes.lookAt(lookX, int8_t(gazeY));
        eyes.update(now);

        int16_t eyeCenterY = int16_t((mode == Mode::Setup ? 54 : 97) + 4.0f * sinf(now / 690.f));
        if (posing && feeling == "love")
        {
            for (int side : {-1, 1})
            {
                int x = 120 + side * 49 + int(look);
                int y = eyeCenterY;
                face.fillCircle(x - 12, y - 8, 15, 0xfa0a);
                face.fillCircle(x + 12, y - 8, 15, 0xfa0a);
                face.fillTriangle(x - 25, y, x + 25, y, x, y + 30, 0xfa0a);
            }
        }
        else
            eyes.draw(eyeCenterY);
        if (offline)
        {
            face.drawCircle(120, 144, 13, GOLD);
            face.drawLine(108, 132, 132, 156, GOLD);
        }
        if (mode == Mode::Think)
            for (int i = 0; i < 3; ++i)
                face.fillCircle(96 + i * 24, 156, now / 260 % 3 == i ? 7 : 3, CYAN);
        int y = mode == Mode::Setup ? 93 : 173;
        int start = 0;
        while (start < int(message.length()) && y < 224)
        {
            int end = message.indexOf('\n', start);
            bool wrap = end < 0 || end - start >= 19;
            if (wrap)
                end = start + 19;
            line(message.substring(start, end), y, 2, GOLD);
            start = end + (wrap ? 0 : 1);
            y += 23;
        }
        if (muted)
            line("MIC OFF", 7, 1, GOLD);
        if (face.getBuffer())
            panel.drawRGBBitmap(0, 0, face.getBuffer(), 240, 240);
    }
} // namespace Head
