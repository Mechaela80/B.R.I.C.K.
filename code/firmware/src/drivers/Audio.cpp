/**
 * @file Audio.cpp
 * @layer Hardware drivers
 * @brief Shared I2S bus for the INMP441 and MAX98357A.
 * @conventions Stereo, 32 clocks per slot. Mic and amp both use the left slot.
 */
#include "Audio.h"
#include "PinMap.h"
#include <driver/i2s_std.h>

namespace Audio
{
    i2s_chan_handle_t tx, rx;
    int16_t *recording;
    int level, used, quiet, loud, settle;
    constexpr int START_FRAMES = 7; // 140 ms at 16 kHz
    int noise, lowest, highest;
    bool listening;
    const int16_t *source;
    size_t length;
    uint64_t position;
    uint32_t drain;
    int sampleRate;

    bool begin()
    {
        pinMode(Pins::MIC_EN, OUTPUT);
        pinMode(Pins::AMP_EN, OUTPUT);
        digitalWrite(Pins::MIC_EN, LOW);
        digitalWrite(Pins::AMP_EN, LOW);
        recording = (int16_t *)ps_malloc(LIMIT * sizeof(int16_t));
        i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
        channel.dma_frame_num = FRAME;
        channel.auto_clear = true;
        i2s_std_config_t config = {};
        config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
        config.slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
        config.gpio_cfg.mclk = I2S_GPIO_UNUSED;
        config.gpio_cfg.bclk = gpio_num_t(Pins::BCLK);
        config.gpio_cfg.ws = gpio_num_t(Pins::WS);
        config.gpio_cfg.dout = gpio_num_t(Pins::AUDIO_OUT);
        config.gpio_cfg.din = gpio_num_t(Pins::MIC_DATA);
        return recording && i2s_new_channel(&channel, &tx, &rx) == ESP_OK &&
               i2s_channel_init_std_mode(tx, &config) == ESP_OK &&
               i2s_channel_init_std_mode(rx, &config) == ESP_OK && i2s_channel_enable(tx) == ESP_OK;
    }

    void listen(bool enabled)
    {
        if (enabled == listening)
            return;
        digitalWrite(Pins::MIC_EN, enabled);
        if (enabled)
            i2s_channel_enable(rx);
        else
            i2s_channel_disable(rx);
        listening = enabled;
        used = loud = quiet = level = noise = 0;
        settle = 9;
    }

    bool capturing()
    {
        return loud >= START_FRAMES;
    }

    // Keep 160 ms before speech so the first consonant survives the threshold.
    int capture(int threshold)
    {
        if (!listening)
            return 0;
        static int32_t data[FRAME * 2];
        size_t bytes;
        while (i2s_channel_read(rx, data, sizeof(data), &bytes, 0) == ESP_OK && bytes == sizeof(data))
        {
            if (settle)
            {
                --settle;
                continue;
            }
            int total = 0;
            for (int i = 0; i < FRAME; i++)
            {
                int sample = constrain(data[2 * i] >> 13, -32768, 32767);
                recording[used++] = sample;
                total += abs(sample);
            }
            level = total / FRAME;
            noise = min(noise, level);
            if (level > threshold && level > noise * 3 / 2)
            {
                if (!loud)
                    lowest = highest = level;
                lowest = min(lowest, level);
                if (level > highest)
                    highest = level;
                ++loud;
                quiet = 0;
                // A steady hum sets a temporary floor instead of starting a turn.
                if (loud == START_FRAMES && highest < lowest * 5 / 4)
                {
                    noise = lowest;
                    loud = 0;
                }
            }
            else
                ++quiet;
            if (!capturing())
            {
                if (quiet > 2)
                    loud = 0;
                if (used > FRAME * (8 + START_FRAMES))
                {
                    used -= FRAME;
                    memmove(recording, recording + FRAME, used * 2);
                }
            }
            if (used == LIMIT || (capturing() && quiet >= 33))
            {
                int count = used - min(quiet, 28) * FRAME;
                used = quiet = loud = 0;
                return count;
            }
        }
        return 0;
    }

    void stop()
    {
        digitalWrite(Pins::AMP_EN, LOW);
        source = nullptr;
    }

    void play(const int16_t *samples, size_t count, int rate)
    {
        source = samples;
        length = count;
        sampleRate = rate;
        position = drain = 0;
        digitalWrite(Pins::AMP_EN, HIGH);
    }

    void chirp(int startHz, int endHz)
    {
        static int16_t tone[3200];
        float phase = 0;
        for (int i = 0; i < 3200; ++i)
        {
            float t = i / 3200.f;
            phase += TWO_PI * (startHz + t * (endHz - startHz)) / RATE;
            tone[i] = 7000 * sinf(phase) * sinf(PI * t);
        }
        play(tone, 3200, RATE);
    }

    // Feed only available DMA slots. A touch can still interrupt a long reply.
    bool update(int volume, int effect)
    {
        if (!source)
            return false;
        static int32_t data[FRAME * 2];
        while (position / RATE < length)
        {
            size_t bytes;
            for (int i = 0; i < FRAME; i++)
            {
                uint32_t index = (position + i * sampleRate) / RATE;
                int s = index < length ? source[index] : 0;
                if (effect)
                    s = s * (100 - effect + effect * sinf(index * 2 * PI * 65 / sampleRate)) / 100;
                data[i * 2] = data[i * 2 + 1] = int32_t(s * volume / 100) * 65536;
            }
            i2s_channel_write(tx, data, sizeof(data), &bytes, 0);
            if (!bytes)
                return true;
            position += bytes / 8 * sampleRate;
        }
        if (!drain)
            drain = millis();
        if (millis() - drain < 140)
            return true;
        stop();
        return false;
    }
} // namespace Audio
