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

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../dsp/GateCore.h"
#include <deque>

/** Input level across, output level up: what the gate does to each level. The
    dot is the level at the moment. */
class TransferCurve : public juce::Component
{
public:
    TransferCurve();

    /** `level` is what the threshold is compared with, `gain` what the gate does to it, in dB. */
    void update (const GateSettings&, float level, float gain);
    void paint (juce::Graphics&) override;
    void resized() override { curve.clear(); }

private:
    juce::Point<float> position (float inputDB, float outputDB) const;
    void rebuild();

    GateSettings settings;
    float level = -100.0f, gain = 0.0f;
    juce::Path curve, openCurve;
    std::deque<juce::Point<float>> trail;       // input and output, newest last

    static constexpr float kMinDB = Constants::kMinThreshold, kMaxDB = 0.0f;
    static constexpr size_t kTrailLength = 24;
};
