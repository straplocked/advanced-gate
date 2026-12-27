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

#include "GateEngine.h"
#include "../utils/MathUtils.h"
#include <limits>

namespace
{
    constexpr double kGainSmoothingSeconds = 0.02;

    inline int msToSamples (float ms, double sampleRate) { return juce::roundToInt (ms * 0.001 * sampleRate); }

    // Balance law: unity at centre, attenuates the opposite side.
    inline void panGains (float pan, float& left, float& right)
    {
        pan = juce::jlimit (-1.0f, 1.0f, pan);
        left  = pan > 0.0f ? 1.0f - pan : 1.0f;
        right = pan < 0.0f ? 1.0f + pan : 1.0f;
    }

    inline float sanitize (float x)
    {
        // Guards the filter and detector state against NaN/Inf from hostile input.
        return std::isfinite (x) ? x : 0.0f;
    }
}

GateEngine::GateEngine() = default;

void GateEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    currentSampleRate = sampleRate;
    currentBlockSize = juce::jmax (1, maxBlockSize);
    preparedChannels = juce::jlimit (1, 2, numChannels);

    oversampler.prepare (sampleRate, currentBlockSize, preparedChannels);
    scOversampler.prepare (sampleRate, currentBlockSize, 2);
    targetFactorIndex = juce::jlimit (0, Oversampler::kMaxFactorIndex, cachedParams.oversample);
    oversampler.setFactor (targetFactorIndex);
    scOversampler.setFactor (targetFactorIndex);

    autoThreshold.prepare (sampleRate);
    midiTrigger.prepare (sampleRate);
    hostSyncPulse.prepare (sampleRate);

    // Lookahead buffer (max 20 ms) at the highest oversampled rate
    const int maxFactor = 1 << Oversampler::kMaxFactorIndex;
    const int maxLookaheadSamples = (int) std::ceil (Constants::kMaxLookaheadMs * 0.001 * sampleRate) + 1;
    lookaheadBuffer.resize ((size_t) preparedChannels);
    for (auto& ch : lookaheadBuffer)
        ch.assign ((size_t) (maxLookaheadSamples * maxFactor + 1), 0.0f);
    lookaheadWritePos = 0;

    dryBuffer.setSize (preparedChannels, currentBlockSize);
    dryDelay.prepare (preparedChannels, maxLookaheadSamples + oversampler.getMaxLatencySamples());
    scEQBuffer.setSize (preparedChannels, currentBlockSize);
    triggerBuffer.assign ((size_t) currentBlockSize, 0.0f);

    auditionDelay.prepare (preparedChannels, dryDelay.getMaxDelay());
    trace.assign ((size_t) currentBlockSize, {});
    columnLength = juce::jmax (1, juce::roundToInt (HistoryFifo::kColumnSeconds * sampleRate));
    triggerGain.assign ((size_t) currentBlockSize, 1.0f);
    for (auto& line : triggerDelay)
        line.assign ((size_t) (maxLookaheadSamples * maxFactor + 1), 0.0f);

    for (auto* sv : smoothers())
        sv->reset (sampleRate, kGainSmoothingSeconds);

    meterData.prepare (sampleRate);

    transitionStep = (float) (1.0 / juce::jmax (1.0, kTransitionFadeMs * 0.001 * sampleRate));
    prepareRateDependent (oversampler.getUpsampledRate());

    hasProcessed = false;
    updateParameters (cachedParams);
    reset();
}

void GateEngine::prepareRateDependent (double rate)
{
    processingRate = rate;
    for (auto& detector : detectors)
        detector.prepare (rate);
    for (auto& core : cores)
        core.prepare (rate);
    sidechainEQ.prepare (rate);
    for (auto& line : triggerDelay)
        std::fill (line.begin(), line.end(), 0.0f);
    for (auto& ch : lookaheadBuffer)
        std::fill (ch.begin(), ch.end(), 0.0f);
    lookaheadWritePos = 0;
    applyCoreParameters();
}

