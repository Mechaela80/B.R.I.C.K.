#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <cmath>
#include "EyeTypes.h"
#include "EyeBitmaps.h"

/**
 * @file EyeRenderer.h
 * @layer Hardware drivers
 * @brief Expressive procedural & layered-bitmap robot eye renderer adapted from RobotEyesAPI
 *        for B.R.I.C.K.'s 240x240 RGB565 GFXcanvas16 display.
 */
class EyeRenderer
{
  private:
    static constexpr uint32_t BLINK_CLOSE_MS = 55;
    static constexpr uint32_t BLINK_OPEN_MS = 115;
    static constexpr uint32_t DOUBLE_BLINK_GAP_MS = 140;
    static constexpr int8_t MAX_LOOK_X = 12;
    static constexpr int8_t MAX_LOOK_Y = 8;
    static constexpr float POSE_SMOOTHING = 0.28f;
    static constexpr float LOOK_SMOOTHING = 0.52f;
    static constexpr float BIG_SACCADE_BLINK_THRESHOLD = 14.0f;
    static constexpr int16_t V_WIDTH = 128;
    static constexpr int16_t SCALE = 2;

    GFXcanvas16 &_canvas;
    Eyes::Style _style = Eyes::Style::ROUNDED_RECT;
    Eyes::Mood _mood = Eyes::Mood::NEUTRAL;
    Eyes::Pose _currentPose, _targetPose;

    uint16_t _fgColor = 0x37bf;
    uint16_t _activeColor = 0x37bf;
    int16_t _ox = -8;
    int16_t _oy = 36;

    float _currentLookX = 0.0f, _currentLookY = 0.0f;
    float _targetLookX = 0.0f, _targetLookY = 0.0f;

    bool _isBlinking = false;
    uint32_t _blinkStartMs = 0;
    float _blinkAmount = 0.0f;

    bool _autoBlinkEnabled = true;
    uint32_t _autoBlinkIntervalMs = 3600;
    uint32_t _nextAutoBlinkMs = 0;
    bool _pendingDoubleBlink = false;
    uint32_t _doubleBlinkAtMs = 0;

    static float lerpValue(float current, float target, float factor)
    {
        return current + ((target - current) * factor);
    }

    static int8_t clampLook(int8_t value, int8_t limit)
    {
        return value > limit ? limit : (value < -limit ? -limit : value);
    }

    void setLit(bool lit)
    {
        _activeColor = lit ? _fgColor : 0x0000;
    }

    void drawPixelV(int16_t x, int16_t y)
    {
        _canvas.fillRect(_ox + x * SCALE, _oy + y * SCALE, SCALE, SCALE, _activeColor);
    }

    void drawBoxV(int16_t x, int16_t y, int16_t w, int16_t h)
    {
        if (w <= 0 || h <= 0)
            return;
        _canvas.fillRect(_ox + x * SCALE, _oy + y * SCALE, w * SCALE, h * SCALE, _activeColor);
    }

    void drawRoundedBoxV(int16_t x, int16_t y, int16_t w, int16_t h, int16_t radius)
    {
        if (w <= 0 || h <= 0)
            return;
        int16_t sw = w * SCALE, sh = h * SCALE, sr = radius * SCALE;
        int16_t maxR = (sw < sh ? sw : sh) / 2;
        if (sr < 0)
            sr = 0;
        if (sr > maxR)
            sr = maxR;
        _canvas.fillRoundRect(_ox + x * SCALE, _oy + y * SCALE, sw, sh, sr, _activeColor);
    }

    void drawCircleV(int16_t cx, int16_t cy, int16_t radius)
    {
        if (radius <= 0)
            return;
        _canvas.fillCircle(_ox + cx * SCALE, _oy + cy * SCALE, radius * SCALE, _activeColor);
    }

    void drawEllipseV(int16_t cx, int16_t cy, int16_t rx, int16_t ry)
    {
        if (rx <= 0 || ry <= 0)
            return;
        int16_t scx = _ox + cx * SCALE;
        int16_t scy = _oy + cy * SCALE;
        int16_t srx = rx * SCALE;
        int16_t sry = ry * SCALE;
        float invRy2 = 1.0f / float(sry * sry);
        for (int16_t dy = -sry; dy <= sry; ++dy)
        {
            float t = 1.0f - float(dy * dy) * invRy2;
            if (t < 0.0f)
                continue;
            int16_t span = static_cast<int16_t>(std::lround(srx * std::sqrt(t)));
            _canvas.drawFastHLine(scx - span, scy + dy, span * 2 + 1, _activeColor);
        }
    }

