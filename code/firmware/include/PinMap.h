#pragma once
#include <cstdint>

// Head PCB, 36 footprints. The servo has a separate supply in the body.
namespace Pins
{
    constexpr uint8_t LED = 1, TOUCH = 3, BOOT = 0;
    constexpr uint8_t BACKLIGHT = 10, DC = 11, CS = 12;
    constexpr uint8_t SCK = 13, MOSI = 14, RESET = 21;
    constexpr uint8_t MIC_EN = 2, AMP_EN = 38, AUDIO_OUT = 39;
    constexpr uint8_t WS = 40, MIC_DATA = 41, BCLK = 42;
    constexpr uint8_t SERVO = 47;
} // namespace Pins
