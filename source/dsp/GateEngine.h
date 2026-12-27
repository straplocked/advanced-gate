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
#include "GateCore.h"
#include "SidechainEQ.h"
#include "Oversampler.h"
#include "MidSideProcessor.h"
#include "AutoThreshold.h"
#include "MIDITrigger.h"
#include "HostSyncPulse.h"
#include "DelayLine.h"
#include "../parameters/GateParameterAttachment.h"
#include "../metering/LevelMeterData.h"
#include "../metering/HistoryFifo.h"
#include <vector>
#include <array>
#include <atomic>

class GateEngine
{
public:
    GateEngine();

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    void updateParameters (const GateParameters& params);

    // Real-time safe for any block size: blocks longer than the prepared
    // maximum are processed in sub-blocks.
    void process (juce::AudioBuffer<float>& buffer,
                  const juce::AudioBuffer<float>* sidechainBuffer,
                  const juce::MidiBuffer& midiMessages,
                  juce::AudioPlayHead* playHead);

    LevelMeterData& getMeterData() { return meterData; }
    HistoryFifo& getHistory() { return history; }

    // Total latency in samples at the host rate (lookahead + oversampling filters).
    int getLatencySamples() const;
    int getMaxLatencySamples() const { return dryDelay.getMaxDelay(); }

    // True while a lookahead/oversampling change is being faded in or out.
    bool isLatencyTransitionActive() const { return transition != Transition::idle; }

    // Lookahead/oversampling changes during playback are faded out, applied
    // at silence, held until the new path is primed, then faded back in.
    static constexpr double kTransitionFadeMs = 10.0;

    // For the display (message thread). The level that the threshold is compared
    // with, and how far sidechain level and auto threshold shift the threshold
    // against the level of the trigger as it comes in.
    float getTriggerLevelDB() const { return displayTriggerDB.load (std::memory_order_relaxed); }
    float getThresholdOffsetDB() const { return displayOffsetDB.load (std::memory_order_relaxed); }
    bool isOpen() const { return displayOpen.load (std::memory_order_relaxed); }

    // The trigger signal of the last block after the sidechain EQ, for the
    // analyzer (audio thread, right after process()).
    const juce::AudioBuffer<float>& getTriggerSignal() const { return scEQBuffer; }
    int getNumTriggerSamples() const { return numTriggerSamples; }

private:
    void processChunk (juce::AudioBuffer<float>& buffer,
                       const juce::AudioBuffer<float>* sidechainBuffer,
                       const juce::MidiBuffer& midiMessages,
                       int midiOffset,
                       juce::AudioPlayHead* playHead);

    void prepareRateDependent (double processingRate);
    void applyCoreParameters();

    // Latency-changing settings (lookahead, oversampling) requested by the
    // parameters vs. the ones the audio path currently runs with.
    int computeTargetLookahead (const GateParameters& params) const;
    void prepareTriggerGains (const juce::AudioBuffer<float>& trigger, int numSamples, bool isPulse);
    void renderAuditionedPulse (float* output, int numSamples);
    void pushHistory (const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output);
    bool latencyChangePending() const;
    void applyLatencyChange();   // switches to the targets (at silence)
    void applyTransitionGain (juce::AudioBuffer<float>& buffer);

    enum class Transition { idle, fadingOut, holding, fadingIn };

    double currentSampleRate = 44100.0;
    double processingRate = 44100.0;  // sample rate the detector/envelope run at
    int currentBlockSize = 512;
    int preparedChannels = 2;
    int targetFactorIndex = 0;
    int targetLookaheadSamples = 0;

    Transition transition = Transition::idle;
    float transitionGain = 1.0f;   // 0..1, shaped with smoothstep when applied
    float transitionStep = 0.0f;   // per host sample
    int transitionHold = 0;        // samples of silence left before fading in
    bool hasProcessed = false;     // audio has run since prepare/reset
    int samplesSinceFactorSwitch = 0;   // host samples the current wet path has run (saturating)

    // Per channel: left and right, or mid and side
    std::array<LevelDetector, 2> detectors;
    std::array<GateCore, 2> cores;
    SidechainEQ sidechainEQ;

    Oversampler oversampler;     // main signal
    Oversampler scOversampler;   // external sidechain (same filters => same latency)
    AutoThreshold autoThreshold;
    MIDITrigger midiTrigger;
    HostSyncPulse hostSyncPulse;

    // Lookahead delay line (runs at the oversampled rate)
    std::vector<std::vector<float>> lookaheadBuffer;
    int lookaheadWritePos = 0;
    int lookaheadSamples = 0;   // at host rate

    // Delays the trigger when a fixed maximum lookahead is longer than the
    // lookahead in use (oversampled rate)
    std::array<std::vector<float>, 2> triggerDelay;
    int triggerDelayPos = 0;

    // Dry path, delayed by the total latency so mix/delta stay aligned
    juce::AudioBuffer<float> dryBuffer;
    DelayLine dryDelay;

    // Post-SC-EQ sidechain buffer for enhanced audition (host rate)
    juce::AudioBuffer<float> scEQBuffer;
    int numTriggerSamples = 0;
    DelayLine auditionDelay;
    double pulseTonePhase = 0.0;

    // What the gate did at every host sample, for the scrolling display
    std::vector<HistoryColumn> trace;
    HistoryColumn column;
    int columnSamples = 0, columnLength = 240;
    HistoryFifo history;

    // Trigger gain per host sample: sidechain level and auto threshold
    std::vector<float> triggerGain;

    // MIDI trigger / host sync envelope buffer (mono, host rate)
    std::vector<float> triggerBuffer;

    // Smoothed gains (zipper-free automation)
    juce::SmoothedValue<float> inGainL, inGainR, outGainL, outGainR, wetGainSm, mixSm,
                               wetPanA, wetPanB, dryGainSm, scLevelSm;
    std::array<juce::SmoothedValue<float>*, 10> smoothers()
    {
        return { &inGainL, &inGainR, &outGainL, &outGainR, &wetGainSm, &mixSm, &wetPanA, &wetPanB, &dryGainSm, &scLevelSm };
    }

    // Current parameters (cached)
    GateParameters cachedParams;
    std::atomic<float> displayTriggerDB { -100.0f }, displayOffsetDB { 0.0f };
    std::atomic<bool> displayOpen { false };

    // Metering
    LevelMeterData meterData;
};
