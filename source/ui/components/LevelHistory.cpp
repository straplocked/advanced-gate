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
#include "LevelHistory.h"
#include "../../parameters/ParameterIDs.h"
#include "../LookAndFeel/ColourPalette.h"
#include <pfs_core/pfs_core.h>

LevelHistory::LevelHistory (juce::AudioProcessorValueTreeState& state)
    : apvts (state)
{
    setComponentID ("display.history");
    setWindow (windowSeconds);
}

void LevelHistory::setWindow (double seconds)
{
    windowSeconds = seconds;
    columns.assign ((size_t) juce::roundToInt (seconds / HistoryFifo::kColumnSeconds), {});
    first = 0;
}

void LevelHistory::push (const HistoryColumn& column)
{
    columns[(size_t) first] = column;
    first = (first + 1) % (int) columns.size();
}

void LevelHistory::update (const GateSettings& s, float newOffset, float rangeDB, bool trigger)
{
    settings = s;
    offset = newOffset;
    range = rangeDB;
    showTrigger = trigger;
    repaint();
}

float LevelHistory::dbToY (float dB) const { return (float) getHeight() * juce::jlimit (0.0f, 1.0f, -dB / range); }
float LevelHistory::yToDb (float y) const { return -y / (float) juce::jmax (1, getHeight()) * range; }

float LevelHistory::lineDB (Line line) const
{
    const float open = settings.threshold + offset;
    return line == openLine ? open : open - StaticCurve::effectiveHysteresis (settings.hysteresis, settings.style);
}

LevelHistory::Line LevelHistory::lineAt (float y) const
{
    const float toOpen = std::abs (y - dbToY (lineDB (openLine)));
    const float toClose = std::abs (y - dbToY (lineDB (closeLine)));
    if (std::min (toOpen, toClose) > 6.0f)
        return none;
    // On top of each other: from above it is the threshold
    return toOpen < toClose || (juce::exactlyEqual (toOpen, toClose) && y <= dbToY (lineDB (openLine))) ? openLine : closeLine;
}

juce::RangedAudioParameter& LevelHistory::parameterOf (Line line) const
{
    return *apvts.getParameter (line == openLine ? ParamIDs::kThreshold : ParamIDs::kHysteresis);
}

void LevelHistory::mouseMove (const juce::MouseEvent& e)
{
    hovered = lineAt (e.position.y);
    setMouseCursor (hovered == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::UpDownResizeCursor);
}

void LevelHistory::mouseExit (const juce::MouseEvent&) { hovered = none; }

void LevelHistory::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        for (int seconds : { 2, 5, 10, 20, 30 })
            menu.addItem (seconds, juce::String (seconds) + " seconds", true, juce::roundToInt (windowSeconds) == seconds);
        juce::Component::SafePointer<LevelHistory> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options(), [safe] (int seconds)
        {
            if (safe != nullptr && seconds > 0)
                safe->setWindow (seconds);
        });
        return;
    }
    dragged = lineAt (e.position.y);
    if (dragged != none)
        parameterOf (dragged).beginChangeGesture();
}

void LevelHistory::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == none)
        return;
    const float dB = yToDb (e.position.y) - offset;
    auto& parameter = parameterOf (dragged);
    const auto& values = parameter.getNormalisableRange();
    const float value = dragged == openLine ? dB
                                            : (settings.threshold - dB) / getStyleBehavior (settings.style).hysteresisScale;
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (juce::jlimit (values.start, values.end, value)));
}

void LevelHistory::mouseUp (const juce::MouseEvent&)
{
    if (dragged != none)
        parameterOf (dragged).endChangeGesture();
    dragged = none;
}

