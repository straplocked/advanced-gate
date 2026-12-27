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

#include "TransferCurve.h"
#include "LevelHistory.h"
#include "LevelMeterComponent.h"
#include "GainReductionDisplay.h"
#include "../../metering/LevelMeterData.h"
#include "../../metering/PeakHoldCalculator.h"

class AdvancedGateProcessor;

/** The upper part of the window: curve, scrolling levels and meters. */
class GateDisplay : public juce::Component,
                    private juce::Timer
{
public:
    explicit GateDisplay (AdvancedGateProcessor&);
    ~GateDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;

    // Each new meter frame with the meter range in dB. Called also while the
    // display is hidden: the frames have only one reader.
    std::function<void (const MeterFrame&, float)> onMeterFrame;

private:
    void timerCallback() override;

    AdvancedGateProcessor& processor;
    TransferCurve curve;
    LevelHistory history;
    LevelMeterComponent inputMeter, outputMeter;
    GainReductionDisplay gainMeter;
    PeakHoldCalculator inputPeakL, inputPeakR, outputPeakL, outputPeakR;
    juce::Rectangle<int> lamp;
    bool open = false, ducking = false;
    int openTicks = 0;
    float currentGain = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateDisplay)
};
