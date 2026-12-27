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

#include <juce_audio_processors/juce_audio_processors.h>
#include "../../metering/HistoryFifo.h"
#include "../../dsp/GateCore.h"

/** The last seconds of audio: the input dark, what the gate lets through
    bright in front of it, and the two levels where it opens and closes. Both
    lines can be dragged. Right-click for the length of the window. */
class LevelHistory : public juce::Component
{
public:
    explicit LevelHistory (juce::AudioProcessorValueTreeState&);

    void push (const HistoryColumn&);
    /** `offset` is how far the lines are shifted against the threshold setting. */
    void update (const GateSettings&, float offset, float rangeDB, bool showTrigger);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    enum Line { none = 0, openLine, closeLine };

    float dbToY (float dB) const;
    float yToDb (float y) const;
    float lineDB (Line) const;
    Line lineAt (float y) const;
    juce::RangedAudioParameter& parameterOf (Line) const;
    const HistoryColumn& columnAt (int index) const { return columns[(size_t) ((first + index) % (int) columns.size())]; }
    void setWindow (double seconds);

    juce::AudioProcessorValueTreeState& apvts;
    std::vector<HistoryColumn> columns;     // a ring, `first` is the oldest
    int first = 0;
    double windowSeconds = 5.0;

    GateSettings settings;
    float offset = 0.0f, range = 60.0f;
    bool showTrigger = false;
    Line hovered = none, dragged = none;

    juce::RectangleList<float> inputBars, outputBars, openBars;     // reused, so painting rarely allocates
};