void LevelHistory::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const float width = area.getWidth(), height = area.getHeight();
    g.setColour (ColourPalette::curveArea());
    g.fillRect (area);

    const float step = range > 40.0f ? 10.0f : (range > 20.0f ? 6.0f : 3.0f);
    g.setColour (ColourPalette::gridLineStrong());
    for (float dB = -step; dB > -range; dB -= step)
        g.drawHorizontalLine ((int) dbToY (dB), 0.0f, width);

    // One bar per pixel. Rectangles and not a path, because macOS fills them
    // much faster (measured for the limiter's display).
    const int numColumns = (int) columns.size(), pixels = getWidth();
    inputBars.clear();
    outputBars.clear();
    openBars.clear();
    juce::Path gainLine, triggerLine;
    float openSince = -1.0f;
    for (int x = 0; x < pixels; ++x)
    {
        const int from = (int) ((juce::int64) x * numColumns / pixels);
        const int to = juce::jmax (from + 1, (int) ((juce::int64) (x + 1) * numColumns / pixels));
        HistoryColumn c = columnAt (from);
        for (int i = from + 1; i < to; ++i)
        {
            const auto& other = columnAt (i);
            c.input = std::max (c.input, other.input);
            c.output = std::max (c.output, other.output);
            c.trigger = std::max (c.trigger, other.trigger);
            c.open = c.open || other.open;
            if (std::abs (other.gain) > std::abs (c.gain))
                c.gain = other.gain;
        }
        const float left = (float) x;
        const float inputY = dbToY (c.input), outputY = dbToY (c.output);
        if (inputY < height)
            inputBars.addWithoutMerging ({ left, inputY, 1.0f, height - inputY });
        if (outputY < height)
            outputBars.addWithoutMerging ({ left, outputY, 1.0f, height - outputY });

        if (c.open && openSince < 0.0f)
            openSince = left;
        if (openSince >= 0.0f && (! c.open || x == pixels - 1))
        {
            openBars.addWithoutMerging ({ openSince, 0.0f, left - openSince + 1.0f, 3.0f });
            openSince = -1.0f;
        }

        const float gainY = juce::jlimit (1.0f, height - 1.0f, dbToY (-std::abs (c.gain)));
        const float triggerY = dbToY (c.trigger);
        if (x == 0)
        {
            gainLine.startNewSubPath (left, gainY);
            triggerLine.startNewSubPath (left, triggerY);
        }
        else
        {
            gainLine.lineTo (left, gainY);
            triggerLine.lineTo (left, triggerY);
        }
    }
    g.setColour (ColourPalette::historyInput());
    g.fillRectList (inputBars);
    g.setColour (ColourPalette::historyOutput());
    g.fillRectList (outputBars);
    if (showTrigger)
    {
        g.setColour (ColourPalette::meterYellow().withAlpha (0.55f));
        g.strokePath (triggerLine, juce::PathStrokeType (1.0f));
    }
    g.setColour (ColourPalette::gainReduction().withAlpha (0.85f));
    g.strokePath (gainLine, juce::PathStrokeType (1.3f));
    g.setColour (ColourPalette::thresholdLine());
    g.fillRectList (openBars);

    // Opens at the solid line, closes at the dashed one
    const auto active = dragged != none ? dragged : hovered;
    const float openY = juce::jlimit (1.0f, height - 1.0f, dbToY (lineDB (openLine)));
    const float closeY = juce::jlimit (1.0f, height - 1.0f, dbToY (lineDB (closeLine)));
    g.setColour (ColourPalette::thresholdLine().withAlpha (active == openLine ? 1.0f : 0.8f));
    g.fillRect (0.0f, openY - 0.75f, width, active == openLine ? 2.5f : 1.5f);
    const float dashes[] = { 5.0f, 4.0f };
    g.setColour (ColourPalette::thresholdLine().withAlpha (active == closeLine ? 1.0f : 0.5f));
    g.drawDashedLine ({ 0.0f, closeY, width, closeY }, dashes, 2, active == closeLine ? 2.0f : 1.0f);

    auto label = [&] (const juce::String& text, float y, bool above)
    {
        const juce::Rectangle<float> box (6.0f, juce::jlimit (4.0f, height - 15.0f, above ? y - 15.0f : y + 3.0f), 104.0f, 12.0f);
        g.setColour (ColourPalette::curveArea().withAlpha (0.7f));
        g.fillRoundedRectangle (box.withWidth (juce::GlyphArrangement::getStringWidth (pfs::Fonts::getBody (10.0f), text) + 6.0f), 2.0f);
        g.setColour (ColourPalette::textBright().withAlpha (0.9f));
        g.drawText (text, box.translated (3.0f, 0.0f), juce::Justification::centredLeft, false);
    };
    g.setFont (pfs::Fonts::getBody (10.0f));
    const bool ducking = settings.style == GateStyle::Ducking;
    label ((ducking ? "ducks " : "opens ") + pfs::ValueText::fixed (lineDB (openLine), 1), openY, true);
    if (closeY - openY > 2.0f)
        label ((ducking ? "lets go " : "closes ") + pfs::ValueText::fixed (lineDB (closeLine), 1), closeY, false);

    g.setFont (pfs::Fonts::getBody (9.0f));
    const float labelStep = step < 6.0f ? step : step * 2.0f;
    for (float dB = -labelStep; dB > -range + 1.0f; dB -= labelStep)
    {
        const juce::Rectangle<float> box (width - 25.0f, dbToY (dB) - 6.0f, 21.0f, 12.0f);
        g.setColour (ColourPalette::curveArea().withAlpha (0.6f));      // the bars often cover the whole height
        g.fillRoundedRectangle (box, 2.0f);
        g.setColour (ColourPalette::textBright().withAlpha (0.7f));
        g.drawText (juce::String ((int) dB), box, juce::Justification::centred);
    }

    g.setColour (ColourPalette::gridLineStrong());
    g.drawRect (area, 1.0f);
}
