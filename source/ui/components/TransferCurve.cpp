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
#include "TransferCurve.h"
#include "../LookAndFeel/ColourPalette.h"
#include <pfs_core/pfs_core.h>

TransferCurve::TransferCurve()
{
    setComponentID ("display.curve");
}

void TransferCurve::update (const GateSettings& newSettings, float newLevel, float newGain)
{
    if (! (newSettings == settings))
    {
        settings = newSettings;
        curve.clear();
    }
    level = newLevel;
    gain = newGain;
    if (level > kMinDB)
        trail.push_back ({ level, level + gain });
    else if (! trail.empty())
        trail.pop_front();
    while (trail.size() > kTrailLength)
        trail.pop_front();
    repaint();
}

juce::Point<float> TransferCurve::position (float inputDB, float outputDB) const
{
    const auto area = getLocalBounds().toFloat().reduced (1.0f);
    auto share = [] (float dB) { return juce::jlimit (0.0f, 1.0f, (dB - kMinDB) / (kMaxDB - kMinDB)); };
    return { area.getX() + share (inputDB) * area.getWidth(), area.getBottom() - share (outputDB) * area.getHeight() };
}

void TransferCurve::rebuild()
{
    const float closeAt = settings.threshold - StaticCurve::effectiveHysteresis (settings.hysteresis, settings.style);
    auto gainAt = [this] (float input, bool active)
    {
        return StaticCurve::gainDB (input, active, settings.threshold, settings.ratio, settings.knee, settings.range,
                                    settings.hysteresis, settings.style);
    };

    curve.clear();
    openCurve.clear();
    // A rising level follows the solid line, a falling one the dashed line
    // until the gate closes
    curve.startNewSubPath (position (kMinDB, kMinDB + gainAt (kMinDB, false)));
    for (float input = kMinDB; input < settings.threshold; input += 0.25f)
        curve.lineTo (position (input, input + gainAt (input, false)));
    for (float input = settings.threshold; input <= kMaxDB; input += 0.25f)
        curve.lineTo (position (input, input + gainAt (input, true)));

    if (settings.threshold - closeAt > 0.2f)
    {
        juce::Path line;
        line.startNewSubPath (position (closeAt, closeAt + gainAt (closeAt, false)));
        for (float input = closeAt; input <= settings.threshold; input += 0.25f)
            line.lineTo (position (input, input + gainAt (input, true)));
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (openCurve, line, dashes, 2);
    }
}

void TransferCurve::paint (juce::Graphics& g)
{
    if (curve.isEmpty())
        rebuild();

    const auto area = getLocalBounds().toFloat();
    g.setColour (ColourPalette::curveArea());
    g.fillRect (area);

    g.setFont (pfs::Fonts::getBody (9.0f));
    for (float dB = kMinDB + 20.0f; dB < kMaxDB; dB += 20.0f)
    {
        const auto p = position (dB, dB);
        g.setColour (ColourPalette::gridLineStrong());
        g.drawVerticalLine ((int) p.x, area.getY(), area.getBottom());
        g.drawHorizontalLine ((int) p.y, area.getX(), area.getRight());
        g.setColour (ColourPalette::axisText().withAlpha (0.7f));
        g.drawText (juce::String ((int) dB), (int) p.x + 3, getHeight() - 13, 26, 11, juce::Justification::centredLeft);
    }
    g.setColour (ColourPalette::gridLineStrong().brighter (0.25f));
    g.drawLine ({ position (kMinDB, kMinDB), position (kMaxDB, kMaxDB) }, 1.0f);

    g.setColour (ColourPalette::thresholdLine().withAlpha (0.35f));
    g.drawVerticalLine ((int) position (settings.threshold, 0.0f).x, area.getY(), area.getBottom() - 14.0f);   // not through the labels

    g.setColour (ColourPalette::transferCurve().withAlpha (0.6f));
    g.fillPath (openCurve);
    g.setColour (ColourPalette::transferCurve());
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    for (size_t i = 0; i < trail.size(); ++i)
    {
        const float strength = (float) (i + 1) / (float) kTrailLength;
        g.setColour (ColourPalette::operatingPoint().withAlpha (0.25f * strength));
        g.fillEllipse (juce::Rectangle<float> (5.0f * strength, 5.0f * strength).withCentre (position (trail[i].x, trail[i].y)));
    }
    if (level > kMinDB)
    {
        g.setColour (ColourPalette::operatingPoint());
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (position (level, level + gain)));
    }

    g.setColour (ColourPalette::gridLineStrong());
    g.drawRect (area, 1.0f);
}
