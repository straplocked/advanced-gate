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

#include <juce_core/juce_core.h>
#include <vector>

/** A few milliseconds of audio, for the scrolling display. Levels in dB. */
struct HistoryColumn
{
    float input = -100.0f, output = -100.0f;
    float trigger = -100.0f;        // what the threshold is compared with
    float gain = 0.0f;              // of the channel that is turned down more
    bool open = false;
};

/** Carries the columns from the audio thread to the display, without locks.
    While no display reads, new columns are dropped. */
class HistoryFifo
{
public:
    static constexpr double kColumnSeconds = 0.005;

    bool push (const HistoryColumn& column)
    {
        const auto scope = fifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
            return false;
        columns[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)] = column;
        return true;
    }

    template <typename Fn>
    void readAll (Fn&& fn)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        scope.forEach ([&] (int i) { fn (columns[(size_t) i]); });
    }

private:
    static constexpr int kSize = 1024;
    juce::AbstractFifo fifo { kSize };
    std::vector<HistoryColumn> columns { (size_t) kSize };
};