void GateEngine::reset()
{
    for (auto& detector : detectors)
        detector.reset();
    for (auto& core : cores)
        core.reset();
    column = {};
    columnSamples = 0;
    displayOpen = false;
    sidechainEQ.reset();
    for (auto& line : triggerDelay)
        std::fill (line.begin(), line.end(), 0.0f);
    auditionDelay.reset();
    pulseTonePhase = 0.0;
    numTriggerSamples = 0;
    displayTriggerDB = -100.0f;
    displayOffsetDB = 0.0f;
    oversampler.reset();
    scOversampler.reset();
    autoThreshold.reset();
    midiTrigger.reset();

    for (auto& ch : lookaheadBuffer)
        std::fill (ch.begin(), ch.end(), 0.0f);
    lookaheadWritePos = 0;
    dryDelay.reset();

    for (auto* sv : smoothers())
        sv->setCurrentAndTargetValue (sv->getTargetValue());

    meterData.reset();

    // A reset starts a new stream: any pending latency change applies now.
    // Cleared buffers are valid history for a stream that starts from silence.
    hasProcessed = false;
    if (latencyChangePending())
        applyLatencyChange();
    samplesSinceFactorSwitch = std::numeric_limits<int>::max() / 2;
    transition = Transition::idle;
    transitionGain = 1.0f;
    transitionHold = 0;
}

int GateEngine::computeTargetLookahead (const GateParameters& params) const
{
    // With a fixed maximum the audio is always delayed by that maximum
    const float fixed = ParamIDs::getMaxLookaheadMs (params.lookaheadMax);
    return juce::jlimit (0, (int) std::ceil (Constants::kMaxLookaheadMs * 0.001 * currentSampleRate),
                         msToSamples (fixed >= 0.0f ? fixed : params.lookaheadMs, currentSampleRate));
}

bool GateEngine::latencyChangePending() const
{
    return targetFactorIndex != oversampler.getFactorIndex() || targetLookaheadSamples != lookaheadSamples;
}

void GateEngine::applyLatencyChange()
{
    if (targetFactorIndex != oversampler.getFactorIndex())
    {
        // Every factor is pre-built, so this is allocation-free. The new
        // filters start from silence; the gate keeps its state.
        oversampler.setFactor (targetFactorIndex);
        scOversampler.setFactor (targetFactorIndex);
        processingRate = oversampler.getUpsampledRate();
        for (auto& detector : detectors)
            detector.changeSampleRate (processingRate);
        for (auto& core : cores)
            core.changeSampleRate (processingRate);
        sidechainEQ.prepare (processingRate);
        for (auto& line : triggerDelay)
            std::fill (line.begin(), line.end(), 0.0f);
        for (auto& ch : lookaheadBuffer)
            std::fill (ch.begin(), ch.end(), 0.0f);
        lookaheadWritePos = 0;
        applyCoreParameters();
        samplesSinceFactorSwitch = 0;
    }

    // The lookahead line and the oversampling filters only hold valid history
    // for as long as the current factor has run (the line is cleared on a
    // factor switch). Stay silent until the new path has produced a full
    // latency of real output, then fade in.
    lookaheadSamples = targetLookaheadSamples;
    transitionHold = juce::jmax (0, lookaheadSamples + oversampler.getLatencySamples() - samplesSinceFactorSwitch);
}

