#pragma once
#include <Arduino.h>
#include "RobotState.h"

namespace Head
{
    void begin();
    Gesture touch();
    void render(Mode mode, const String &message, bool muted, int brightness,
                const String &setupPassword = "");
    void react(String emotion, int intensity, int tilt);
    void setAppearance(int style, const char *hexColor);
    void motion(bool enabled);
    extern uint32_t reading, baseline;
} // namespace Head
