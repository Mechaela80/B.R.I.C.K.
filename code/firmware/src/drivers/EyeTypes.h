#pragma once

#include <cstdint>

// Set to 0 in platformio.ini (-DROBOT_EYES_ENABLE_BITMAPS=0) to exclude bitmap assets
#ifndef ROBOT_EYES_ENABLE_BITMAPS
#define ROBOT_EYES_ENABLE_BITMAPS 1
#endif

namespace Eyes
{
    enum class Style : uint8_t
    {
        // Procedural vector styles
        ROUNDED_RECT = 0, // Cozmo / Vector companion-robot look
        TALL_OVAL,        // Soft tall capsule / pill-shaped eyes
        CIRCLE_PUPIL,     // Cartoon circles with dark inner pupils
        STAR_IRIS,        // Luminous rim with dark starry iris and 4-point star
        MECHA_LENS,       // Segmented robotic camera-aperture optic rings
        MINIMAL_DOTS,     // Simple small circles (Baymax / BMO style)
#if ROBOT_EYES_ENABLE_BITMAPS
        // Layered 1-bit bitmap styles (separate eye, brow, and cheek sprites)
        BMP_MECHA_ARMOR,    // Armored battle visor optics with cheek plates
        BMP_ARC_REACTOR,    // Segmented turbine rings with floating mechanical brows
        BMP_CYBER_ANDROID,  // Bionic hex-iris android eyes with cyber brows
        BMP_BOLD_ANIME,     // Expressive manga eyes with lashes and sculpted brows
        BMP_STYLIZED_HUMAN, // Clean charismatic human eyes with arched brows
#endif
        COUNT // Total style count (keep last)
    };

    enum class Mood : uint8_t
    {
        NEUTRAL = 0, // Normal relaxed open eyes
        HAPPY,       // Upward-curving smiling cheeks
        SAD,         // Drooping outer eyelids
        ANGRY,       // Sharp inward-sloping brows
        SURPRISED,   // Wide, slightly enlarged eyes
        SLEEPY,      // Heavy half-closed upper lids
        FOCUSED,     // Determined top and bottom squint
        CONFUSED,    // Asymmetric squint + raised wide eye
        COUNT        // Total mood count (keep last)
    };

    struct Geometry
    {
        int16_t width = 36;       // Single eye width in pixels
        int16_t height = 36;      // Single eye height in pixels
        int16_t spacing = 16;     // Horizontal gap between eyes in pixels
        int16_t cornerRadius = 8; // Corner radius in pixels
        int16_t centerY = 32;     // Vertical center on 128x64 display
    };

    struct Pose
    {
        float scaleX = 1.0f;     // Horizontal width scale
        float scaleY = 1.0f;     // Vertical height scale
        float topLid = 0.0f;     // Flat upper eyelid drop (0.0 to 1.0)
        float bottomLid = 0.0f;  // Flat lower eyelid rise (0.0 to 1.0)
        float happyCurve = 0.0f; // Smiling lower cheek arc (0.0 to 1.0)
        float browSlope = 0.0f;  // +1.0 = angry inward slant, -1.0 = sad outward slant
        float asymmetry = 0.0f;  // 0.0 = symmetric, 1.0 = confused left/right split
    };

#if ROBOT_EYES_ENABLE_BITMAPS
    enum class IrisStyle : uint8_t
    {
        NONE = 0,     // No independent iris (solid visor slit)
        REACTOR_CORE, // Concentric mechanical gimbal core
        CYBER_HEX,    // Glowing hexagonal bionic iris
        ANIME_IRIS,   // Dark iris with lower crescent shine and dual catchlights
        HUMAN_IRIS    // Dark iris with bright inner ring and catchlight
    };

    struct IrisSpec
    {
        IrisStyle style = IrisStyle::NONE;
        int16_t leftCx = 0;   // Resting left iris center X
        int16_t rightCx = 0;  // Resting right iris center X
        int16_t centerY = 0;  // Resting iris center Y
        float radius = 0.0f;  // Forward-facing circular radius in pixels
        int8_t maxShiftX = 0; // Maximum horizontal travel inside socket
        int8_t maxShiftY = 0; // Maximum vertical travel inside socket
    };

    struct BitmapSprite
    {
        int16_t x = 0;                 // Base top-left X on 128x64 screen
        int16_t y = 0;                 // Base top-left Y on 128x64 screen
        uint8_t width = 0;             // Sprite width in pixels
        uint8_t height = 0;            // Sprite height in pixels
        const uint8_t *data = nullptr; // XBM bytes in Flash (LSB first)
    };

    struct LayeredBitmapEye
    {
        BitmapSprite leftEye;
        BitmapSprite rightEye;
        BitmapSprite leftBrow;
        BitmapSprite rightBrow;
        BitmapSprite leftCheek;  // Optional static cheek/armor accent
        BitmapSprite rightCheek; // Optional static cheek/armor accent
        BitmapSprite leftMask;   // Socket opening clip mask for moving iris
        BitmapSprite rightMask;  // Socket opening clip mask for moving iris
        IrisSpec iris;           // Independent foreshortened iris settings
    };
#endif
} // namespace Eyes
