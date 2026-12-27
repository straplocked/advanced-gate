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

#include "BottomControlStrip.h"
#include "../../PluginProcessor.h"
#include "../LookAndFeel/ColourPalette.h"
#include <pfs_core/pfs_core.h>

namespace
{
    juce::String dB (double v)      { return pfs::ValueText::fixed (v, 1) + " dB"; }
    juce::String percent (double v) { return juce::String (juce::roundToInt (v)) + "%"; }
    juce::String oneDecimalMs (double v) { return pfs::ValueText::fixed (v, 1) + " ms"; }

    // Attack goes down to 10 microseconds, which one decimal shows as 0
    juce::String attackText (double v) { return pfs::ValueText::fixed (v, v < 0.1 ? 3 : (v < 1.0 ? 2 : 1)) + " ms"; }
    juce::String ratioText (double v)  { return v >= 100.0 ? juce::String ("Inf:1") : pfs::ValueText::fixed (v, 1) + ":1"; }
    juce::String rangeText (double v)  { return v >= Constants::kMaxRange ? juce::String ("Mute") : dB (v); }
    juce::String dryText (double v)    { return v <= Constants::kMinDryGain ? juce::String ("Off") : dB (v); }

    juce::String panText (double v, const char* low, const char* high)
    {
        const int amount = juce::roundToInt (std::abs (v) * 100.0);
        return amount == 0 ? juce::String ("C") : (v < 0.0 ? low : high) + juce::String (amount);
    }
    juce::String panLR (double v) { return panText (v, "L", "R"); }
}

