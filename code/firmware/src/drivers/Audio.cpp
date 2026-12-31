/**
 * @file Audio.cpp
 * @layer Hardware drivers
 * @brief Shared I2S bus for the INMP441 and MAX98357A.
 * @conventions Stereo, 32 clocks per slot. Mic and amp both use the left slot.
 */
#include "Audio.h"
#include "PinMap.h"
#include <atomic>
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

    // Speech-gated streaming capture state (280 ms pre-roll, 100 ms live chunks).
    constexpr int PRE_FRAMES = 14, STREAM_START_FRAMES = 8, STREAM_CHUNK_FRAMES = 5;
    constexpr int STREAM_SILENCE_FRAMES = 30; // 600 ms
    int16_t preRoll[PRE_FRAMES * FRAME];
    int16_t streamOut[PRE_FRAMES * FRAME];
    int preHead, preCount, chunkUsed, streamQuiet, streamLoud, streamDips;
    int streamNoise, streamLowest, streamHighest, dcOffset, settleSum, settleCount;
    bool streaming;

    // Lock-free PSRAM playback ring buffer for streamed Gemini Live PCM (up to 6 s at 24 kHz).
    constexpr size_t STREAM_CAP = 24000 * 6;
    int16_t *streamBuf;
    std::atomic<size_t> streamHead{0}, streamTail{0};
    std::atomic<bool> streamActive{false}, streamEnded{false};
    std::atomic<int> streamSampleRate{24000};
    bool streamStarted;
    uint32_t streamFrac;

    bool begin()
    {
        pinMode(Pins::MIC_EN, OUTPUT);
        pinMode(Pins::AMP_EN, OUTPUT);
        digitalWrite(Pins::MIC_EN, LOW);
        digitalWrite(Pins::AMP_EN, LOW);
        recording = (int16_t *)ps_malloc(LIMIT * sizeof(int16_t));
        streamBuf = (int16_t *)ps_malloc(STREAM_CAP * sizeof(int16_t));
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
        return recording && streamBuf && i2s_new_channel(&channel, &tx, &rx) == ESP_OK &&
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
        preHead = preCount = chunkUsed = streamQuiet = streamLoud = streamDips = 0;
        streamNoise = streamLowest = streamHighest = dcOffset = settleSum = settleCount = 0;
        streaming = false;
    }

    bool capturing()
    {
        return loud >= START_FRAMES || streaming;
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

    // Noise-gated continuous capture for Gemini Live: sends zero audio during background noise,
    // starts streaming with a 280 ms pre-roll once modulated speech-band audio is confirmed.
    bool streamCapture(int threshold, StreamChunk &out)
    {
        out = {};
        if (!listening)
            return false;
        static int32_t data[FRAME * 2];
        static int16_t frameBuf[FRAME];
        size_t bytes;
        while (i2s_channel_read(rx, data, sizeof(data), &bytes, 0) == ESP_OK && bytes == sizeof(data))
        {
            int64_t mean = 0;
            for (int i = 0; i < FRAME; i++)
                mean += constrain(data[2 * i] >> 13, -32768, 32767);
            int frameMean = int(mean / FRAME);
            dcOffset = settle ? frameMean : (dcOffset * 15 + frameMean) / 16;

            int total = 0, zcr = 0, prev = 0;
            for (int i = 0; i < FRAME; i++)
            {
                int sample = constrain((data[2 * i] >> 13) - dcOffset, -32768, 32767);
                frameBuf[i] = int16_t(sample);
                total += abs(sample);
                if (i && ((sample >= 0) != (prev >= 0)))
                    ++zcr;
                prev = sample;
            }
            level = total / FRAME;

            if (settle)
            {
                if (settle <= 6)
                {
                    settleSum += level;
                    ++settleCount;
                    streamNoise = settleSum / settleCount;
                }
                --settle;
                continue;
            }

            if (!streaming)
            {
                memcpy(preRoll + preHead * FRAME, frameBuf, FRAME * sizeof(int16_t));
                preHead = (preHead + 1) % PRE_FRAMES;
                if (preCount < PRE_FRAMES)
                    ++preCount;

                // Track room floor: drop quickly when quieter, adapt slowly to steady room noise.
                if (level < streamNoise)
                    streamNoise = (streamNoise * 7 + level) / 8;
                else if (level < streamNoise * 2 + 40 && !streamLoud)
                    streamNoise = (streamNoise * 63 + level) / 64;

                bool speechBand = zcr >= 6 && zcr <= 150;
                bool aboveFloor = level > threshold && level > streamNoise * 2 + 30;
                if (aboveFloor && speechBand)
                {
                    if (!streamLoud)
                        streamLowest = streamHighest = level;
                    streamLowest = min(streamLowest, level);
                    if (level > streamHighest)
                        streamHighest = level;
                    ++streamLoud;
                    streamDips = 0;
                    if (streamLoud >= STREAM_START_FRAMES)
                    {
                        // Reject constant-envelope fan/HVAC hum by requiring speech modulation.
                        if (streamHighest < streamLowest * 5 / 4)
                        {
                            streamNoise = std::max(streamNoise, (streamNoise + streamLowest) / 2);
                            streamLoud = 0;
                            continue;
                        }
                        int startIdx = (preHead - preCount + PRE_FRAMES) % PRE_FRAMES;
                        size_t copied = 0;
                        for (int k = 0; k < preCount; ++k)
                        {
                            int slot = (startIdx + k) % PRE_FRAMES;
                            memcpy(streamOut + copied, preRoll + slot * FRAME, FRAME * sizeof(int16_t));
                            copied += FRAME;
                        }
                        streaming = true;
                        streamQuiet = chunkUsed = preCount = streamLoud = streamDips = 0;
                        out.started = true;
                        out.samples = streamOut;
                        out.count = copied;
                        return true;
                    }
                }
                else if (streamLoud)
                {
                    if (++streamDips > 1)
                        streamLoud = streamDips = 0;
                }
            }
            else
            {
                memcpy(streamOut + chunkUsed, frameBuf, FRAME * sizeof(int16_t));
                chunkUsed += FRAME;
                int sustainFloor = std::max(threshold * 2 / 3, streamNoise * 3 / 2 + 20);
                bool active = level > sustainFloor && zcr >= 4 && zcr <= 165;
                if (active)
                    streamQuiet = 0;
                else
                    ++streamQuiet;

                if (streamQuiet >= STREAM_SILENCE_FRAMES)
                {
                    streaming = false;
                    out.ended = true;
                    out.samples = streamOut;
                    out.count = chunkUsed;
                    chunkUsed = streamQuiet = preCount = streamLoud = streamDips = 0;
                    return true;
                }
                if (chunkUsed >= STREAM_CHUNK_FRAMES * FRAME)
                {
                    out.samples = streamOut;
                    out.count = chunkUsed;
                    chunkUsed = 0;
                    return true;
                }
            }
        }
        return false;
    }

    void stop()
    {
        streamActive.store(false, std::memory_order_release);
        streamEnded.store(true, std::memory_order_release);
        digitalWrite(Pins::AMP_EN, LOW);
        source = nullptr;
    }

    void play(const int16_t *samples, size_t count, int rate)
    {
        streamActive.store(false, std::memory_order_release);
        source = samples;
        length = count;
        sampleRate = rate;
        position = drain = 0;
        digitalWrite(Pins::AMP_EN, HIGH);
    }

    void startStream(int rate)
    {
        source = nullptr;
        streamSampleRate.store(rate > 0 ? rate : 24000, std::memory_order_relaxed);
        streamHead.store(0, std::memory_order_relaxed);
        streamTail.store(0, std::memory_order_relaxed);
        streamEnded.store(false, std::memory_order_relaxed);
        streamStarted = false;
        streamFrac = 0;
        drain = 0;
        streamActive.store(true, std::memory_order_release);
    }

    bool pushStream(const int16_t *samples, size_t count)
    {
        if (!streamBuf)
            return false;
        size_t pos = 0;
        while (pos < count && streamActive.load(std::memory_order_acquire))
        {
            size_t head = streamHead.load(std::memory_order_relaxed);
            size_t tail = streamTail.load(std::memory_order_acquire);
            size_t usedSlots = (head + STREAM_CAP - tail) % STREAM_CAP;
            size_t freeSlots = STREAM_CAP - 1 - usedSlots;
            if (!freeSlots)
            {
                delay(5);
                continue;
            }
            size_t n = min(count - pos, freeSlots);
            size_t first = min(n, STREAM_CAP - head);
            memcpy(streamBuf + head, samples + pos, first * sizeof(int16_t));
            if (n > first)
                memcpy(streamBuf, samples + pos + first, (n - first) * sizeof(int16_t));
            streamHead.store((head + n) % STREAM_CAP, std::memory_order_release);
            pos += n;
        }
        return streamActive.load(std::memory_order_acquire);
    }

    void endStream()
    {
        streamEnded.store(true, std::memory_order_release);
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
        if (streamActive.load(std::memory_order_acquire))
        {
            static int32_t data[FRAME * 2];
            int sRate = streamSampleRate.load(std::memory_order_relaxed);
            uint32_t step = uint32_t((uint64_t(sRate) << 16) / RATE);
            size_t head = streamHead.load(std::memory_order_acquire);
            size_t tail = streamTail.load(std::memory_order_relaxed);
            size_t avail = (head + STREAM_CAP - tail) % STREAM_CAP;
            bool ended = streamEnded.load(std::memory_order_acquire);

            if (!streamStarted)
            {
                if (avail < size_t(sRate / 5) && !ended)
                    return true;
                if (!avail && ended)
                {
                    stop();
                    return false;
                }
                streamStarted = true;
                digitalWrite(Pins::AMP_EN, HIGH);
            }

            static uint32_t effectPos = 0;
            while (avail >= 2 || (ended && avail >= 1))
            {
                size_t curTail = tail;
                size_t rem = avail;
                uint32_t curFrac = streamFrac;
                int outCount = 0;
                for (; outCount < FRAME; ++outCount)
                {
                    if (rem < 2 && !(ended && rem >= 1))
                        break;
                    int s0 = streamBuf[curTail];
                    int s1 = rem >= 2 ? streamBuf[(curTail + 1) % STREAM_CAP] : s0;
                    int s = s0 + int((int64_t(s1 - s0) * curFrac) >> 16);
                    if (effect)
                    {
                        s = s * (100 - effect + effect * sinf(effectPos * 2 * PI * 65 / RATE)) / 100;
                        ++effectPos;
                    }
                    data[outCount * 2] = data[outCount * 2 + 1] = int32_t(s * volume / 100) * 65536;
                    curFrac += step;
                    size_t adv = curFrac >> 16;
                    curFrac &= 0xffff;
                    if (adv >= rem)
                    {
                        curTail = head;
                        rem = 0;
                    }
                    else
                    {
                        curTail = (curTail + adv) % STREAM_CAP;
                        rem -= adv;
                    }
                }
                if (!outCount)
                    break;
                size_t bytes = 0;
                i2s_channel_write(tx, data, outCount * 8, &bytes, 0);
                if (!bytes)
                    return true;
                // Advance tail proportionally to samples accepted by DMA, never overtaking head.
                int sent = int(bytes / 8);
                size_t remReal = avail;
                for (int i = 0; i < sent && remReal > 0; ++i)
                {
                    streamFrac += step;
                    size_t adv = streamFrac >> 16;
                    streamFrac &= 0xffff;
                    if (adv >= remReal)
                    {
                        tail = head;
                        remReal = 0;
                        streamFrac = 0;
                    }
                    else
                    {
                        tail = (tail + adv) % STREAM_CAP;
                        remReal -= adv;
                    }
                }
                streamTail.store(tail, std::memory_order_release);
                head = streamHead.load(std::memory_order_acquire);
                avail = (head + STREAM_CAP - tail) % STREAM_CAP;
                ended = streamEnded.load(std::memory_order_acquire);
                if (sent < outCount)
                    return true;
            }
            if (!ended)
                return true;
            if (!drain)
                drain = millis();
            if (millis() - drain < 140)
                return true;
            stop();
            return false;
        }

        if (!source)
            return false;
        static int32_t data[FRAME * 2];
        while (position / RATE < length)
        {
            size_t bytes;
            for (int i = 0; i < FRAME; i++)
            {
                uint64_t scaled = position + uint64_t(i) * sampleRate;
                uint32_t index = scaled / RATE;
                uint32_t frac = scaled % RATE;
                int s0 = index < length ? source[index] : 0;
                int s1 = index + 1 < length ? source[index + 1] : s0;
                int s = s0 + int((int64_t(s1 - s0) * frac) / RATE);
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
