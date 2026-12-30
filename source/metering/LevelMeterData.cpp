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

#include "LevelMeterData.h"
#include <cmath>
#include <algorithm>

void LevelMeterData::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;
    meterBuffer.resize (1);
    reset();
}

void LevelMeterData::reset()
{
    currentFrame = {};
}

void LevelMeterData::pushInputLevel (const juce::AudioBuffer<float>& buffer)
{
    int numSamples = buffer.getNumSamples();
    currentFrame.inputL = computePeakDB (buffer.getReadPointer (0), numSamples);
    if (buffer.getNumChannels() >= 2)
        currentFrame.inputR = computePeakDB (buffer.getReadPointer (1), numSamples);
    else
        currentFrame.inputR = currentFrame.inputL;
}

void LevelMeterData::pushOutputLevel (const juce::AudioBuffer<float>& buffer)
{
    int numSamples = buffer.getNumSamples();
    currentFrame.outputL = computePeakDB (buffer.getReadPointer (0), numSamples);
    if (buffer.getNumChannels() >= 2)
        currentFrame.outputR = computePeakDB (buffer.getReadPointer (1), numSamples);
    else
        currentFrame.outputR = currentFrame.outputL;

    publishFrame();
}

void LevelMeterData::pushGainReduction (float grL, float grR)
{
    reduction.store (juce::jmin (0.0f, grL, grR), std::memory_order_relaxed);
    currentFrame.grL = grL;
    currentFrame.grR = grR;
}

void LevelMeterData::publishFrame()
{
    auto* dest = meterBuffer.getWritePointer();
    dest[0] = currentFrame;
    meterBuffer.finishWrite();
}

float LevelMeterData::computePeakDB (const float* data, int numSamples) const
{
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        peak = std::max (peak, std::abs (data[i]));

    if (peak < 1e-10f)
        return Constants::kMeterSilenceDB;

    return 20.0f * std::log10 (peak);
}
