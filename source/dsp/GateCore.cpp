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
#include "GateCore.h"
#include "../utils/MathUtils.h"

namespace
{
    // The bottom of the range is silence, not just a low level
    float toFactor (float dB) { return dB <= StaticCurve::kSilenceDB ? 0.0f : MathUtils::dbToGain (dB); }
}

void GateCore::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    configure();
    reset();
}

void GateCore::changeSampleRate (double newSampleRate)
{
    holdLeft = (int) (holdLeft * newSampleRate / sampleRate);
    sampleRate = newSampleRate;
    configure();
}

void GateCore::reset()
{
    active = false;
    holdLeft = 0;
    heldTarget = 0.0f;
    // As if it had been silent for a long time
    gainDB = StaticCurve::gainDB (Constants::kMeterSilenceDB, false, settings.threshold, settings.ratio, settings.knee,
                                  settings.range, settings.hysteresis, settings.style);
    output = gain = toFactor (gainDB);
}

void GateCore::set (const GateSettings& newSettings)
{
    if (newSettings == settings)
        return;
    settings = newSettings;
    configure();
}

void GateCore::configure()
{
    behavior = getStyleBehavior (settings.style);
    closeAt = settings.threshold - StaticCurve::effectiveHysteresis (settings.hysteresis, settings.style);

    // A knob time is how long the movement takes to 95 %, which is three time
    // constants. The rounding takes its share of that time.
    attack = coefficient (settings.attackMs * (1.0f - 0.5f * behavior.rounding) / 3.0f);
    roundAttack = coefficient (settings.attackMs * 0.5f * behavior.rounding / 3.0f);
    roundRelease = behavior.rounding > 0.0f ? coefficient (std::min (3.0f, settings.releaseMs * 0.1f)) : 1.0f;
    release = coefficient (settings.releaseMs / (behavior.exponentialRelease ? 3.0f : 8.0f));
    // An even fade over the range, or over what is left of a deeper one that was
    // set before; the last few dB ease out
    const float distance = settings.style == GateStyle::Upward ? StaticCurve::kMaxBoostDB
                                                                      : std::max ({ 12.0f, settings.range, std::abs (gainDB) });
    releaseStep = behavior.exponentialRelease ? 1.0e6f : (float) (distance / (settings.releaseMs * 0.001 * sampleRate));
    holdSamples = (int) (settings.holdMs * 0.001 * sampleRate);
}

float GateCore::process (float levelDB)
{
    if (levelDB >= settings.threshold)
        active = true;

    if (active)
    {
        if (levelDB >= closeAt)
            holdLeft = holdSamples;
        else if (holdLeft > 0)
            --holdLeft;
        else
            active = false;
    }

    float target = heldTarget;      // during the hold time
    if (! active || levelDB >= closeAt)
    {
        target = StaticCurve::gainDB (levelDB, active, settings.threshold, settings.ratio, settings.knee,
                                      settings.range, settings.hysteresis, settings.style);
        heldTarget = target;
    }

    if (! juce::exactlyEqual (target, gainDB))
    {
        // A rising level turns the ducking style down and every other style up
        const bool rising = (settings.style == GateStyle::Ducking) == (target < gainDB);
        if (rising)
        {
            float speed = attack;
            if (behavior.softAttack > 1.0f)
            {
                // Slower for a level that only just reaches the threshold
                const float excess = std::clamp ((levelDB - settings.threshold) / 12.0f, 0.0f, 1.0f);
                speed /= behavior.softAttack + (1.0f - behavior.softAttack) * excess;
            }
            if (settings.style == GateStyle::Ducking)
            {
                gainDB += (target - gainDB) * speed;
                if (gainDB - target < 0.01f)
                    gainDB = target;
                gain = toFactor (gainDB);
            }
            else
            {
                // Opens as a factor and not in dB: from silence, most of the
                // way in dB would be inaudible and the gate would seem late
                const float targetGain = toFactor (target);
                gain += (targetGain - gain) * speed;
                gainDB = std::max (StaticCurve::kSilenceDB, MathUtils::gainToDb (gain));
                if (target - gainDB < 0.01f)
                {
                    gainDB = target;
                    gain = targetGain;
                }
            }
        }
        else
        {
            const float distance = target - gainDB;
            gainDB += std::clamp (distance * release, -releaseStep, releaseStep);
            if (std::abs (target - gainDB) < 0.01f)
                gainDB = target;
            gain = toFactor (gainDB);
        }
    }

    const bool attacking = (settings.style == GateStyle::Ducking) == (gain < output);
    output += (gain - output) * (attacking ? roundAttack : roundRelease);
    if (std::abs (gain - output) < 1.0e-6f)
        output = gain;
    return output;
}
