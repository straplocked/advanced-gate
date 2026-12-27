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

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterIDs.h"
#include "../dsp/GateCore.h"
#include "../dsp/SidechainEQ.h"
#include "../utils/Constants.h"
#include <array>

inline std::array<SidechainBand, SidechainEQ::kNumBands> defaultSidechainBands()
{
    return { { { false, 20.0f,    0.0f, 1.0f,    1, SidechainBand::LowCut,    0 },
               { false, 200.0f,   0.0f, 0.7071f, 1, SidechainBand::LowShelf,  0 },
               { true,  1000.0f,  0.0f, 1.0f,    1, SidechainBand::Bell,      0 },
               { true,  3000.0f,  0.0f, 1.0f,    1, SidechainBand::Bell,      0 },
               { false, 8000.0f,  0.0f, 0.7071f, 1, SidechainBand::HighShelf, 0 },
               { false, 20000.0f, 0.0f, 1.0f,    1, SidechainBand::HighCut,   0 } } };
}

struct GateParameters
{
    enum StereoMode { leftRight = 0, midSide, midOnly, sideOnly, midGatesSide, sideGatesMid };

    GateSettings gate;
    float lookaheadMs  = Constants::kDefaultLookahead;
    int   lookaheadMax = 0;       // getMaxLookaheadNames(): 0 = latency follows the knob
    bool  autoThresh   = false;

    float inputGain  = 0.0f, inputPan  = 0.0f;
    float outputGain = 0.0f, outputPan = 0.0f;
    float mix        = 100.0f;
    float wetGain    = 0.0f;
    float dryGain    = Constants::kMinDryGain;   // off
    float wetPan     = 0.0f;
    bool  wetPanLR   = false;     // false: M/S

    float stereoLink = 100.0f;
    int   stereoMode = leftRight;

    bool  scExternal  = false;
    bool  midiTrigger = false;
    bool  hostSync    = false;
    int   syncDiv     = 3;        // 1/8
    int   syncShape   = 0;        // square
    float syncSpeed   = 100.0f;
    float syncLength  = 50.0f;
    float scLevel     = 0.0f;
    std::array<SidechainBand, SidechainEQ::kNumBands> scBands = defaultSidechainBands();

    bool  scAudition = false;
    bool  delta      = false;
    int   oversample = 0;
    int   meterScale = Constants::kDefaultMeterScaleIndex;
};

/** Reads all parameters without locks, on any thread. */
class GateParameterAttachment
{
public:
    void init (juce::AudioProcessorValueTreeState& state)
    {
        auto raw = [&state] (const char* id)
        {
            auto* value = state.getRawParameterValue (id);
            jassert (value != nullptr);
            return value;
        };
        threshold = raw (ParamIDs::kThreshold);
        ratio = raw (ParamIDs::kRatio);
        range = raw (ParamIDs::kRange);
        knee = raw (ParamIDs::kKnee);
        hysteresis = raw (ParamIDs::kHysteresis);
        attack = raw (ParamIDs::kAttack);
        hold = raw (ParamIDs::kHold);
        release = raw (ParamIDs::kRelease);
        style = raw (ParamIDs::kStyle);
        lookahead = raw (ParamIDs::kLookahead);
        lookaheadMax = raw (ParamIDs::kLookaheadMax);
        autoThresh = raw (ParamIDs::kAutoThresh);
        inputGain = raw (ParamIDs::kInputGain);
        inputPan = raw (ParamIDs::kInputPan);
        outputGain = raw (ParamIDs::kOutputGain);
        outputPan = raw (ParamIDs::kOutputPan);
        mix = raw (ParamIDs::kMix);
        wetGain = raw (ParamIDs::kWetGain);
        dryGain = raw (ParamIDs::kDryGain);
        wetPan = raw (ParamIDs::kWetPan);
        wetPanMode = raw (ParamIDs::kWetPanMode);
        stereoLink = raw (ParamIDs::kStereoLink);
        stereoMode = raw (ParamIDs::kStereoMode);
        scExternal = raw (ParamIDs::kSCExternal);
        midiTrigger = raw (ParamIDs::kMIDITrigger);
        hostSync = raw (ParamIDs::kHostSync);
        syncDiv = raw (ParamIDs::kSyncDiv);
        syncShape = raw (ParamIDs::kSyncShape);
        syncSpeed = raw (ParamIDs::kSyncSpeed);
        syncLength = raw (ParamIDs::kSyncLength);
        scLevel = raw (ParamIDs::kSCLevel);
        scAudition = raw (ParamIDs::kSCAudition);
        delta = raw (ParamIDs::kDelta);
        oversample = raw (ParamIDs::kOversample);
        meterScale = raw (ParamIDs::kMeterScale);
        for (size_t i = 0; i < bands.size(); ++i)
        {
            const auto& ids = ParamIDs::kSidechainBands[i];
            bands[i] = { raw (ids.on), raw (ids.freq), raw (ids.gain), raw (ids.q), raw (ids.slope), raw (ids.shape), raw (ids.channel) };
        }
    }

    GateParameters getCurrentParameters() const
    {
        auto on = [] (Raw value) { return value->load() >= 0.5f; };
        auto index = [] (Raw value) { return (int) value->load(); };

        GateParameters p;
        p.gate = { threshold->load(), ratio->load(), knee->load(), range->load(), hysteresis->load(),
                   attack->load(), hold->load(), release->load(), (GateStyle) index (style) };
        p.lookaheadMs = lookahead->load();
        p.lookaheadMax = index (lookaheadMax);
        p.autoThresh = on (autoThresh);
        p.inputGain = inputGain->load();
        p.inputPan = inputPan->load();
        p.outputGain = outputGain->load();
        p.outputPan = outputPan->load();
        p.mix = mix->load();
        p.wetGain = wetGain->load();
        p.dryGain = dryGain->load();
        p.wetPan = wetPan->load();
        p.wetPanLR = on (wetPanMode);
        p.stereoLink = stereoLink->load();
        p.stereoMode = index (stereoMode);
        p.scExternal = on (scExternal);
        p.midiTrigger = on (midiTrigger);
        p.hostSync = on (hostSync);
        p.syncDiv = index (syncDiv);
        p.syncShape = index (syncShape);
        p.syncSpeed = syncSpeed->load();
        p.syncLength = syncLength->load();
        p.scLevel = scLevel->load();
        p.scAudition = on (scAudition);
        p.delta = on (delta);
        p.oversample = index (oversample);
        p.meterScale = index (meterScale);
        for (size_t i = 0; i < bands.size(); ++i)
        {
            const auto& b = bands[i];
            p.scBands[i] = { on (b[0]), b[1]->load(), b[2]->load(), b[3]->load(), index (b[4]), index (b[5]), index (b[6]) };
        }
        return p;
    }

private:
    using Raw = std::atomic<float>*;
    Raw threshold {}, ratio {}, range {}, knee {}, hysteresis {}, attack {}, hold {}, release {}, style {};
    Raw lookahead {}, lookaheadMax {}, autoThresh {};
    Raw inputGain {}, inputPan {}, outputGain {}, outputPan {}, mix {}, wetGain {}, dryGain {}, wetPan {}, wetPanMode {};
    Raw stereoLink {}, stereoMode {};
    Raw scExternal {}, midiTrigger {}, hostSync {}, syncDiv {}, syncShape {}, syncSpeed {}, syncLength {}, scLevel {};
    Raw scAudition {}, delta {}, oversample {}, meterScale {};
    std::array<std::array<Raw, 7>, SidechainEQ::kNumBands> bands {};
};