BottomControlStrip::BottomControlStrip (AdvancedGateProcessor& p)
    : processor (p),
      sidechainPanel (p),
      threshold ("Threshold", dB), ratio ("Ratio", ratioText), range ("Range", rangeText), attack ("Attack", attackText),
      hold ("Hold", oneDecimalMs), release ("Release", [] (double v) { return juce::String (v, 0) + " ms"; }),
      lookahead ("Lookahead", oneDecimalMs), mix ("Mix", percent), outputGain ("Output", dB),
      knee ("Knee", dB), hysteresis ("Hysteresis", dB),
      wetGain ("Wet", dB),
      wetPan ("Wet Pan", [this] (double v) { return wetPanMode.getSelectedId() == 2 ? panLR (v) : panText (v, "M", "S"); }),
      dryGain ("Dry", dryText), stereoLink ("Link", percent),
      inputGain ("Input", dB), inputPan ("In Pan", panLR), outputPan ("Out Pan", panLR)
{
    auto& apvts = processor.getAPVTS();
    auto& midi = processor.getMIDILearnManager();

    int index = 0;
    for (auto* tab : { &basicTab, &advancedTab, &sidechainTab })
    {
        tab->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        tab->setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        tab->setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
        tab->setColour (juce::TextButton::textColourOnId, ColourPalette::textBright());
        tab->onClick = [this, index] { setActiveTab (index); };
        addAndMakeVisible (*tab);
        ++index;
    }
    basicTab.setComponentID ("tab.basic");
    advancedTab.setComponentID ("tab.advanced");
    sidechainTab.setComponentID ("tab.sidechain");
    addAndMakeVisible (basicPanel);
    addAndMakeVisible (advancedPanel);
    addAndMakeVisible (sidechainPanel);

    auto addKnob = [&] (juce::Component& parent, LabelledKnob& knob, const char* parameterID, const char* helpID)
    {
        knob.attach (apvts, parameterID, midi, helpID);
        parent.addAndMakeVisible (knob);
    };
    const auto accent = ColourPalette::thresholdAccent();

    // ---- Basic ----
    addKnob (basicPanel, threshold, ParamIDs::kThreshold, "bottom.threshold");
    addKnob (basicPanel, ratio, ParamIDs::kRatio, "bottom.ratio");
    addKnob (basicPanel, range, ParamIDs::kRange, "bottom.range");
    addKnob (basicPanel, attack, ParamIDs::kAttack, "bottom.attack");
    addKnob (basicPanel, hold, ParamIDs::kHold, "bottom.hold");
    addKnob (basicPanel, release, ParamIDs::kRelease, "bottom.release");
    addKnob (basicPanel, lookahead, ParamIDs::kLookahead, "bottom.lookahead");
    addKnob (basicPanel, mix, ParamIDs::kMix, "bottom.mix");
    addKnob (basicPanel, outputGain, ParamIDs::kOutputGain, "bottom.outputGain");
    basicPanel.addAndMakeVisible (thresholdRing);

    addCombo (basicPanel, styleSelector, ParamIDs::getStyleNames(), ParamIDs::kStyle, "bottom.style");
    addLabel (basicPanel, styleLabel, "Style", 10.0f, juce::Justification::centred);
    addToggle (basicPanel, autoThresholdButton, ParamIDs::kAutoThresh, "bottom.autoThresh", accent);
    autoThresholdButton.addMouseListener (&lockMenu, false);

    // ---- Advanced ----
    addKnob (advancedPanel, knee, ParamIDs::kKnee, "bottom.knee");
    addKnob (advancedPanel, hysteresis, ParamIDs::kHysteresis, "bottom.hysteresis");
    addKnob (advancedPanel, wetGain, ParamIDs::kWetGain, "bottom.wetGain");
    addKnob (advancedPanel, wetPan, ParamIDs::kWetPan, "bottom.wetPan");
    addKnob (advancedPanel, dryGain, ParamIDs::kDryGain, "bottom.dryGain");
    addKnob (advancedPanel, stereoLink, ParamIDs::kStereoLink, "bottom.stereoLink");
    addKnob (advancedPanel, inputGain, ParamIDs::kInputGain, "bottom.inputGain");
    addKnob (advancedPanel, inputPan, ParamIDs::kInputPan, "bottom.inputPan");
    addKnob (advancedPanel, outputPan, ParamIDs::kOutputPan, "bottom.outputPan");
    Knob::linkInReverse (wetGain.knob, dryGain.knob);

    stereoMode.onChange = [this] { updateStereoKnob(); };
    wetPanMode.onChange = [this] { wetPan.updateText(); };
    addCombo (advancedPanel, stereoMode, ParamIDs::getStereoModeNames(), ParamIDs::kStereoMode, "bottom.stereoMode");
    addCombo (advancedPanel, wetPanMode, ParamIDs::getWetPanModeNames(), ParamIDs::kWetPanMode, "bottom.wetPanMode");
    addLabel (advancedPanel, stereoModeLabel, "Stereo", 10.0f, juce::Justification::centred);
    addLabel (advancedPanel, wetPanModeLabel, "Wet pan", 10.0f, juce::Justification::centred);

    // ---- Always visible ----
    addCombo (*this, oversample, ParamIDs::getOversamplingNames(), ParamIDs::kOversample, "bottom.oversample");
    addCombo (*this, maxLookahead, ParamIDs::getMaxLookaheadNames(), ParamIDs::kLookaheadMax, "bottom.maxLookahead");
    addCombo (*this, meterScale, ParamIDs::getMeterScaleNames(), ParamIDs::kMeterScale, "bottom.meterScale");
    addLabel (*this, oversampleLabel, "OS", 11.0f, juce::Justification::centredRight);
    addLabel (*this, maxLookaheadLabel, "Max LA", 11.0f, juce::Justification::centredRight);
    addLabel (*this, meterScaleLabel, "Meter", 11.0f, juce::Justification::centredRight);

    updateStereoKnob();
    updateLockText();
    setActiveTab (basic);
    startTimerHz (Constants::kUITimerHz);
}

void BottomControlStrip::addToggle (juce::Component& parent, juce::TextButton& button, const char* parameterID,
                                    const char* helpID, juce::Colour onColour)
{
    button.setClickingTogglesState (true);
    button.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    button.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
    button.setColour (juce::TextButton::buttonOnColourId, onColour.withAlpha (0.25f));
    button.setColour (juce::TextButton::textColourOnId, ColourPalette::textBright());
    button.setComponentID (helpID);
    parent.addAndMakeVisible (button);
    buttonAttachments.push_back (std::make_unique<APVTS::ButtonAttachment> (processor.getAPVTS(), parameterID, button));
}