    void drawTriangleV(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
    {
        _canvas.fillTriangle(_ox + x0 * SCALE, _oy + y0 * SCALE, _ox + x1 * SCALE, _oy + y1 * SCALE,
                             _ox + x2 * SCALE, _oy + y2 * SCALE, _activeColor);
    }

    void drawXBitmapV(int16_t x, int16_t y, uint8_t w, uint8_t h, const uint8_t *bitmap,
                      int8_t slopePx = 0)
    {
        if (!bitmap || w == 0 || h == 0)
            return;
        uint8_t bytesPerRow = (w + 7) / 8;
        int16_t denom = w > 1 ? int16_t(w - 1) : 1;
        for (uint8_t row = 0; row < h; ++row)
        {
            const uint8_t *rowPtr = bitmap + uint16_t(row) * bytesPerRow;
            for (uint8_t col = 0; col < w; ++col)
            {
                if (rowPtr[col >> 3] & (1U << (col & 7)))
                {
                    int16_t shift = slopePx ? int16_t((int32_t(slopePx) * col) / denom) : 0;
                    drawPixelV(x + col, y + row + shift);
                }
            }
        }
    }

    static Eyes::Geometry getPresetGeometry(Eyes::Style style)
    {
        switch (style)
        {
        case Eyes::Style::ROUNDED_RECT:
            return {36, 36, 16, 9, 32};
        case Eyes::Style::TALL_OVAL:
            return {24, 44, 22, 11, 32};
        case Eyes::Style::CIRCLE_PUPIL:
            return {38, 38, 14, 19, 32};
        case Eyes::Style::STAR_IRIS:
            return {38, 42, 14, 15, 32};
        case Eyes::Style::MECHA_LENS:
            return {40, 40, 14, 20, 32};
        case Eyes::Style::MINIMAL_DOTS:
            return {16, 16, 36, 8, 32};
        default:
            return {};
        }
    }

    static Eyes::Pose getMoodPose(Eyes::Mood mood)
    {
        switch (mood)
        {
        case Eyes::Mood::NEUTRAL:
            return {1.00f, 1.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f};
        case Eyes::Mood::HAPPY:
            return {1.06f, 1.00f, 0.00f, 0.00f, 1.00f, 0.00f, 0.00f};
        case Eyes::Mood::SAD:
            return {1.00f, 0.94f, 0.10f, 0.00f, 0.00f, -1.00f, 0.00f};
        case Eyes::Mood::ANGRY:
            return {1.04f, 0.94f, 0.08f, 0.00f, 0.00f, 1.00f, 0.00f};
        case Eyes::Mood::SURPRISED:
            return {1.12f, 1.22f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f};
        case Eyes::Mood::SLEEPY:
            return {1.00f, 0.96f, 0.62f, 0.00f, 0.00f, 0.00f, 0.00f};
        case Eyes::Mood::FOCUSED:
            return {1.06f, 0.96f, 0.28f, 0.28f, 0.00f, 0.25f, 0.00f};
        case Eyes::Mood::CONFUSED:
            return {1.00f, 1.00f, 0.00f, 0.00f, 0.00f, 0.00f, 1.00f};
        default:
            return {};
        }
    }

    uint32_t nextJitteredBlinkDelay() const
    {
        uint32_t minMs = (_autoBlinkIntervalMs * 65) / 100;
        uint32_t maxMs = (_autoBlinkIntervalMs * 135) / 100;
        if (minMs < 600)
            minMs = 600;
        if (maxMs <= minMs)
            return minMs;
        return static_cast<uint32_t>(random(static_cast<long>(minMs), static_cast<long>(maxMs + 1)));
    }

    float computePupilScale() const
    {
        float surpriseAmt = (_currentPose.scaleY > 1.0f) ? ((_currentPose.scaleY - 1.0f) / 0.22f) : 0.0f;
        float angryAmt = (_currentPose.browSlope > 0.0f) ? _currentPose.browSlope : 0.0f;
        float scale = 1.0f + (0.18f * surpriseAmt) + (0.10f * _currentPose.happyCurve) -
                      (0.22f * angryAmt) - (0.15f * _currentPose.bottomLid);
        return scale < 0.65f ? 0.65f : (scale > 1.25f ? 1.25f : scale);
    }

    static bool isMaskPixelSet(const Eyes::BitmapSprite &mask, int16_t x, int16_t y)
    {
        if (!mask.data)
            return false;
        int16_t lx = x - mask.x, ly = y - mask.y;
        if (lx < 0 || ly < 0 || lx >= mask.width || ly >= mask.height)
            return false;
        uint8_t bytesPerRow = (mask.width + 7) / 8;
        uint16_t idx = static_cast<uint16_t>(ly) * bytesPerRow + (lx >> 3);
        return (mask.data[idx] & (1U << (lx & 7))) != 0;
    }

    void drawForeshortenedIris(const Eyes::BitmapSprite &mask, int16_t baseCx, int16_t baseCy,
                               const Eyes::IrisSpec &spec, float normLookX, float normLookY)
    {
        if (spec.style == Eyes::IrisStyle::NONE || !mask.data)
            return;
        float fx = 0.68f * normLookX, fy = 0.58f * normLookY;
        float scaleX = std::sqrt(std::fmax(0.25f, 1.0f - fx * fx));
        float scaleY = std::sqrt(std::fmax(0.35f, 1.0f - fy * fy));
        float ix = float(baseCx) + normLookX * float(spec.maxShiftX);
        float iy = float(baseCy) + normLookY * float(spec.maxShiftY);
        float rx = std::fmax(2.0f, spec.radius * scaleX);
        float ry = std::fmax(2.0f, spec.radius * scaleY);
        float pupilScale = computePupilScale();

        float glintShiftX = (ix - float(baseCx)) * 0.30f;
        float glintShiftY = (iy - float(baseCy)) * 0.30f;
        float primaryGlintX = float(baseCx) + glintShiftX - spec.radius * 0.28f;
        float primaryGlintY = float(baseCy) + glintShiftY - spec.radius * 0.28f;
        float glintRx = std::fmax(1.2f, spec.radius * 0.30f);
        float glintRy = std::fmax(1.2f, spec.radius * 0.30f);

        int16_t x0 = static_cast<int16_t>(std::floor(ix - rx - 1.0f));
        int16_t x1 = static_cast<int16_t>(std::ceil(ix + rx + 1.0f));
        int16_t y0 = static_cast<int16_t>(std::floor(iy - ry - 1.0f));
        int16_t y1 = static_cast<int16_t>(std::ceil(iy + ry + 1.0f));

        for (int16_t y = y0; y <= y1; ++y)
        {
            for (int16_t x = x0; x <= x1; ++x)
            {
                if (!isMaskPixelSet(mask, x, y))
                    continue;
                float nx = (float(x) - ix) / rx;
                float ny = (float(y) - iy) / ry;
                float d = std::hypot(nx, ny);

                if (spec.style == Eyes::IrisStyle::HUMAN_IRIS && d <= 1.0f)
                {
                    bool lit = (d >= 0.50f * pupilScale && d <= 0.74f);
                    float gx = (float(x) - primaryGlintX) / glintRx;
                    float gy = (float(y) - primaryGlintY) / glintRy;
                    if (gx * gx + gy * gy <= 1.0f)
                        lit = true;
                    setLit(lit);
                    drawPixelV(x, y);
                }
                else if (spec.style == Eyes::IrisStyle::ANIME_IRIS && d <= 1.0f)
                {
                    bool lit = (d >= 0.46f * pupilScale && d <= 0.80f && ny > -0.12f);
                    float g1x = (float(x) - primaryGlintX) / (glintRx * 1.15f);
                    float g1y = (float(y) - primaryGlintY) / (glintRy * 1.15f);
                    float g2x = (float(x) - (ix + rx * 0.34f)) / (rx * 0.18f);
                    float g2y = (float(y) - (iy + ry * 0.34f)) / (ry * 0.18f);
                    if ((g1x * g1x + g1y * g1y) <= 1.0f || (g2x * g2x + g2y * g2y) <= 1.0f)
                        lit = true;
                    setLit(lit);
                    drawPixelV(x, y);
                }
                else if (spec.style == Eyes::IrisStyle::CYBER_HEX)
                {
                    float hx = std::fabs(nx) * 0.866f + std::fabs(ny) * 0.5f;
                    float hd = std::fmax(hx, std::fabs(ny));
                    if (hd <= 1.0f)
                    {
                        setLit(hd >= 0.72f || d <= 0.36f * pupilScale);
                        drawPixelV(x, y);
                    }
                }
                else if (spec.style == Eyes::IrisStyle::REACTOR_CORE && d <= 1.0f)
                {
                    setLit(d >= 0.74f || d <= 0.44f * pupilScale);
                    drawPixelV(x, y);
                }
            }
        }
        setLit(true);
    }

    void applySocketEyelids(const Eyes::BitmapSprite &eye, const Eyes::BitmapSprite &mask,
                            Eyes::IrisStyle irisStyle, bool isLeft, float topLid, float bottomLid,
                            float happyCurve, float browSlope)
    {
        if (!mask.data || mask.width == 0 || mask.height == 0)
            return;
        bool hasUpper = (topLid > 0.02f) || (std::fabs(browSlope) > 0.02f) || (_blinkAmount > 0.02f);
        bool hasLower = (bottomLid > 0.02f) || (happyCurve > 0.02f) || (_blinkAmount > 0.02f);
        if (!hasUpper && !hasLower)
            return;

        bool isBrightSclera =
            (irisStyle == Eyes::IrisStyle::ANIME_IRIS || irisStyle == Eyes::IrisStyle::HUMAN_IRIS);
        bool internalShutterOnly = (irisStyle == Eyes::IrisStyle::REACTOR_CORE);

        int16_t mx0 = mask.x, mx1 = mask.x + mask.width - 1;
        int16_t my0 = mask.y, my1 = mask.y + mask.height - 1;
        float mw = float(mx1 > mx0 ? mx1 - mx0 : 1);
        float mh = float(mask.height);
        float creaseY = float(my0) + mh * 0.72f;

        int16_t scanX0 = internalShutterOnly ? mx0 : (eye.x - 1);
        int16_t scanX1 = internalShutterOnly ? mx1 : (eye.x + eye.width);
        int16_t clearTopY = internalShutterOnly ? my0 : (eye.y - 1);
        int16_t clearBotY = internalShutterOnly ? my1 : (eye.y + eye.height);

        for (int16_t x = scanX0; x <= scanX1; ++x)
        {
            int16_t colTop = 127, colBot = -1;
            if (x >= mx0 && x <= mx1)
            {
                for (int16_t y = my0; y <= my1; ++y)
                {
                    if (isMaskPixelSet(mask, x, y))
                    {
                        if (y < colTop)
                            colTop = y;
                        colBot = y;
                    }
                }
            }
            bool inSocketCol = (colBot >= colTop);
            float u = (float(x) - float(mx0)) / mw;
            u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
            float centerArch = 1.0f - (2.0f * u - 1.0f) * (2.0f * u - 1.0f);

            float upperY = float(my0) - 3.0f;
            if (hasUpper)
            {
                float slopeDrop = 0.0f;
                if (std::fabs(browSlope) > 0.02f)
                {
                    bool dropRight = (browSlope > 0.0f) ? isLeft : !isLeft;
                    float t = dropRight ? u : (1.0f - u);
                    slopeDrop = mh * 0.48f * std::fabs(browSlope) * t;
                }
                float moodUpperY = float(my0) + mh * topLid + slopeDrop - 1.6f * centerArch;
                if (_blinkAmount > 0.02f)
                {
                    float startY = (topLid > 0.02f || std::fabs(browSlope) > 0.02f)
                                       ? std::fmax(float(my0), moodUpperY)
                                       : float(my0);
                    upperY = startY + (creaseY - startY) * _blinkAmount;
                }
                else
                    upperY = moodUpperY;
            }

            float lowerY = float(my1) + 3.0f;
            if (hasLower)
            {
                float moodLowerY = float(my1) - mh * bottomLid;
                if (happyCurve > 0.02f)
                {
                    float happyY = float(my1) - mh * 0.50f * happyCurve * (0.25f + 0.75f * centerArch);
                    if (happyY < moodLowerY)
                        moodLowerY = happyY;
                }
                if (_blinkAmount > 0.02f)
                {
                    float startY = (bottomLid > 0.02f || happyCurve > 0.02f)
                                       ? std::fmin(float(my1), moodLowerY)
                                       : float(my1);
                    lowerY = startY + (creaseY - startY) * _blinkAmount;
                }
                else
                    lowerY = moodLowerY;
            }

            int16_t uyInt = static_cast<int16_t>(std::lround(upperY));
            if (hasUpper)
            {
                setLit(false);
                for (int16_t y = clearTopY; y < uyInt; ++y)
                    if (!internalShutterOnly || isMaskPixelSet(mask, x, y))
                        drawPixelV(x, y);
                if (inSocketCol && uyInt >= colTop - 1 && uyInt <= colBot + 1)
                {
                    setLit(true);
                    drawPixelV(x, uyInt);
                    drawPixelV(x, uyInt + 1);
                    if (isBrightSclera && _blinkAmount < 0.80f && (uyInt + 2) <= colBot)
                    {
                        setLit(false);
                        drawPixelV(x, uyInt + 2);
                    }
                }
            }

            int16_t lyInt = static_cast<int16_t>(std::lround(lowerY));
            if (hasLower)
            {
                setLit(false);
                for (int16_t y = lyInt + 1; y <= clearBotY; ++y)
                    if (!internalShutterOnly || isMaskPixelSet(mask, x, y))
                        drawPixelV(x, y);
                if (inSocketCol && lyInt <= colBot + 1 && lyInt >= colTop - 1)
                {
                    setLit(true);
                    if (!hasUpper || (lyInt - 1) >= uyInt)
                        drawPixelV(x, lyInt - 1);
                    if (!hasUpper || lyInt >= uyInt)
                        drawPixelV(x, lyInt);
                    if (isBrightSclera && _blinkAmount < 0.80f && (lyInt - 2) >= colTop &&
                        (!hasUpper || (lyInt - 2) > (uyInt + 1)))
                    {
                        setLit(false);
                        drawPixelV(x, lyInt - 2);
                    }
                }
            }
        }
        setLit(true);
    }

    void drawAnimatedBrow(const Eyes::BitmapSprite &brow, bool isLeft, float lookX, float lookY)
    {
        if (!brow.data)
            return;
        float surpriseAmt = (_currentPose.scaleY > 1.0f) ? ((_currentPose.scaleY - 1.0f) / 0.22f) : 0.0f;
        float angryAmt = (_currentPose.browSlope > 0.0f) ? _currentPose.browSlope : 0.0f;
        float sadAmt = (_currentPose.browSlope < 0.0f) ? -_currentPose.browSlope : 0.0f;
        float asym = _currentPose.asymmetry;

        float dx = lookX * 0.20f;
        float dy = lookY * 0.28f + 1.5f * _blinkAmount - 5.0f * surpriseAmt -
                   2.5f * _currentPose.happyCurve + 3.5f * _currentPose.topLid + 3.0f * angryAmt -
                   1.0f * sadAmt;
        float slope = (isLeft ? 7.0f : -7.0f) * angryAmt + (isLeft ? -7.0f : 7.0f) * sadAmt;
        dx += (isLeft ? 2.0f : -2.0f) * angryAmt;

        if (asym > 0.01f)
        {
            if (isLeft)
            {
                dy += 2.5f * asym;
                slope += 5.0f * asym;
            }
            else
            {
                dy -= 5.0f * asym;
                slope -= 4.0f * asym;
            }
        }

        setLit(true);
        drawXBitmapV(brow.x + static_cast<int16_t>(std::lround(dx)),
                     brow.y + static_cast<int16_t>(std::lround(dy)), brow.width, brow.height,
                     brow.data, static_cast<int8_t>(std::lround(slope)));
    }

    void applyExpressionMasks(int16_t cx, int16_t cy, int16_t w, int16_t h, bool isLeft, float topLid,
                              float bottomLid, float happyCurve, float browSlope)
    {
        int16_t left = cx - w / 2, right = left + w - 1;
        int16_t top = cy - h / 2, bottom = top + h - 1;
        setLit(false);

        int16_t topCut = 0;
        if (topLid > 0.01f)
        {
            topCut = static_cast<int16_t>(std::lround(h * topLid));
            drawBoxV(left - 2, top - 2, w + 4, topCut + 2);
        }
        if (bottomLid > 0.01f)
        {
            int16_t botCut = static_cast<int16_t>(std::lround(h * bottomLid));
            drawBoxV(left - 2, bottom - botCut + 1, w + 4, botCut + 3);
        }
        if (std::fabs(browSlope) > 0.01f)
        {
            int16_t slopeDrop = static_cast<int16_t>(std::lround(h * 0.48f * std::fabs(browSlope)));
            int16_t browY = top + topCut - 2;
            bool dropRight = (browSlope > 0.0f) ? isLeft : !isLeft;
            if (dropRight)
                drawTriangleV(left - 2, browY, right + 2, browY, right + 2, browY + slopeDrop);
            else
                drawTriangleV(left - 2, browY, right + 2, browY, left - 2, browY + slopeDrop);
        }
        if (happyCurve > 0.01f)
        {
            int16_t rx = w / 2 + 3, ry = h / 2;
            int16_t lift = static_cast<int16_t>(std::lround(h * 0.52f * happyCurve));
            drawEllipseV(cx, bottom + ry - lift, rx, ry);
        }
        if (_blinkAmount > 0.01f)
        {
            int16_t creaseY = top + static_cast<int16_t>(std::lround(h * 0.72f));
            int16_t maxTopClose = creaseY - top - 1;
            int16_t maxBotClose = bottom - creaseY - 1;
            if (maxTopClose < 1)
                maxTopClose = 1;
            if (maxBotClose < 0)
                maxBotClose = 0;
            int16_t topClose = static_cast<int16_t>(std::lround(maxTopClose * _blinkAmount));
            int16_t botClose = static_cast<int16_t>(std::lround(maxBotClose * _blinkAmount));
            drawBoxV(left - 2, top - 2, w + 4, topClose + 2);
            if (botClose > 0)
                drawBoxV(left - 2, bottom - botClose + 1, w + 4, botClose + 3);
            if (_blinkAmount > 0.82f)
            {
                setLit(true);
                drawBoxV(left + 2, creaseY - 1, w - 4, 2);
            }
        }
        setLit(true);
    }

    void drawProceduralEye(int16_t cx, int16_t cy, int16_t w, int16_t h, int16_t radius,
                           int16_t pupilShiftX, int16_t pupilShiftY)
    {
        switch (_style)
        {
        case Eyes::Style::ROUNDED_RECT:
        case Eyes::Style::TALL_OVAL:
            setLit(true);
            drawRoundedBoxV(cx - w / 2, cy - h / 2, w, h, radius);
            break;
        case Eyes::Style::CIRCLE_PUPIL:
        {
            setLit(true);
            drawEllipseV(cx, cy, w / 2, h / 2);
            float normX = _currentLookX / float(MAX_LOOK_X);
            float normY = _currentLookY / float(MAX_LOOK_Y);
            float sx = std::sqrt(std::fmax(0.35f, 1.0f - (0.68f * normX) * (0.68f * normX)));
            float sy = std::sqrt(std::fmax(0.45f, 1.0f - (0.58f * normY) * (0.58f * normY)));
            float ps = computePupilScale();
            setLit(false);
            drawEllipseV(cx + pupilShiftX, cy + pupilShiftY,
                         static_cast<int16_t>(std::lround(8.0f * ps * sx)),
                         static_cast<int16_t>(std::lround(8.0f * ps * sy)));
            setLit(true);
            drawCircleV(cx + pupilShiftX / 3 - 2, cy + pupilShiftY / 3 - 2, 2);
            break;
        }
        case Eyes::Style::STAR_IRIS:
        {
            int16_t x = cx - w / 2, y = cy - h / 2;
            constexpr int16_t rim = 4;
            setLit(true);
            drawRoundedBoxV(x, y, w, h, radius);
            setLit(false);
            drawRoundedBoxV(x + rim, y + rim, w - rim * 2, h - rim * 2, radius - rim);
            int16_t sx = cx - 2 + pupilShiftX, sy = cy + 1 + pupilShiftY;
            setLit(true);
            drawTriangleV(sx, sy - 9, sx - 3, sy, sx + 3, sy);
            drawTriangleV(sx, sy + 9, sx - 3, sy, sx + 3, sy);
            drawTriangleV(sx - 8, sy, sx, sy - 3, sx, sy + 3);
            drawTriangleV(sx + 8, sy, sx, sy - 3, sx, sy + 3);
            drawCircleV(cx + 7 + pupilShiftX / 2, cy - 9 + pupilShiftY / 2, 2);
            break;
        }
        case Eyes::Style::MECHA_LENS:
        {
            int16_t outerR = (w < h ? w : h) / 2;
            if (outerR > 23)
                outerR = 23;
            setLit(true);
            drawCircleV(cx, cy, outerR);
            setLit(false);
            drawCircleV(cx, cy, outerR - 3);
            drawBoxV(cx - 2, cy - outerR - 1, 5, 5);
            drawBoxV(cx - 2, cy + outerR - 3, 5, 5);
            drawBoxV(cx - outerR - 1, cy - 2, 5, 5);
            drawBoxV(cx + outerR - 3, cy - 2, 5, 5);
            int16_t ix = cx + pupilShiftX, iy = cy + pupilShiftY;
            setLit(true);
            drawCircleV(ix, iy, 12);
            setLit(false);
            drawCircleV(ix, iy, 9);
            setLit(true);
            drawBoxV(ix - 15, iy - 1, 3, 2);
            drawBoxV(ix + 13, iy - 1, 3, 2);
            drawCircleV(ix, iy, 4);
            break;
        }
        case Eyes::Style::MINIMAL_DOTS:
            setLit(true);
            drawEllipseV(cx, cy, w / 2, h / 2);
            break;
        default:
            break;
        }
    }

  public:
    explicit EyeRenderer(GFXcanvas16 &canvas) : _canvas(canvas) {}

    void begin()
    {
        _targetPose = getMoodPose(_mood);
        _currentPose = _targetPose;
        _nextAutoBlinkMs = millis() + nextJitteredBlinkDelay();
    }

    void setStyle(Eyes::Style style)
    {
        if (style < Eyes::Style::COUNT)
            _style = style;
    }

    void setMood(Eyes::Mood mood)
    {
        if (mood < Eyes::Mood::COUNT && _mood != mood)
        {
            _mood = mood;
            _targetPose = getMoodPose(mood);
        }
    }

    void setColor(uint16_t color)
    {
        _fgColor = color;
    }

    void lookAt(int8_t xOffset, int8_t yOffset)
    {
        float nextX = float(clampLook(xOffset, MAX_LOOK_X));
        float nextY = float(clampLook(yOffset, MAX_LOOK_Y));
        if (std::fabs(nextX - _targetLookX) >= BIG_SACCADE_BLINK_THRESHOLD)
            blink();
        _targetLookX = nextX;
        _targetLookY = nextY;
    }

    void blink()
    {
        if (!_isBlinking)
        {
            _isBlinking = true;
            _blinkStartMs = millis();
        }
    }

    void update(uint32_t now)
    {
        if (_pendingDoubleBlink && !_isBlinking && int32_t(now - _doubleBlinkAtMs) >= 0)
        {
            _pendingDoubleBlink = false;
            blink();
        }
        else if (_autoBlinkEnabled && !_isBlinking && !_pendingDoubleBlink &&
                 int32_t(now - _nextAutoBlinkMs) >= 0)
        {
            blink();
            _nextAutoBlinkMs = now + nextJitteredBlinkDelay();
            if (random(0, 100) < 18)
            {
                _pendingDoubleBlink = true;
                _doubleBlinkAtMs = now + BLINK_CLOSE_MS + BLINK_OPEN_MS + DOUBLE_BLINK_GAP_MS;
            }
        }

        if (_isBlinking)
        {
            uint32_t elapsed = now - _blinkStartMs;
            if (elapsed < BLINK_CLOSE_MS)
                _blinkAmount = float(elapsed) / float(BLINK_CLOSE_MS);
            else if (elapsed < BLINK_CLOSE_MS + BLINK_OPEN_MS)
            {
                float openT = float(elapsed - BLINK_CLOSE_MS) / float(BLINK_OPEN_MS);
                float rem = 1.0f - openT;
                _blinkAmount = rem * rem;
            }
            else
            {
                _blinkAmount = 0.0f;
                _isBlinking = false;
            }
        }

        auto smooth = [](float &cur, float tgt, float k) {
            cur = std::fabs(tgt - cur) > 0.005f ? lerpValue(cur, tgt, k) : tgt;
        };
        smooth(_currentPose.scaleX, _targetPose.scaleX, POSE_SMOOTHING);
        smooth(_currentPose.scaleY, _targetPose.scaleY, POSE_SMOOTHING);
        smooth(_currentPose.topLid, _targetPose.topLid, POSE_SMOOTHING);
        smooth(_currentPose.bottomLid, _targetPose.bottomLid, POSE_SMOOTHING);
        smooth(_currentPose.happyCurve, _targetPose.happyCurve, POSE_SMOOTHING);
        smooth(_currentPose.browSlope, _targetPose.browSlope, POSE_SMOOTHING);
        smooth(_currentPose.asymmetry, _targetPose.asymmetry, POSE_SMOOTHING);
        smooth(_currentLookX, _targetLookX, LOOK_SMOOTHING);
        smooth(_currentLookY, _targetLookY, LOOK_SMOOTHING);
    }

    void draw(int16_t centerY)
    {
        _ox = -8;
        _oy = centerY - 64;
        setLit(true);

#if ROBOT_EYES_ENABLE_BITMAPS
        const Eyes::LayeredBitmapEye *bmp = EyeBitmaps::getBitmapSet(_style);
        if (bmp != nullptr)
        {
            bool hasIris = (bmp->iris.style != Eyes::IrisStyle::NONE);
            float normX = _currentLookX / float(MAX_LOOK_X);
            float normY = _currentLookY / float(MAX_LOOK_Y);
            int16_t shiftX = hasIris ? 0 : static_cast<int16_t>(std::lround(_currentLookX * 0.45f));
            int16_t shiftY = hasIris ? 0 : static_cast<int16_t>(std::lround(_currentLookY * 0.35f));

            const Eyes::BitmapSprite *eyeSprites[2] = {&bmp->leftEye, &bmp->rightEye};
            const Eyes::BitmapSprite *maskSprites[2] = {&bmp->leftMask, &bmp->rightMask};
            for (uint8_t side = 0; side < 2; ++side)
            {
                bool isLeft = (side == 0);
                const Eyes::BitmapSprite &eye = *eyeSprites[side];
                if (!eye.data)
                    continue;
                int16_t drawX = eye.x + shiftX, drawY = eye.y + shiftY;
                float topLid = _currentPose.topLid;
                float browSlope = _currentPose.browSlope;
                if (_currentPose.asymmetry > 0.01f && isLeft)
                {
                    topLid += 0.28f * _currentPose.asymmetry;
                    browSlope += 0.30f * _currentPose.asymmetry;
                }
                if (normY > 0.0f)
                {
                    topLid += 0.22f * normY;
                    if (topLid > 0.72f)
                        topLid = 0.72f;
                }
                setLit(true);
                drawXBitmapV(drawX, drawY, eye.width, eye.height, eye.data);
                if (hasIris)
                {
                    int16_t irisCx = isLeft ? bmp->iris.leftCx : bmp->iris.rightCx;
                    drawForeshortenedIris(*maskSprites[side], irisCx, bmp->iris.centerY, bmp->iris,
                                          normX, normY);
                    applySocketEyelids(eye, *maskSprites[side], bmp->iris.style, isLeft, topLid,
                                       _currentPose.bottomLid, _currentPose.happyCurve, browSlope);
                }
                else
                {
                    applyExpressionMasks(drawX + eye.width / 2, drawY + eye.height / 2, eye.width,
                                         eye.height, isLeft, topLid, _currentPose.bottomLid,
                                         _currentPose.happyCurve, browSlope);
                }
            }
            setLit(true);
            if (bmp->leftCheek.data)
                drawXBitmapV(bmp->leftCheek.x, bmp->leftCheek.y, bmp->leftCheek.width,
                             bmp->leftCheek.height, bmp->leftCheek.data);
            if (bmp->rightCheek.data)
                drawXBitmapV(bmp->rightCheek.x, bmp->rightCheek.y, bmp->rightCheek.width,
                             bmp->rightCheek.height, bmp->rightCheek.data);
            drawAnimatedBrow(bmp->leftBrow, true, _currentLookX, _currentLookY);
            drawAnimatedBrow(bmp->rightBrow, false, _currentLookX, _currentLookY);
            return;
        }
#endif

        Eyes::Geometry geo = getPresetGeometry(_style);
        int16_t lookX = static_cast<int16_t>(std::lround(_currentLookX));
        int16_t lookY = static_cast<int16_t>(std::lround(_currentLookY));
        int16_t pShiftX = static_cast<int16_t>(std::lround(_currentLookX * 0.35f));
        int16_t pShiftY = static_cast<int16_t>(std::lround(_currentLookY * 0.35f));
        int16_t leftCx = V_WIDTH / 2 - geo.spacing / 2 - geo.width / 2 + lookX;
        int16_t rightCx = V_WIDTH / 2 + geo.spacing / 2 + geo.width / 2 + lookX;
        int16_t baseCy = geo.centerY + lookY;

        for (uint8_t side = 0; side < 2; ++side)
        {
            bool isLeft = (side == 0);
            float scaleX = _currentPose.scaleX, scaleY = _currentPose.scaleY;
            float topLid = _currentPose.topLid, bottomLid = _currentPose.bottomLid;
            float browSlope = _currentPose.browSlope, asym = _currentPose.asymmetry;
            int16_t cx = isLeft ? leftCx : rightCx;
            int16_t cy = baseCy;

            if (asym > 0.01f)
            {
                if (isLeft)
                {
                    scaleX *= (1.0f - 0.04f * asym);
                    scaleY *= (1.0f - 0.06f * asym);
                    cy += static_cast<int16_t>(std::lround(2.0f * asym));
                    topLid += 0.30f * asym;
                    browSlope += 0.35f * asym;
                }
                else
                {
                    scaleX *= (1.0f + 0.12f * asym);
                    scaleY *= (1.0f + 0.14f * asym);
                    cy -= static_cast<int16_t>(std::lround(3.0f * asym));
                }
            }
            float normY = _currentLookY / float(MAX_LOOK_Y);
            if (normY > 0.0f)
            {
                topLid += 0.22f * normY;
                if (topLid > 0.72f)
                    topLid = 0.72f;
            }
            int16_t w = static_cast<int16_t>(std::lround(geo.width * scaleX));
            int16_t h = static_cast<int16_t>(std::lround(geo.height * scaleY));
            if (w < 6)
                w = 6;
            if (h < 6)
                h = 6;
            drawProceduralEye(cx, cy, w, h, geo.cornerRadius, pShiftX, pShiftY);
            applyExpressionMasks(cx, cy, w, h, isLeft, topLid, bottomLid, _currentPose.happyCurve,
                                 browSlope);
        }
    }
};
