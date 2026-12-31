/**
 * @file Head.cpp
 * @layer Hardware drivers
 * @brief Draw the face off-screen and move the neck gently between poses.
 * @conventions Positive tilt increases pulse width. Check direction before fitting the horn.
 */
#include "Head.h"
#include "PinMap.h"
#include <Adafruit_ST7789.h>
#include <driver/touch_sens.h>

namespace Head
{
    Adafruit_ST7789 panel(&SPI, Pins::CS, Pins::DC, Pins::RESET);
    GFXcanvas16 face(240, 240);
    Touch pad;
    uint32_t reading, baseline, until;
    String feeling;
    int strength, target;
    bool moving;
    constexpr int CENTER_US = 1500, RANGE_US = 45;
    constexpr uint16_t CYAN = 0x37bf, GOLD = 0xfe26;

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

    void react(String emotion, int intensity, int tilt)
    {
        feeling = emotion;
        strength = constrain(intensity, 0, 100);
        target = constrain(tilt, -1, 1) * RANGE_US;
        until = millis() + 2400;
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
        static uint32_t last, glance;
        static float height = 16, look, pulse;
        static int direction;
        uint32_t now = millis();
        if (now - last < 50)
            return;
        last = now;
        bool asleep = mode == Mode::Sleep;
        bool active = mode == Mode::Speak || mode == Mode::Listen;
        bool posing = int32_t(until - now) > 0 && mode != Mode::Think;
        bool offline = mode == Mode::Offline;
        if (offline)
            posing = false;
        if (now - glance > 3900)
        {
            direction = random(-1, 2);
            glance = now;
        }
        int goal = posing ? target : (active && now - glance < 900 ? direction * RANGE_US / 2 : 0);
        pulse += (goal - pulse) * 0.12f;
        if (moving)
            ledcWrite(Pins::SERVO, int((CENTER_US + pulse) * 16384 / 20000));
        digitalWrite(Pins::LED, now % (active ? 600 : mode == Mode::Offline ? 240 : 3000) < 85);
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
            line("192.168.4.1", 207, 3, CYAN);
            if (muted)
                line("MIC OFF", 1, 1, GOLD);
            if (face.getBuffer())
                panel.drawRGBBitmap(0, 0, face.getBuffer(), 240, 240);
            return;
        }
        look += ((asleep ? 0 : direction * 12) - look) * 0.2f;
        int open = asleep || now % 4350 < 125 ? 7 : 68;
        height += (open - height) * 0.6f;
        for (int side : {-1, 1})
        {
            int x = 120 + side * 49 + look;
            int y = (mode == Mode::Setup ? 49 : 97) + 4 * sinf(now / 690.f);
            int h = offline ? 13 : height;
            if (offline)
                y += side * 5;
            if (posing && feeling == "skeptical" && side == 1)
                h -= h * strength / 150;
            if (posing && feeling == "happy")
                h = 28;
            if (posing && feeling == "love")
            {
                face.fillCircle(x - 12, y - 8, 15, 0xfa0a);
                face.fillCircle(x + 12, y - 8, 15, 0xfa0a);
                face.fillTriangle(x - 25, y, x + 25, y, x, y + 30, 0xfa0a);
            }
            else
                face.fillRoundRect(x - 19, y - h / 2, 38, h, 18, muted ? GOLD : CYAN);
        }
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