void BottomControlStrip::addCombo (juce::Component& parent, juce::ComboBox& box, const juce::StringArray& items,
                                   const char* parameterID, const char* helpID)
{
    box.addItemList (items, 1);
    box.setJustificationType (juce::Justification::centred);
    box.setComponentID (helpID);
    parent.addAndMakeVisible (box);
    comboAttachments.push_back (std::make_unique<APVTS::ComboBoxAttachment> (processor.getAPVTS(), parameterID, box));
}

void BottomControlStrip::addLabel (juce::Component& parent, juce::Label& label, const juce::String& text, float size,
                                   juce::Justification justification)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (justification);
    label.setFont (pfs::Fonts::getBody (size));
    label.setColour (juce::Label::textColourId, size > 10.5f ? ColourPalette::axisText() : ColourPalette::textDim());
    parent.addAndMakeVisible (label);
}

void BottomControlStrip::LockMenu::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    auto& presets = owner.processor.getPresetManager();
    const bool locked = presets.isAutoThresholdLocked();
    juce::PopupMenu menu;
    menu.addItem (1, "Keep this setting when loading presets", true, locked);
    juce::Component::SafePointer<BottomControlStrip> safe (&owner);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner.autoThresholdButton), [safe, locked] (int result)
    {
        if (safe != nullptr && result == 1)
        {
            safe->processor.getPresetManager().setAutoThresholdLocked (! locked);
            safe->updateLockText();
        }
    });
}

void BottomControlStrip::updateLockText()
{
    autoThresholdButton.setButtonText (processor.getPresetManager().isAutoThresholdLocked() ? "Auto Thr *" : "Auto Thr");
}

void BottomControlStrip::updateStereoKnob()
{
    // With a single trigger there is nothing to link
    const int mode = stereoMode.getSelectedId() - 1;
    stereoLink.setEnabled (mode <= GateParameters::midSide);
    stereoLink.setAlpha (stereoLink.isEnabled() ? 1.0f : 0.35f);
}

void BottomControlStrip::timerCallback()
{
    if (basicPanel.isShowing())
        thresholdRing.setLevel (processor.getGateEngine().getTriggerLevelDB());
}

void BottomControlStrip::setActiveTab (int tab)
{
    activeTab = tab;
    basicPanel.setVisible (tab == basic);
    advancedPanel.setVisible (tab == advanced);
    sidechainPanel.setVisible (tab == sidechain);
    basicTab.setToggleState (tab == basic, juce::dontSendNotification);
    advancedTab.setToggleState (tab == advanced, juce::dontSendNotification);
    sidechainTab.setToggleState (tab == sidechain, juce::dontSendNotification);
    if (onTabChanged)
        onTabChanged();
    repaint();
}

void BottomControlStrip::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient grad (ColourPalette::panelTop(), 0, bounds.getY(),
                               ColourPalette::panelBottom(), 0, bounds.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (bounds);

    g.setColour (ColourPalette::bevelLight());
    g.drawLine (0.0f, bounds.getY() + 0.5f, bounds.getRight(), bounds.getY() + 0.5f, 1.0f);
    g.setColour (ColourPalette::bevelDark());
    g.drawLine (0.0f, bounds.getY() + 1.5f, bounds.getRight(), bounds.getY() + 1.5f, 1.0f);

    // Accent under the active tab
    const juce::TextButton* tabs[] = { &basicTab, &advancedTab, &sidechainTab };
    const auto tabBounds = tabs[activeTab]->getBounds().toFloat();
    g.setColour (ColourPalette::thresholdAccent());
    g.fillRect (tabBounds.getX(), tabBounds.getBottom() - 2.0f, tabBounds.getWidth(), 2.0f);

    // Separator above the utility strip
    const float sepY = bounds.getBottom() - 30.0f;
    g.setColour (ColourPalette::gridLine().withAlpha (0.5f));
    g.drawLine (8.0f, sepY, bounds.getRight() - 8.0f, sepY, 0.5f);
}

