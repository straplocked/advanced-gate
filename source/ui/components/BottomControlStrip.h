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
#include <juce_audio_processors/juce_audio_processors.h>
#include "Knob.h"
#include "SidechainMeterRing.h"
#include "SidechainPanel.h"
#include "../../parameters/ParameterIDs.h"

class AdvancedGateProcessor;

class BottomControlStrip : public juce::Component,
                           private juce::Timer
{
public:
    explicit BottomControlStrip (AdvancedGateProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;

    enum Tab { basic = 0, advanced, sidechain };
    void setActiveTab (int tab);
    int getActiveTab() const { return activeTab; }

    // The sidechain tab has a graph and wants more room
    int getPreferredHeight() const { return activeTab == sidechain ? 330 : 200; }
    std::function<void()> onTabChanged;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    void timerCallback() override;
    void updateStereoKnob();
    void addToggle (juce::Component& parent, juce::TextButton& button, const char* parameterID, const char* helpID,
                    juce::Colour onColour);
    void addCombo (juce::Component& parent, juce::ComboBox& box, const juce::StringArray& items, const char* parameterID,
                   const char* helpID);
    void addLabel (juce::Component& parent, juce::Label& label, const juce::String& text, float size,
                   juce::Justification justification);

    AdvancedGateProcessor& processor;

    juce::TextButton basicTab { "Basic" }, advancedTab { "Advanced" }, sidechainTab { "Sidechain" };
    int activeTab = 0;

    // Fixed parts of the layout; the panels hold the controls of each tab
    juce::Component basicPanel, advancedPanel;
    SidechainPanel sidechainPanel;

    // Basic
    LabelledKnob threshold, ratio, range, attack, hold, release, lookahead, mix, outputGain;
    SidechainMeterRing thresholdRing;
    juce::ComboBox styleSelector;
    juce::Label styleLabel;
    juce::TextButton autoThresholdButton { "Auto Thr" };

    // Advanced
    LabelledKnob knee, hysteresis;
    LabelledKnob wetGain, wetPan, dryGain, stereoLink;
    LabelledKnob inputGain, inputPan, outputPan;
    juce::ComboBox stereoMode, wetPanMode;
    juce::Label stereoModeLabel, wetPanModeLabel;

    // Always visible
    juce::ComboBox oversample, maxLookahead, meterScale;
    juce::Label oversampleLabel, maxLookaheadLabel, meterScaleLabel;

    // Right-click on Auto Thr: keep it when presets change
    struct LockMenu : juce::MouseListener
    {
        explicit LockMenu (BottomControlStrip& s) : owner (s) {}
        void mouseDown (const juce::MouseEvent& e) override;
        BottomControlStrip& owner;
    } lockMenu { *this };
    void updateLockText();

    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<APVTS::ComboBoxAttachment>> comboAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BottomControlStrip)
};
