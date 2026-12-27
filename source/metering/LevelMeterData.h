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

#include <juce_audio_basics/juce_audio_basics.h>
#include <pfs_core/pfs_core.h>
#include "../utils/Constants.h"
#include <array>
#include <atomic>

struct MeterFrame
{
    float inputL = Constants::kMeterSilenceDB;
    float inputR = Constants::kMeterSilenceDB;
    float outputL = Constants::kMeterSilenceDB;
    float outputR = Constants::kMeterSilenceDB;
    float grL = 0.0f;
    float grR = 0.0f;
};

class LevelMeterData
{
public:
    LevelMeterData() = default;

    void prepare (double sampleRate);
    void reset();

    void pushInputLevel (const juce::AudioBuffer<float>& buffer);
    void pushOutputLevel (const juce::AudioBuffer<float>& buffer);
    void pushGainReduction (float grL, float grR);

    pfs::TripleBuffer<MeterFrame>& getBuffer() { return meterBuffer; }

private:
    void publishFrame();
    float computePeakDB (const float* data, int numSamples) const;

    pfs::TripleBuffer<MeterFrame> meterBuffer;
    MeterFrame currentFrame;
    double currentSampleRate = 44100.0;
};