void BottomControlStrip::resized()
{
    auto bounds = getLocalBounds();

    auto tabArea = bounds.removeFromTop (28).withSizeKeepingCentre (240, 28);
    for (auto* tab : { &basicTab, &advancedTab, &sidechainTab })
        tab->setBounds (tabArea.removeFromLeft (80));

    auto utility = bounds.removeFromBottom (30);
    basicPanel.setBounds (bounds);
    advancedPanel.setBounds (bounds);
    sidechainPanel.setBounds (bounds);

    // ---- Basic ----
    {
        const int knobW = 76, styleW = 100, gap = 10;
        auto row = basicPanel.getLocalBounds().withSizeKeepingCentre (knobW * 9 + styleW + gap * 3, bounds.getHeight()).reduced (0, 8);
        auto place = [&] (std::initializer_list<LabelledKnob*> knobs)
        {
            for (auto* knob : knobs)
                knob->setBounds (row.removeFromLeft (knobW));
        };
        auto style = row.removeFromLeft (styleW).withSizeKeepingCentre (styleW, 72);
        styleLabel.setBounds (style.removeFromTop (14));
        styleSelector.setBounds (style.removeFromTop (24).reduced (4, 0));
        style.removeFromTop (10);
        autoThresholdButton.setBounds (style.removeFromTop (22).reduced (12, 0));
        row.removeFromLeft (gap);
        place ({ &threshold, &ratio, &range });
        thresholdRing.setBounds (threshold.getBounds().withTrimmedTop (14).withTrimmedBottom (14));
        row.removeFromLeft (gap);
        place ({ &attack, &hold, &release, &lookahead });
        row.removeFromLeft (gap);
        place ({ &mix, &outputGain });
    }

    // ---- Advanced ----
    {
        const int knobW = 70, comboW = 92, gap = 12;
        auto row = advancedPanel.getLocalBounds().withSizeKeepingCentre (knobW * 9 + comboW + gap * 3, bounds.getHeight()).reduced (0, 8);
        auto place = [&] (std::initializer_list<LabelledKnob*> knobs)
        {
            for (auto* knob : knobs)
                knob->setBounds (row.removeFromLeft (knobW));
        };
        place ({ &knee, &hysteresis });
        row.removeFromLeft (gap);
        place ({ &wetGain, &wetPan, &dryGain });
        row.removeFromLeft (gap);
        auto combos = row.removeFromLeft (comboW).reduced (3, 0).withSizeKeepingCentre (comboW - 6, 80);
        wetPanModeLabel.setBounds (combos.removeFromTop (14));
        wetPanMode.setBounds (combos.removeFromTop (22));
        combos.removeFromTop (8);
        stereoModeLabel.setBounds (combos.removeFromTop (14));
        stereoMode.setBounds (combos.removeFromTop (22));
        place ({ &stereoLink });
        row.removeFromLeft (gap);
        place ({ &inputGain, &inputPan, &outputPan });
    }

    // ---- Utility strip ----
    {
        struct Item { juce::Component* component; int width; int gapAfter; };
        const Item items[] = { { &oversampleLabel, 24, 0 }, { &oversample, 58, 16 },
                               { &maxLookaheadLabel, 48, 0 }, { &maxLookahead, 66, 16 },
                               { &meterScaleLabel, 40, 0 }, { &meterScale, 70, 0 } };
        int total = 0;
        for (const auto& item : items)
            total += item.width + item.gapAfter;
        auto row = utility.withSizeKeepingCentre (total, 22);
        for (const auto& item : items)
        {
            item.component->setBounds (row.removeFromLeft (item.width));
            row.removeFromLeft (item.gapAfter);
        }
    }
}
