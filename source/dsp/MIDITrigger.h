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

#include <juce_audio_basics/juce_audio_basics.h>
#include <bitset>
#include <cmath>

// Opens the gate from MIDI: while a note is held the trigger is at full scale,
// whatever its velocity, and silent otherwise. The short ramps only keep the
// audition tone from clicking.
class MIDITrigger
{
public:
    void prepare (double sampleRate)
    {
        coefficient = (float) (1.0 - std::exp (-1.0 / (0.0002 * sampleRate)));
        reset();
    }

    void reset()
    {
        level = 0.0f;
        held.reset();
    }

    // Writes numSamples of the trigger. Only events in [startSample, startSample +
    // numSamples) of the messages count, so a host block can be rendered in parts.
    void processBlock (const juce::MidiBuffer& midiMessages, float* output, int numSamples, int startSample = 0)
    {
        int position = 0;
        for (const auto metadata : midiMessages)
        {
            const int at = metadata.samplePosition - startSample;
            if (at < 0)
                continue;
            if (at >= numSamples)
                break;
            render (output, position, at);
            position = at;

            const auto message = metadata.getMessage();
            if (message.isNoteOn())
                held.set ((size_t) message.getNoteNumber());
            else if (message.isNoteOff())
                held.reset ((size_t) message.getNoteNumber());
            else if (message.isAllNotesOff() || message.isAllSoundOff())
                held.reset();
        }
        render (output, position, numSamples);
    }

private:
    void render (float* output, int from, int to)
    {
        const float target = held.any() ? 1.0f : 0.0f;
        for (int i = from; i < to; ++i)
        {
            level += (target - level) * coefficient;
            if (std::abs (target - level) < 1.0e-5f)
                level = target;
            output[i] = level;
        }
    }

    float coefficient = 1.0f, level = 0.0f;
    std::bitset<128> held;
};