void GateEngine::applyTransitionGain (juce::AudioBuffer<float>& buffer)
{
    if (transition == Transition::idle)
        return;

    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    for (int i = 0; i < n; ++i)
    {
        switch (transition)
        {
            case Transition::fadingOut:
                transitionGain = juce::jmax (0.0f, transitionGain - transitionStep);
                break;
            case Transition::holding:
                transitionGain = 0.0f;
                if (--transitionHold <= 0)
                    transition = Transition::fadingIn;
                break;
            case Transition::fadingIn:
                transitionGain = juce::jmin (1.0f, transitionGain + transitionStep);
                if (transitionGain >= 1.0f)
                    transition = Transition::idle;
                break;
            case Transition::idle:
                break;
        }

        const float g = transitionGain * transitionGain * (3.0f - 2.0f * transitionGain);   // smoothstep
        for (int ch = 0; ch < numCh; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

void GateEngine::applyCoreParameters()
{
    for (auto& detector : detectors)
        detector.setStyle (cachedParams.gate.style);
    for (auto& core : cores)
        core.set (cachedParams.gate);
    for (int i = 0; i < SidechainEQ::kNumBands; ++i)
        sidechainEQ.setBand (i, cachedParams.scBands[(size_t) i]);
}

void GateEngine::updateParameters (const GateParameters& params)
{
    if (params.autoThresh && ! cachedParams.autoThresh)
        autoThreshold.reset();
    cachedParams = params;

    applyCoreParameters();

    // Lookahead and oversampling change the latency and the wet path. Before
    // audio runs they apply at once; during playback they are faded.
    targetFactorIndex = juce::jlimit (0, Oversampler::kMaxFactorIndex, params.oversample);
    targetLookaheadSamples = computeTargetLookahead (params);
    if (! hasProcessed)
    {
        if (latencyChangePending())
            applyLatencyChange();
        samplesSinceFactorSwitch = std::numeric_limits<int>::max() / 2;
        transition = Transition::idle;
        transitionGain = 1.0f;
    }
    else if (latencyChangePending())
    {
        if (transition != Transition::fadingOut)
            transition = Transition::fadingOut;   // continues from the current gain
    }
    else if (transition == Transition::fadingOut)
    {
        transition = Transition::fadingIn;        // change was undone before it applied
    }

    hostSyncPulse.setDivision (params.syncDiv);
    hostSyncPulse.setShape (params.syncShape);
    hostSyncPulse.setSpeed (params.syncSpeed);
    hostSyncPulse.setLength (params.syncLength);

    // Smoothed gain targets
    float l, r;
    const float inG = MathUtils::dbToGain (params.inputGain);
    panGains (params.inputPan, l, r);
    inGainL.setTargetValue (inG * l);
    inGainR.setTargetValue (inG * r);

    const float outG = MathUtils::dbToGain (params.outputGain);
    panGains (params.outputPan, l, r);
    outGainL.setTargetValue (outG * l);
    outGainR.setTargetValue (outG * r);

    wetGainSm.setTargetValue (MathUtils::dbToGain (params.wetGain));
    mixSm.setTargetValue (juce::jlimit (0.0f, 1.0f, params.mix / 100.0f));

    panGains (params.wetPan, l, r);     // mid and side, or left and right
    wetPanA.setTargetValue (l);
    wetPanB.setTargetValue (r);
    dryGainSm.setTargetValue (params.dryGain <= Constants::kMinDryGain ? 0.0f : MathUtils::dbToGain (params.dryGain));
    scLevelSm.setTargetValue (MathUtils::dbToGain (params.scLevel));
}

// Fills triggerGain: the sidechain level, and with auto threshold the gain that
// brings the trigger to a fixed level (the same as moving the threshold).
void GateEngine::prepareTriggerGains (const juce::AudioBuffer<float>& trigger, int numSamples, bool isPulse)
{
    const bool follow = cachedParams.autoThresh && ! isPulse;
    const int numCh = juce::jmin (2, trigger.getNumChannels());
    for (int i = 0; i < numSamples; ++i)
    {
        float g = scLevelSm.getNextValue();
        if (follow)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                peak = std::max (peak, std::abs (sanitize (trigger.getSample (ch, i))));
            g *= autoThreshold.processSample (peak);
        }
        triggerGain[(size_t) i] = g;
    }
    displayOffsetDB.store (-MathUtils::gainToDb (triggerGain[(size_t) numSamples - 1]), std::memory_order_relaxed);
}

// A pulse is a level, not a sound: listening to it plays a tone that follows it.
void GateEngine::renderAuditionedPulse (float* output, int numSamples)
{
    const double step = 440.0 / currentSampleRate;
    for (int i = 0; i < numSamples; ++i)
    {
        output[i] = 0.25f * triggerBuffer[(size_t) i] * (float) std::sin (juce::MathConstants<double>::twoPi * pulseTonePhase);
        pulseTonePhase += step;
        pulseTonePhase -= std::floor (pulseTonePhase);
    }
}

void GateEngine::process (juce::AudioBuffer<float>& buffer,
                                 const juce::AudioBuffer<float>* sidechainBuffer,
                                 const juce::MidiBuffer& midiMessages,
                                 juce::AudioPlayHead* playHead)
{
    const int total = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), preparedChannels);
    if (total <= 0 || numCh <= 0)
        return;

    // Process in views of at most the prepared size (views over existing
    // memory do not allocate). A pending lookahead/oversampling change also
    // splits the block at the sample where the fade-out reaches silence.
    int start = 0;
    while (start < total)
    {
        if (transition == Transition::fadingOut && transitionGain <= 0.0f)
        {
            applyLatencyChange();
            transition = Transition::holding;
            if (transitionHold <= 0)
                transition = Transition::fadingIn;
        }

        int len = juce::jmin (currentBlockSize, total - start);
        if (transition == Transition::fadingOut)
            len = juce::jmin (len, juce::jmax (1, (int) std::ceil (transitionGain / transitionStep)));

        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), numCh, start, len);

        if (sidechainBuffer != nullptr && sidechainBuffer->getNumChannels() > 0
            && sidechainBuffer->getNumSamples() >= start + len)
        {
            juce::AudioBuffer<float> scView (const_cast<float* const*> (sidechainBuffer->getArrayOfReadPointers()),
                                             juce::jmin (2, sidechainBuffer->getNumChannels()), start, len);
            processChunk (view, &scView, midiMessages, start, playHead);
        }
        else
        {
            processChunk (view, nullptr, midiMessages, start, playHead);
        }
        start += len;
    }

    // Switch as soon as silence is reached so the new latency is reported
    // with this block.
    if (transition == Transition::fadingOut && transitionGain <= 0.0f)
    {
        applyLatencyChange();
        transition = transitionHold > 0 ? Transition::holding : Transition::fadingIn;
    }
}

