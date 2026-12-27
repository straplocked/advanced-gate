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

#include "PluginEditor.h"
#include "utils/Constants.h"
#include "parameters/ParameterIDs.h"
#include "ui/LookAndFeel/ColourPalette.h"

AdvancedGateEditor::AdvancedGateEditor (AdvancedGateProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      headerToolbar (p),
      gateDisplay (p),
      controlStrip (p),
      presetBrowser (p.getPresetManager()),
      compactAttachment (*p.getAPVTS().getParameter (ParamIDs::kCompactMode), [this] (float value) { setCompact (value >= 0.5f); })
{
    // Read first: laying out writes the size back
    const auto saved = p.getEditorSize();

    p.editorOpened();
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (headerToolbar);
    addAndMakeVisible (gateDisplay);
    addChildComponent (compactMeters);
    addAndMakeVisible (controlStrip);
    addChildComponent (presetBrowser);  // hidden initially
    addAndMakeVisible (helpOverlay);

    // Preset name click - toggle browser panel
    headerToolbar.onPresetNameClicked = [this]
    {
        if (compact)
            compactAttachment.setValueAsCompleteGesture (0.0f);     // the browser needs the room
        presetBrowser.setVisible (! presetBrowser.isVisible());
    };
    onPresetFiles = [this] (const juce::StringArray& files)
    {
        if (! presetBrowser.isVisible())
            headerToolbar.onPresetNameClicked();
        presetBrowser.importFiles (files);
    };
    headerToolbar.onCompactChanged = [this] (bool on) { compactAttachment.setValueAsCompleteGesture (on ? 1.0f : 0.0f); };
    gateDisplay.onMeterFrame = [this] (const MeterFrame& frame, float scale)
    {
        if (compact)
            compactMeters.setFrame (frame, scale);
    };
    controlStrip.onTabChanged = [this]
    {
        if (compact)
        {
            updateSizeLimits();
            setSize (getWidth(), getCompactHeight());
        }
        resized();
    };

    setWantsKeyboardFocus (true);
    setResizable (true, true);
    updateSizeLimits();

    fullHeight = saved.y > 0 ? juce::jlimit (kMinHeight, kMaxHeight, saved.y) : Constants::kDefaultEditorHeight;
    setSize (saved.x > 0 ? juce::jlimit (kMinWidth, kMaxWidth, saved.x) : Constants::kDefaultEditorWidth, fullHeight);
    compactAttachment.sendInitialUpdate();
}

AdvancedGateEditor::~AdvancedGateEditor()
{
    processor.editorClosed();
    setLookAndFeel (nullptr);
}

void AdvancedGateEditor::paint (juce::Graphics& g)
{
    g.fillAll (ColourPalette::background());
}

int AdvancedGateEditor::getStripHeight() const
{
    const int wanted = controlStrip.getPreferredHeight();
    // The sidechain graph may not push the display out of a small window
    return compact ? wanted : juce::jmin (wanted, juce::jmax (200, getHeight() * 11 / 20));
}

int AdvancedGateEditor::getCompactHeight() const
{
    return kHeaderHeight + CompactMeters::kHeight + controlStrip.getPreferredHeight();
}

void AdvancedGateEditor::updateSizeLimits()
{
    if (compact)
        setResizeLimits (kMinWidth, getCompactHeight(), kMaxWidth, getCompactHeight());
    else
        setResizeLimits (kMinWidth, kMinHeight, kMaxWidth, kMaxHeight);
}

void AdvancedGateEditor::setCompact (bool shouldBeCompact)
{
    if (compact == shouldBeCompact)
        return;
    if (shouldBeCompact)
        fullHeight = getHeight();
    compact = shouldBeCompact;

    gateDisplay.setVisible (! compact);
    compactMeters.setVisible (compact);
    presetBrowser.setVisible (false);
    headerToolbar.setCompact (compact);

    updateSizeLimits();
    setSize (getWidth(), compact ? getCompactHeight() : fullHeight);
    resized();
}

bool AdvancedGateEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
        return mods.isShiftDown() ? processor.getUndoManager().redo() : processor.getUndoManager().undo();
    if (key.getTextCharacter() == '[')
    {
        processor.getPresetManager().previousPreset();
        return true;
    }
    if (key.getTextCharacter() == ']')
    {
        processor.getPresetManager().nextPreset();
        return true;
    }
    return false;
}

void AdvancedGateEditor::resized()
{
    auto bounds = getLocalBounds();

    headerToolbar.setBounds (bounds.removeFromTop (kHeaderHeight));
    controlStrip.setBounds (bounds.removeFromBottom (getStripHeight()));

    if (compact)
    {
        compactMeters.setBounds (bounds);
    }
    else
    {
        gateDisplay.setBounds (bounds);
        presetBrowser.setBounds (bounds.removeFromRight (350));
    }
    processor.setEditorSize (getWidth(), compact ? fullHeight : getHeight());

    // Help overlay covers everything
    helpOverlay.setBounds (getLocalBounds());
    helpOverlay.toFront (false);
}
