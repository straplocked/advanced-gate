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

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "parameters/ParameterLayout.h"
#include "parameters/ParameterIDs.h"

AdvancedGateProcessor::AdvancedGateProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                      .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "AdvancedGateState", ParameterLayout::createLayout()),
      presetManager (apvts),
      midiLearnManager (apvts)
{
    trackLink.setChangeHandler ([this] { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); });
    paramAttachment.init (apvts);
    rawBypass = apvts.getRawParameterValue (ParamIDs::kBypass);
    presetManager.applyUserDefault();
    parameterUndo = std::make_unique<ParameterUndo> (*this, undoManager);
    presetManager.setUndoableChangeHandler ([this] (const std::function<void()>& change)
    {
        parameterUndo->performAsOneStep (change);
    });

    pfs::SettingsPublisher::Plugin plugin;
    plugin.controls = { ParamIDs::kThreshold, ParamIDs::kRange, ParamIDs::kRelease, ParamIDs::kStyle, ParamIDs::kAttack,
                        ParamIDs::kHold, ParamIDs::kHysteresis, ParamIDs::kRatio, ParamIDs::kLookahead, ParamIDs::kSCExternal,
                        ParamIDs::kMix, ParamIDs::kOutputGain };
    plugin.shortNames = { "", "", "", "", "", "", "", "", "", "Ext. Key", "", "Output" };
    plugin.units = { " dB", " dB", " ms", "", " ms", " ms", " dB", ":1", " ms", "", " %", " dB" };
    plugin.bypass = ParamIDs::kBypass;
    plugin.hostTrack = &hostTrack;
    plugin.describe = [this] (pfs::link::InstanceState& state)
    {
        state.hasReduction = 1;
        state.reductionDb = gateEngine.getMeterData().getReduction();
    };
    settingsPublisher = std::make_unique<pfs::SettingsPublisher> (trackLink, apvts, undoManager, presetManager, plugin);
}

AdvancedGateProcessor::~AdvancedGateProcessor()
{
    settingsPublisher.reset();
    presetManager.setUndoableChangeHandler (nullptr);
    parameterUndo.reset();
}

const juce::String AdvancedGateProcessor::getName() const
{
    return JucePlugin_Name;
}

void AdvancedGateProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChannels = juce::jlimit (1, 2, getMainBusNumOutputChannels());

    gateEngine.updateParameters (paramAttachment.getCurrentParameters());
    gateEngine.prepare (sampleRate, samplesPerBlock, numChannels);
    trackLink.prepare (sampleRate);

    hostBypass.prepare (sampleRate, samplesPerBlock, numChannels, gateEngine.getMaxLatencySamples());

    // Report latency before the first block so the host can compensate.
    setLatencySamples (gateEngine.getLatencySamples());

    fftProcessorTrigger.prepare (sampleRate, samplesPerBlock);
}

void AdvancedGateProcessor::releaseResources()
{
    gateEngine.reset();
    fftProcessorTrigger.reset();
}

bool AdvancedGateProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto mainOutput = layouts.getMainOutputChannelSet();
    auto mainInput = layouts.getMainInputChannelSet();

    if (mainOutput != juce::AudioChannelSet::mono()
        && mainOutput != juce::AudioChannelSet::stereo())
        return false;

    if (mainOutput != mainInput)
        return false;

    // Sidechain can be disabled or stereo
    if (layouts.inputBuses.size() > 1)
    {
        auto sc = layouts.getChannelSet (true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono()
            && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void AdvancedGateProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midiMessages)
{
    process (buffer, midiMessages, false);
}

void AdvancedGateProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                                          juce::MidiBuffer& midiMessages)
{
    process (buffer, midiMessages, true);
}

void AdvancedGateProcessor::process (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midiMessages, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    pfs::removeInvalidSamples (buffer);

    auto mainBuffer = getBusBuffer (buffer, true, 0);
    hostBypass.process (mainBuffer, getLatencySamples(), bypassed || rawBypass->load() >= 0.5f,
                        [&] (juce::AudioBuffer<float>&) { render (buffer, midiMessages); });

    // After the bypass: other tracks see what actually leaves this one
    trackLink.pushOutput (mainBuffer);
}

void AdvancedGateProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // Read parameters
    auto params = paramAttachment.getCurrentParameters();
    gateEngine.updateParameters (params);

    // Only the main bus is processed. When the host enables the sidechain bus,
    // `buffer` also carries its channels (main inputs first, then sidechain), and
    // the engine is prepared for the main channel count only.
    auto mainBuffer = getBusBuffer (buffer, true, 0);

    // Get sidechain buffer if available (a view into `buffer`, no copy)
    const juce::AudioBuffer<float>* sidechainBuffer = nullptr;
    juce::AudioBuffer<float> scBuf;
    if (params.scExternal && getBusCount (true) > 1)
    {
        auto* scBus = getBus (true, 1);
        if (scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
        {
            scBuf = getBusBuffer (buffer, true, 1);
            sidechainBuffer = &scBuf;
        }
    }

    // Process MIDI learn CC mappings
    midiLearnManager.processMidi (midiMessages);

    gateEngine.process (mainBuffer, sidechainBuffer, midiMessages, getPlayHead());

    // The spectrum behind the sidechain EQ, only while someone can see it
    if (isEditorOpen())
        fftProcessorTrigger.pushSamples (gateEngine.getTriggerSignal(), gateEngine.getNumTriggerSamples());

    // Report latency
    setLatencySamples (gateEngine.getLatencySamples());
}

juce::AudioProcessorEditor* AdvancedGateProcessor::createEditor()
{
    return new AdvancedGateEditor (*this);
}

void AdvancedGateProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    midiLearnManager.saveToState (state);
    presetManager.writeSelection (state);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    state.setProperty ("editorHeight", editorHeight.load(), nullptr);
    state.setProperty ("lockAutoThreshold", presetManager.isAutoThresholdLocked(), nullptr);

    // The inactive A/B slot (and the active one, if stored) travel with the
    // session, so A/B comparisons survive save/reload.
    if (auto old = state.getChildWithName (kABTreeType); old.isValid())
        state.removeChild (old, nullptr);
    {
        const juce::ScopedLock sl (abLock);
        if (stateA.isValid() || stateB.isValid())
        {
            juce::ValueTree ab (kABTreeType);
            ab.setProperty ("current", currentIsA ? "A" : "B", nullptr);
            for (auto [name, tree] : { std::pair<const char*, const juce::ValueTree*> { "A", &stateA }, { "B", &stateB } })
            {
                if (! tree->isValid())
                    continue;
                juce::ValueTree slot (name);
                auto copy = tree->createCopy();
                if (auto nested = copy.getChildWithName (kABTreeType); nested.isValid())
                    copy.removeChild (nested, nullptr);
                slot.addChild (copy, -1, nullptr);
                ab.addChild (slot, -1, nullptr);
            }
            state.addChild (ab, -1, nullptr);
        }
    }
    state.appendChild (trackLink.toValueTree(), nullptr);

    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AdvancedGateProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr)
        return;

    if (xml->hasTagName (apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        editorWidth = state.getProperty ("editorWidth", 0);
        editorHeight = state.getProperty ("editorHeight", 0);
        presetManager.setAutoThresholdLocked (state.getProperty ("lockAutoThreshold", false));
        midiLearnManager.loadFromState (state);

        // Name and priority on the track link
        auto linkTree = state.getChildWithName (pfs::TrackLink::stateType);
        trackLink.fromValueTree (linkTree);
        if (linkTree.isValid())
            state.removeChild (linkTree, nullptr);


        {
            const juce::ScopedLock sl (abLock);
            stateA = {};
            stateB = {};
            currentIsA = true;
            if (auto ab = state.getChildWithName (kABTreeType); ab.isValid())
            {
                if (auto a = ab.getChildWithName ("A"); a.isValid() && a.getNumChildren() > 0)
                    stateA = a.getChild (0).createCopy();
                if (auto b = ab.getChildWithName ("B"); b.isValid() && b.getNumChildren() > 0)
                    stateB = b.getChild (0).createCopy();
                currentIsA = ab.getProperty ("current", "A").toString() != "B";
                state.removeChild (ab, nullptr);
            }
        }

        apvts.replaceState (state);
        presetManager.readSelection (state);
    }
}

void AdvancedGateProcessor::toggleAB()
{
    const juce::ScopedLock sl (abLock);
    if (currentIsA)
    {
        stateA = apvts.copyState();
        if (stateB.isValid())
            apvts.replaceState (stateB);
    }
    else
    {
        stateB = apvts.copyState();
        if (stateA.isValid())
            apvts.replaceState (stateA);
    }
    currentIsA = !currentIsA;
}

void AdvancedGateProcessor::copyToOtherSlot()
{
    const juce::ScopedLock sl (abLock);
    (currentIsA ? stateB : stateA) = apvts.copyState();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AdvancedGateProcessor();
}