void GateEngine::processChunk (juce::AudioBuffer<float>& buffer,
                                      const juce::AudioBuffer<float>* sidechainBuffer,
                                      const juce::MidiBuffer& midiMessages,
                                      int midiOffset,
                                      juce::AudioPlayHead* playHead)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    // Generate MIDI trigger / host sync envelopes (host rate)
    const bool useMIDITrigger = cachedParams.midiTrigger;
    const bool useHostSync = cachedParams.hostSync && ! useMIDITrigger;

    if (useMIDITrigger)
        midiTrigger.processBlock (midiMessages, triggerBuffer.data(), numSamples, midiOffset);
    else if (useHostSync)
        hostSyncPulse.processBlock (playHead, triggerBuffer.data(), numSamples, midiOffset,
                                    cachedParams.gate.style == GateStyle::Ducking ? 0.0f : 1.0f);

    // Input gain + pan (smoothed)
    {
        float* L = buffer.getWritePointer (0);
        float* R = numChannels >= 2 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < numSamples; ++i)
        {
            const float gl = inGainL.getNextValue();
            const float gr = inGainR.getNextValue();
            if (R != nullptr)
            {
                L[i] *= gl;
                R[i] *= gr;
            }
            else
            {
                L[i] *= juce::jmax (gl, gr);   // pan is meaningless in mono
            }
        }
    }

    meterData.pushInputLevel (buffer);

    // Dry copy, delayed by the full plugin latency so mix/delta line up
    const int latency = getLatencySamples();
    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);
    juce::AudioBuffer<float> dry (dryBuffer.getArrayOfWritePointers(), numChannels, numSamples);
    dryDelay.process (dry, latency);

    using Params = GateParameters;
    const bool stereo = numChannels >= 2;
    const int mode = stereo ? cachedParams.stereoMode : (int) Params::leftRight;
    const bool needMS = mode != Params::leftRight;

    const bool useExternalSC = cachedParams.scExternal && sidechainBuffer != nullptr
                               && sidechainBuffer->getNumChannels() > 0;
    const bool usePulse = useMIDITrigger || useHostSync;
    prepareTriggerGains (useExternalSC ? *sidechainBuffer : buffer, numSamples, usePulse);

    // ---- Oversampled section ----
    juce::dsp::AudioBlock<float> hostBlock (buffer);
    auto osBlock = oversampler.upsample (hostBlock);
    const int factor = oversampler.getFactor();
    // factor is a power of two: shift/mask instead of a per-sample integer division
    const int factorShift = oversampler.getFactorIndex();
    const int factorMask = factor - 1;
    const int osSamples = (int) osBlock.getNumSamples();

    juce::dsp::AudioBlock<float> scOsBlock;
    if (useExternalSC)
    {
        juce::dsp::AudioBlock<float> scHost (const_cast<float* const*> (sidechainBuffer->getArrayOfReadPointers()),
                                             (size_t) juce::jmin (2, sidechainBuffer->getNumChannels()),
                                             (size_t) numSamples);
        scOsBlock = scOversampler.upsample (scHost);
    }

    float* osL = osBlock.getChannelPointer (0);
    float* osR = numChannels >= 2 ? osBlock.getChannelPointer (1) : nullptr;
    const float* scInL = useExternalSC ? scOsBlock.getChannelPointer (0) : osL;
    const float* scInR = useExternalSC ? (scOsBlock.getNumChannels() >= 2 ? scOsBlock.getChannelPointer (1) : scInL)
                                       : (osR != nullptr ? osR : osL);

    // Meters show the deepest gain change of the block, not just its last sample
    const bool upward = cachedParams.gate.style == GateStyle::Upward;
    float blockGainL = 0.0f, blockGainR = 0.0f;
    float triggerPeak = 0.0f;

    // Both channels follow the louder one as far as they are linked
    const float link = juce::jlimit (0.0f, 1.0f, cachedParams.stereoLink / 100.0f);
    const bool oneGate = ! stereo || (link >= 1.0f && (mode == Params::leftRight || mode == Params::midSide));

    const int laSamples = lookaheadSamples * factor;
    const int maxLA = (int) lookaheadBuffer[0].size();
    const int usedLookahead = juce::jmin (lookaheadSamples, msToSamples (cachedParams.lookaheadMs, currentSampleRate));
    const int scDelay = (lookaheadSamples - usedLookahead) * factor;
    const int maxScDelay = (int) triggerDelay[0].size();

    for (int i = 0; i < osSamples; ++i)
    {
        const int hi = i >> factorShift;
        const bool hostSample = (i & factorMask) == 0;

        // Trigger: level, EQ (left/right), then mid/side
        float scL, scR;
        if (usePulse)
        {
            scL = scR = triggerBuffer[(size_t) hi] * triggerGain[(size_t) hi];
        }
        else
        {
            scL = sanitize (scInL[i]) * triggerGain[(size_t) hi];
            if (stereo)
            {
                scR = sanitize (scInR[i]) * triggerGain[(size_t) hi];
                sidechainEQ.processStereo (scL, scR);
            }
            else
            {
                scL = scR = sidechainEQ.processMono (scL);
            }
        }

        if (hostSample)
        {
            scEQBuffer.setSample (0, hi, scL);
            if (stereo)
                scEQBuffer.setSample (1, hi, scR);
        }
        if (needMS && ! usePulse)
        {
            const float mid = 0.5f * (scL + scR);
            scR = 0.5f * (scL - scR);
            scL = mid;
        }

        // Always written, so that a later change of the delay reads valid history
        {
            triggerDelay[0][(size_t) triggerDelayPos] = scL;
            triggerDelay[1][(size_t) triggerDelayPos] = scR;
            if (scDelay > 0)
            {
                int readPos = triggerDelayPos - scDelay;
                if (readPos < 0)
                    readPos += maxScDelay;
                scL = triggerDelay[0][(size_t) readPos];
                scR = triggerDelay[1][(size_t) readPos];
            }
            if (++triggerDelayPos >= maxScDelay)
                triggerDelayPos = 0;
        }

        // Audio through the lookahead line. It is written even at zero
        // lookahead so that a later change reads valid history.
        float audioL = osL[i], audioR = stereo ? osR[i] : 0.0f;
        if (needMS)
        {
            const float mid = 0.5f * (audioL + audioR);
            audioR = 0.5f * (audioL - audioR);
            audioL = mid;
        }
        {
            int readPos = lookaheadWritePos - laSamples;
            if (readPos < 0)
                readPos += maxLA;
            lookaheadBuffer[0][(size_t) lookaheadWritePos] = audioL;
            audioL = lookaheadBuffer[0][(size_t) readPos];
            if (stereo)
            {
                lookaheadBuffer[1][(size_t) lookaheadWritePos] = audioR;
                audioR = lookaheadBuffer[1][(size_t) readPos];
            }
            if (++lookaheadWritePos >= maxLA)
                lookaheadWritePos = 0;
        }

        // A pulse already is a level
        float levelL = usePulse ? scL : detectors[0].process (scL);
        float levelR = usePulse ? scR : (stereo ? detectors[1].process (scR) : levelL);

        float gainL = 1.0f, gainR = 1.0f, dbL = 0.0f, dbR = 0.0f, heard = 0.0f;
        bool open = false;
        auto run = [&] (size_t index, float level, float& gain, float& dB)
        {
            gain = cores[index].process (MathUtils::gainToDb (level));
            dB = cores[index].getGainDB();
            open = open || cores[index].isActive();
            heard = std::max (heard, level);
        };
        switch (mode)
        {
            case Params::midOnly:      run (0, levelL, gainL, dbL); break;
            case Params::sideOnly:     run (1, levelR, gainR, dbR); break;
            case Params::midGatesSide: run (0, levelL, gainR, dbR); break;
            case Params::sideGatesMid: run (1, levelR, gainL, dbL); break;
            default:
                if (oneGate)
                {
                    run (0, std::max (levelL, levelR), gainL, dbL);
                    gainR = gainL;
                    dbR = dbL;
                }
                else
                {
                    run (0, std::max (levelL, link * levelR), gainL, dbL);
                    run (1, std::max (levelR, link * levelL), gainR, dbR);
                }
                break;
        }
        audioL *= gainL;
        audioR *= gainR;
        triggerPeak = std::max (triggerPeak, heard);

        if (needMS)
        {
            osL[i] = audioL + audioR;
            osR[i] = audioL - audioR;
        }
        else
        {
            osL[i] = audioL;
            if (stereo)
                osR[i] = audioR;
        }

        if (upward)
        {
            blockGainL = std::max (blockGainL, dbL);
            blockGainR = std::max (blockGainR, dbR);
        }
        else
        {
            blockGainL = std::min (blockGainL, dbL);
            blockGainR = std::min (blockGainR, dbR);
        }
        if (hostSample)
        {
            auto& t = trace[(size_t) hi];
            t.trigger = heard;
            t.gain = upward ? std::max (dbL, dbR) : std::min (dbL, dbR);
            t.open = open;
        }
    }
    if (oneGate)
        cores[1] = cores[0];        // ready for when the link is loosened
    displayOpen.store (trace[(size_t) numSamples - 1].open, std::memory_order_relaxed);
    numTriggerSamples = numSamples;
    displayTriggerDB.store (triggerPeak > 1.0e-5f ? MathUtils::gainToDb (triggerPeak) : -100.0f, std::memory_order_relaxed);

    oversampler.downsample (hostBlock);
    // ---- End oversampled section ----

    meterData.pushGainReduction (blockGainL, stereo ? blockGainR : blockGainL);

    // Wet gain, wet pan, dry/wet mix and dry gain, all smoothed. Delta is what the processing removed or added.
    const bool panMS = ! cachedParams.wetPanLR;
    for (int i = 0; i < numSamples; ++i)
    {
        const float wg = wetGainSm.getNextValue();
        const float mx = mixSm.getNextValue();
        const float panA = wetPanA.getNextValue(), panB = wetPanB.getNextValue();
        const float dg = dryGainSm.getNextValue() * (cachedParams.delta ? 0.0f : 1.0f);

        if (numChannels >= 2 && (panA != 1.0f || panB != 1.0f))
        {
            float& l = buffer.getWritePointer (0)[i];
            float& r = buffer.getWritePointer (1)[i];
            if (panMS)
            {
                const float mid = 0.5f * (l + r) * panA, side = 0.5f * (l - r) * panB;
                l = mid + side;
                r = mid - side;
            }
            else
            {
                l *= panA;
                r *= panB;
            }
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* wet = buffer.getWritePointer (ch);
            const float d = dry.getSample (ch, i);
            wet[i] = d + mx * (wet[i] * wg - d) + dg * d;
            if (cachedParams.delta)
                wet[i] = d - wet[i];
        }
    }

    pushHistory (dry, buffer);

    // Listen to the trigger signal, in time with the rest of the mix
    if (cachedParams.scAudition)
    {
        if (usePulse)
        {
            renderAuditionedPulse (scEQBuffer.getWritePointer (0), numSamples);
            if (numChannels >= 2)
                scEQBuffer.copyFrom (1, 0, scEQBuffer, 0, 0, numSamples);
        }
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.copyFrom (ch, 0, scEQBuffer, ch, 0, numSamples);
        auditionDelay.process (buffer, latency);
    }
    else
    {
        // Keeps its history current for when listening starts
        auditionDelay.push (juce::AudioBuffer<float> (scEQBuffer.getArrayOfWritePointers(), numChannels, numSamples));
    }

    // Output gain + pan (smoothed)
    {
        float* L = buffer.getWritePointer (0);
        float* R = numChannels >= 2 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < numSamples; ++i)
        {
            const float gl = outGainL.getNextValue();
            const float gr = outGainR.getNextValue();
            if (R != nullptr)
            {
                L[i] *= gl;
                R[i] *= gr;
            }
            else
            {
                L[i] *= juce::jmax (gl, gr);
            }
        }
    }

    applyTransitionGain (buffer);
    hasProcessed = true;
    if (samplesSinceFactorSwitch < std::numeric_limits<int>::max() / 2)
        samplesSinceFactorSwitch += numSamples;

    meterData.pushOutputLevel (buffer);
}

