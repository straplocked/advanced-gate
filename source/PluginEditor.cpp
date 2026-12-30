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
    : ScaledEditor (p),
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

    content.addAndMakeVisible (headerToolbar);
    content.addAndMakeVisible (gateDisplay);
    content.addChildComponent (compactMeters);
    content.addAndMakeVisible (controlStrip);
    content.addChildComponent (presetBrowser);  // hidden initially
    content.addAndMakeVisible (helpOverlay);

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
    headerToolbar.onViewClicked = [this] (juce::Component& button) { showViewMenu (button); };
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
            setContentSize (getChosenSize().x, getCompactHeight());
        }
        layoutContent();
    };

    setWantsKeyboardFocus (true);
    setResizable (true, true);
    updateSizeLimits();

    fullHeight = saved.y > 0 ? juce::jlimit (kMinHeight, kMaxHeight, saved.y) : Constants::kDefaultEditorHeight;
    setContentSize (saved.x > 0 ? juce::jlimit (kMinWidth, kMaxWidth, saved.x) : Constants::kDefaultEditorWidth, fullHeight);
    compactAttachment.sendInitialUpdate();
    addAllPlugins (p.getTrackLink(), ColourPalette::clashColours(), headerToolbar.getAllButton(), headerToolbar, helpOverlay);
}

AdvancedGateEditor::~AdvancedGateEditor()
{
    processor.editorClosed();
    setLookAndFeel (nullptr);
}

void AdvancedGateEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (ColourPalette::background());
}

int AdvancedGateEditor::getStripHeight() const
{
    const int wanted = controlStrip.getPreferredHeight();
    // The sidechain graph may not push the display out of a small window
    return compact ? wanted : juce::jmin (wanted, juce::jmax (200, content.getHeight() * 11 / 20));
}

int AdvancedGateEditor::getCompactHeight() const
{
    return kHeaderHeight + CompactMeters::kHeight + controlStrip.getPreferredHeight();
}

void AdvancedGateEditor::updateSizeLimits()
{
    if (compact)
        setContentLimits (kMinWidth, getCompactHeight(), kMaxWidth, getCompactHeight());
    else
        setContentLimits (kMinWidth, kMinHeight, kMaxWidth, kMaxHeight);
}

void AdvancedGateEditor::setCompact (bool shouldBeCompact)
{
    if (compact == shouldBeCompact)
        return;
    if (shouldBeCompact)
        fullHeight = getChosenSize().y;
    compact = shouldBeCompact;

    gateDisplay.setVisible (! compact);
    compactMeters.setVisible (compact);
    presetBrowser.setVisible (false);

    updateSizeLimits();
    setContentSize (getChosenSize().x, compact ? getCompactHeight() : fullHeight);
    layoutContent();
}

void AdvancedGateEditor::sizePicked (int width, int height)
{
    if (compact)
        compactAttachment.setValueAsCompleteGesture (0.0f);
    setContentSize (width, height);
}

void AdvancedGateEditor::showViewMenu (juce::Component& button)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addItem ("Mini view", true, compact, [this] { compactAttachment.setValueAsCompleteGesture (compact ? 0.0f : 1.0f); });
    addViewItems (menu, { { "Small", kMinWidth, 540 },
                          { "Medium", Constants::kDefaultEditorWidth, Constants::kDefaultEditorHeight },
                          { "Large", 1400, 900 } });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button).withDeletionCheck (*this));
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

void AdvancedGateEditor::layoutContent()
{
    auto bounds = content.getLocalBounds();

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
    processor.setEditorSize (getChosenSize().x, compact ? fullHeight : getChosenSize().y);

    // Help overlay covers everything
    helpOverlay.setBounds (content.getLocalBounds());
    helpOverlay.toFront (false);
}
