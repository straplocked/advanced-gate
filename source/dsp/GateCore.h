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

#include "GateStyle.h"
#include <juce_core/juce_core.h>
#include <array>

/** Level of one channel: the highest peak of a short window, which then falls
    exponentially. The window keeps the level of a low note steady between its
    peaks, so the gate does not flutter, and still lets go quickly. */
class LevelDetector
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        configure();
        reset();
    }

    /** Keeps the level, for a change of the oversampling while playing. */
    void changeSampleRate (double newSampleRate)
    {
        sampleRate = newSampleRate;
        configure();
    }

    void setStyle (GateStyle style)
    {
        const auto behavior = getStyleBehavior (style);
        if (juce::exactlyEqual (windowMs, behavior.detectorWindowMs) && juce::exactlyEqual (fallMs, behavior.detectorFallMs))
            return;
        windowMs = behavior.detectorWindowMs;
        fallMs = behavior.detectorFallMs;
        configure();
    }

    void reset()
    {
        parts.fill (0.0f);
        current = windowPeak = level = 0.0f;
        counter = 0;
    }

    /** Takes a sample, returns the level as a gain factor. */
    float process (float sample)
    {
        const float x = std::abs (sample);
        current = std::max (current, x);
        windowPeak = std::max (windowPeak, x);
        if (++counter >= partLength)
        {
            counter = 0;
            parts[index] = current;
            index = (index + 1) % parts.size();
            current = 0.0f;
            windowPeak = *std::max_element (parts.begin(), parts.end());
        }
        level = windowPeak >= level ? windowPeak : windowPeak + (level - windowPeak) * fall;
        if (level < 1.0e-8f)
            level = 0.0f;
        return level;
    }

private:
    void configure()
    {
        partLength = std::max (1, (int) (windowMs * 0.001 * sampleRate / (double) parts.size()));
        fall = (float) std::exp (-1000.0 / (fallMs * sampleRate));
    }

    std::array<float, 8> parts {};
    size_t index = 0;
    double sampleRate = 48000.0;
    float windowMs = 12.0f, fallMs = 4.0f, fall = 0.0f;
    float current = 0.0f, windowPeak = 0.0f, level = 0.0f;
    int partLength = 1, counter = 0;
};

struct GateSettings
{
    float threshold = Constants::kDefaultThreshold;
    float ratio = Constants::kDefaultRatio;
    float knee = Constants::kDefaultKnee;
    float range = Constants::kDefaultRange;
    float hysteresis = Constants::kDefaultHysteresis;
    float attackMs = Constants::kDefaultAttack;
    float holdMs = Constants::kDefaultHold;
    float releaseMs = Constants::kDefaultRelease;
    GateStyle style = GateStyle::Clean;

    bool operator== (const GateSettings&) const = default;
};

/** Turns the level of the trigger into a gain: opens above the threshold, stays
    open for the hold time, and closes below the threshold minus the hysteresis.
    Attack always answers a level that rises, release one that falls. */
class GateCore
{
public:
    void prepare (double newSampleRate);
    void changeSampleRate (double newSampleRate);
    void reset();
    void set (const GateSettings&);

    /** Takes the level in dB, returns the gain as a factor. */
    float process (float levelDB);

    float getGainDB() const { return gainDB; }
    bool isActive() const   { return active; }

private:
    void configure();
    float coefficient (double ms) const { return ms <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1000.0 / (ms * sampleRate))); }

    GateSettings settings;
    GateStyleBehavior behavior = getStyleBehavior (GateStyle::Clean);
    double sampleRate = 48000.0;

    float closeAt = 0.0f;
    float attack = 1.0f, release = 1.0f, releaseStep = 1.0f;
    float roundAttack = 1.0f, roundRelease = 1.0f;
    int holdSamples = 0;

    bool active = false;
    int holdLeft = 0;
    float heldTarget = 0.0f;
    float gainDB = 0.0f;        // before the rounding
    float gain = 1.0f;          // the same as a factor
    float output = 1.0f;
};