// Gathers the samples of the block into columns of a few milliseconds.
void GateEngine::pushHistory (const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output)
{
    const int numCh = input.getNumChannels();
    for (int i = 0; i < input.getNumSamples(); ++i)
    {
        const auto& t = trace[(size_t) i];
        if (columnSamples == 0)
            column = { 0.0f, 0.0f, 0.0f, t.gain, false };
        for (int ch = 0; ch < numCh; ++ch)
        {
            column.input = std::max (column.input, std::abs (input.getSample (ch, i)));
            column.output = std::max (column.output, std::abs (output.getSample (ch, i)));
        }
        column.trigger = std::max (column.trigger, t.trigger);
        column.open = column.open || t.open;
        if (std::abs (t.gain) > std::abs (column.gain))
            column.gain = t.gain;

        if (++columnSamples >= columnLength)
        {
            columnSamples = 0;
            for (auto* level : { &column.input, &column.output, &column.trigger })
                *level = *level > 1.0e-5f ? MathUtils::gainToDb (*level) : Constants::kMeterSilenceDB;
            column.trigger += displayOffsetDB.load (std::memory_order_relaxed);     // as it came in
            history.push (column);
        }
    }
}

int GateEngine::getLatencySamples() const
{
    return lookaheadSamples + oversampler.getLatencySamples();
}
