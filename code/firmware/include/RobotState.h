#pragma once
#include <cstdint>

enum class Mode
{
    Setup,
    Offline,
    Sleep,
    Listen,
    Think,
    Speak,
    Learn
};
enum class Gesture
{
    None,
    Tap,
    Double,
    Sleep,
    Privacy
};

struct Touch
{
    bool down = false, pending = false;
    uint32_t start = 0, released = 0;

    // Resolve holds on release so a privacy hold never also puts him to sleep.
    Gesture update(bool pressed, uint32_t now)
    {
        if (pressed && !down)
            start = now;
        if (!pressed && down)
        {
            down = false;
            uint32_t duration = now - start;
            if (duration < 45)
                return Gesture::None;
            bool twice = pending;
            pending = false;
            if (duration >= 4500)
                return Gesture::Privacy;
            if (duration >= 1200)
                return Gesture::Sleep;
            if (twice)
                return Gesture::Double;
            released = now;
            pending = true;
        }
        down = pressed;
        if (!down && pending && now - released >= 320)
        {
            pending = false;
            return Gesture::Tap;
        }
        return Gesture::None;
    }
};
