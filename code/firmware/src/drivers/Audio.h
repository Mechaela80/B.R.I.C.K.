#pragma once
#include <Arduino.h>

namespace Audio
{
    constexpr int RATE = 16000, FRAME = 320, LIMIT = RATE * 15;
    struct StreamChunk
    {
        bool started = false;
        bool ended = false;
        const int16_t *samples = nullptr;
        size_t count = 0;
    };
    bool begin();
    void listen(bool enabled);
    bool capturing();
    int capture(int threshold);
    bool streamCapture(int threshold, StreamChunk &out);
    void play(const int16_t *samples, size_t count, int rate);
    void startStream(int rate);
    bool pushStream(const int16_t *samples, size_t count);
    void endStream();
    void chirp(int startHz, int endHz);
    bool update(int volume, int effect);
    void stop();
    extern int16_t *recording;
    extern int level;
} // namespace Audio
