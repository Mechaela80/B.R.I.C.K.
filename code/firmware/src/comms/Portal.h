#pragma once
#include "RobotState.h"
#include <Arduino.h>

namespace Portal
{
    void begin();
    void update(Mode mode);
    void confirm();
    bool waiting();
    extern String prompt, pairing, command;
} // namespace Portal
