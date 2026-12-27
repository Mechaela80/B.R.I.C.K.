/**
 * @file Wake.cpp
 * @layer Control
 * @brief Compare short utterances locally with one owner's recording of "Hey Brick".
 * ponytail: Experimental sound matching. Replace with a trained keyword model for noisy rooms.
 */
#include "Wake.h"
#include <Preferences.h>
#include <cmath>

namespace Wake
{
    constexpr int FRAMES = 24, BANDS = 10;
    struct Pattern
    {
        int duration;
        float energy[FRAMES][BANDS];
    };
    Pattern reference;
    void begin()
    {
        Preferences store;
        store.begin("brick", true, "brickdata");
        if (store.getBytesLength("wake") == sizeof(reference))
            store.getBytes("wake", &reference, sizeof(reference));
    }
    bool trained()
    {
        return reference.duration > 0;
    }

    bool check(const int16_t *pcm, int count, bool learn)
    {
        if (count < 6400 || count > 32000)
            return false;
        if (!learn && (count < reference.duration * .68f || count > reference.duration * 1.4f))
            return false;
        Pattern current{};
        current.duration = count;
        float similarity = 0;
        for (int t = 0; t < FRAMES; t++)
        {
            float norm = 0;
            for (int b = 0; b < BANDS; b++)
            {
                // Goertzel energy at spaced speech frequencies in a 20 ms window.
                float hz = 220 * powf(1.4f, b);
                float coeff = 2 * cosf(2 * PI * hz / 16000);
                float a = 0, c = 0;
                int start = t * (count - 320) / (FRAMES - 1);
                for (int i = 0; i < 320; i++)
                {
                    float y = pcm[start + i] + coeff * a - c;
                    c = a;
                    a = y;
                }
                float energy = sqrtf(fmaxf(0, a * a + c * c - coeff * a * c));
                current.energy[t][b] = energy;
                norm += energy * energy;
            }
            norm = sqrtf(norm) + 1;
            for (int b = 0; b < BANDS; b++)
            {
                current.energy[t][b] /= norm;
                similarity += current.energy[t][b] * reference.energy[t][b];
            }
        }
        if (!learn)
            return similarity / FRAMES > .79f;
        Preferences store;
        if (!store.begin("brick", false, "brickdata") ||
            store.putBytes("wake", &current, sizeof(current)) != sizeof(current))
            return false;
        reference = current;
        return true;
    }
} // namespace Wake
