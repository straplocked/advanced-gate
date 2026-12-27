/*
 * Advanced Gate - Open-source gate and expander plugin
 * Copyright (C) 2026 Advanced Gate contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#pragma once

#include "../utils/Constants.h"
#include <algorithm>
#include <cmath>

enum class GateStyle
{
    Clean = 0,      // steady and smooth, no flutter
    Classic,        // quick, exponential release like the hardware gates
    Vocal,          // opens gently on soft sounds such as breaths, fast on words
    Guitar,         // closes along with the natural decay of a note
    Upward,         // expands upwards: what is above the threshold gets louder
    Ducking         // the reverse: what is above the threshold turns the track down
};

/** What a style changes. Everything else is the same for all of them. */
struct GateStyleBehavior
{
    float detectorWindowMs;     // the level is the highest peak of this long
    float detectorFallMs;       // then it falls with this time constant
    float hysteresisScale;      // share of the Hysteresis setting
    float kneeOffset;           // dB added to the knee
    float softAttack;           // how much slower it opens when the level just reaches the threshold
    float rounding;             // rounds the corners of the gain movement, share of the attack time
    bool exponentialRelease;    // fast at first, then slower; otherwise an even fade in dB
};

inline GateStyleBehavior getStyleBehavior (GateStyle style)
{
    switch (style)
    {
        case GateStyle::Classic:  return { 6.0f,  3.0f,  1.0f, 0.0f, 1.3f, 0.0f, true };
        case GateStyle::Vocal:    return { 15.0f, 10.0f, 1.0f, 4.0f, 6.0f, 0.5f, false };
        case GateStyle::Guitar:   return { 12.0f, 18.0f, 0.4f, 6.0f, 2.0f, 0.4f, false };
        case GateStyle::Upward:   return { 10.0f, 12.0f, 0.4f, 4.0f, 1.5f, 0.4f, true };
        case GateStyle::Ducking:  return { 12.0f, 8.0f,  1.0f, 0.0f, 1.0f, 0.5f, false };
        case GateStyle::Clean:    break;
    }
    return { 12.0f, 4.0f, 1.0f, 0.0f, 1.5f, 0.5f, false };
}

/** The gain for a steady level. The audio path and the display both use it, so
    the curve on the screen is the curve you hear. */
namespace StaticCurve
{
    constexpr float kMaxBoostDB = 12.0f;            // of the Upward style
    constexpr float kSilenceDB = -Constants::kMaxRange;     // the bottom of the range mutes

    inline float effectiveKnee (float knee, GateStyle style)
    {
        return std::max (0.0f, knee + getStyleBehavior (style).kneeOffset);
    }

    inline float effectiveHysteresis (float hysteresis, GateStyle style)
    {
        return hysteresis * getStyleBehavior (style).hysteresisScale;
    }

    /** How far x is past a corner at 0 that a knee rounds off. */
    inline float softCorner (float x, float knee)
    {
        if (x <= 0.0f)
            return 0.0f;
        return x < knee ? x * x / (2.0f * knee) : x - 0.5f * knee;
    }

    /** Gain in dB. `active` means that the level reached the threshold and has
        not yet fallen below the threshold minus the hysteresis. */
    inline float gainDB (float level, bool active, float threshold, float ratio, float knee,
                         float range, float hysteresis, GateStyle style)
    {
        const float k = effectiveKnee (knee, style);
        const float closeAt = threshold - effectiveHysteresis (hysteresis, style);
        switch (style)
        {
            case GateStyle::Ducking:
                return active ? -std::min (range, (ratio - 1.0f) * softCorner (level - closeAt, k)) : 0.0f;

            case GateStyle::Upward:
                // At most 1:2, and never up past full scale
                return active ? std::min ({ (1.0f - 1.0f / ratio) * softCorner (level - closeAt, k),
                                            range, kMaxBoostDB, std::max (0.0f, -level) })
                              : 0.0f;

            case GateStyle::Clean:
            case GateStyle::Classic:
            case GateStyle::Vocal:
            case GateStyle::Guitar:
                break;
        }
        return active ? 0.0f : -std::min (range, (ratio - 1.0f) * softCorner (threshold - level, k));
    }
}
