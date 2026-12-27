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
#include "../LookAndFeel/ColourPalette.h"
#include "../../utils/Constants.h"

class GainReductionDisplay : public juce::Component
{
public:
    GainReductionDisplay();

    void paint (juce::Graphics& g) override;
    void setGainReduction (float grDB);
    void setScale (float rangeDB) { scaleDB = rangeDB; }

private:
    float gainReduction = 0.0f;
    float scaleDB = 40.0f;
};
