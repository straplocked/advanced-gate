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
#include "GateDisplay.h"
#include "../../PluginProcessor.h"
#include "../LookAndFeel/ColourPalette.h"
#include <pfs_core/pfs_core.h>

GateDisplay::GateDisplay (AdvancedGateProcessor& p)
    : processor (p),
      history (p.getAPVTS())
{
    inputMeter.setLabel ("IN");
    outputMeter.setLabel ("OUT");
    for (auto* child : std::initializer_list<juce::Component*> { &curve, &history, &inputMeter, &outputMeter, &gainMeter })
        addAndMakeVisible (child);
    for (auto* peak : { &inputPeakL, &inputPeakR, &outputPeakL, &outputPeakR })
        peak->prepare ((double) Constants::kUITimerHz);

    // What came in while no window was open is old
    processor.getGateEngine().getHistory().readAll ([] (const HistoryColumn&) {});
    startTimerHz (Constants::kUITimerHz);
}

void GateDisplay::paint (juce::Graphics& g)
{
    g.fillAll (ColourPalette::background());

    // Open or closed, at a glance
    const auto box = lamp.toFloat().reduced (2.0f, 3.0f);
    const auto colour = ducking ? ColourPalette::gainReduction() : ColourPalette::thresholdLine();
    g.setColour (open ? colour.withAlpha (0.85f) : ColourPalette::curveArea());
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (ColourPalette::gridLineStrong());
    g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setColour (open ? ColourPalette::background() : ColourPalette::textDim());
    g.setFont (pfs::Fonts::getBold (10.0f));
    g.drawText (ducking ? (open ? "DUCKING" : "IDLE") : (open ? "OPEN" : "CLOSED"), box, juce::Justification::centred, false);
}

void GateDisplay::resized()
{
    auto area = getLocalBounds().reduced (4);

    auto meters = area.removeFromRight (78);
    lamp = meters.removeFromTop (24);
    gainMeter.setBounds (meters.removeFromLeft (28).reduced (2));
    inputMeter.setBounds (meters.removeFromLeft (25).reduced (2));
    outputMeter.setBounds (meters.reduced (2));
    area.removeFromRight (4);

    curve.setBounds (area.removeFromLeft (juce::jmin (area.getHeight(), area.getWidth() * 2 / 5)));
    area.removeFromLeft (4);
    history.setBounds (area);
}

void GateDisplay::timerCallback()
{
    auto& engine = processor.getGateEngine();
    const auto params = processor.getParameterAttachment().getCurrentParameters();
    const float scale = Constants::kMeterScaleRanges[juce::jlimit (0, (int) std::size (Constants::kMeterScaleRanges) - 1, params.meterScale)];

    engine.getHistory().readAll ([this] (const HistoryColumn& column)
    {
        history.push (column);
        currentGain = column.gain;
    });

    auto& frames = engine.getMeterData().getBuffer();
    if (frames.swapRead())
    {
        const auto& frame = *frames.getReadPointer();
        if (onMeterFrame)
            onMeterFrame (frame, scale);
        if (isVisible())
        {
            for (auto* meter : { &inputMeter, &outputMeter })
                meter->setScale (scale);
            inputMeter.setPeakHold (inputPeakL.process (frame.inputL), inputPeakR.process (frame.inputR));
            outputMeter.setPeakHold (outputPeakL.process (frame.outputL), outputPeakR.process (frame.outputR));
            inputMeter.setLevels (frame.inputL, frame.inputR);
            outputMeter.setLevels (frame.outputL, frame.outputR);
            gainMeter.setScale (scale);
            gainMeter.setGainReduction (std::abs (frame.grL) > std::abs (frame.grR) ? frame.grL : frame.grR);
        }
    }
    if (! isVisible())
        return;

    // The lamp stays on for a moment, so that short hits are seen
    openTicks = engine.isOpen() ? 3 : juce::jmax (0, openTicks - 1);
    const bool nowDucking = params.gate.style == GateStyle::Ducking;
    if (open != (openTicks > 0) || ducking != nowDucking)
    {
        open = openTicks > 0;
        ducking = nowDucking;
        repaint (lamp);
    }

    curve.update (params.gate, engine.getTriggerLevelDB(), currentGain);
    const bool ownTrigger = params.scExternal || params.midiTrigger || params.hostSync || params.autoThresh
                            || std::any_of (params.scBands.begin(), params.scBands.end(), [] (const auto& b) { return b.isActive(); });
    history.update (params.gate, engine.getThresholdOffsetDB(), scale, ownTrigger);
}
