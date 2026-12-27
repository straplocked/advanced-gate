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

#include <cmath>
#include <algorithm>

// Auto threshold: makes the threshold independent of how loud the material
// comes in. It follows how loud the hits, notes or words are and scales the
// trigger so that they reach a fixed level, which is the same as moving the
// threshold along with the music. What a gate removes, the bleed and the pauses,
// lies far below and must not count: there the level it knows sinks so slowly
// that a long pause does not open the gate for the noise.
class AutoThreshold
{
public:
    static constexpr float kReferenceDB = -6.0f;    // the level of loud material at which it changes nothing
    static constexpr float kMaxOffsetDB = 40.0f;
    static constexpr float kPauseDB = 15.0f;        // this far below the music it is a pause
    static constexpr double kRiseSeconds = 0.05, kFallSeconds = 6.0;
    static constexpr double kPauseFallDBPerSecond = 0.3;

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        decay = (float) std::exp (-1.0 / (0.05 * sampleRate));
        reset();
    }

    void reset()
    {
        envelope = 0.0f;
        loudDB = kReferenceDB;
        heard = false;
        gain = 1.0f;
        step = 0.0f;
        counter = 0;
    }

    // Takes the peak of one sample over all channels, returns the gain for the
    // trigger signal. Runs per sample, so it does not depend on the buffer size.
    float processSample (float peak)
    {
        envelope = std::max (peak, envelope * decay);
        if (++counter >= kInterval)
        {
            counter = 0;
            update();
        }
        gain += step;
        return gain;
    }

    // How far the threshold has moved, in dB
    float getThresholdOffset() const { return heard ? offsetFor (loudDB) : 0.0f; }

private:
    static constexpr int kInterval = 32;

    static float offsetFor (float level) { return std::clamp (level - kReferenceDB, -kMaxOffsetDB, kMaxOffsetDB); }

    void update()
    {
        const float level = 20.0f * std::log10 (std::max (envelope, 1.0e-6f));
        if (level > -70.0f)
        {
            const double dt = kInterval / sampleRate;
            if (! heard)
                loudDB = level;
            heard = true;
            if (level > loudDB)
                loudDB += (level - loudDB) * (float) (1.0 - std::exp (-dt / kRiseSeconds));
            else if (level > loudDB - kPauseDB)
                loudDB += (level - loudDB) * (float) (1.0 - std::exp (-dt / kFallSeconds));
            else
                loudDB -= (float) (kPauseFallDBPerSecond * dt);
        }
        const float target = std::pow (10.0f, -getThresholdOffset() / 20.0f);
        step = (target - gain) / (float) kInterval;
    }

    double sampleRate = 44100.0;
    bool heard = false;
    float decay = 0.0f, envelope = 0.0f;
    float loudDB = kReferenceDB;
    float gain = 1.0f, step = 0.0f;
    int counter = 0;
};
