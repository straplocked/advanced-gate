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

#include "ParameterLayout.h"
#include "ParameterIDs.h"
#include "../utils/Constants.h"


namespace
{
    /** Compact sidechain-EQ frequency text ("80", "999", "1.2k", "12k") so the
        values fit the small knob text boxes (they used to print 999.9999390). */
    juce::AudioParameterFloatAttributes scFreqAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("Hz")
            .withStringFromValueFunction ([] (float hz, int)
            {
                if (hz >= 9950.0f) return juce::String (juce::roundToInt (hz / 1000.0f)) + "k";
                if (hz >= 999.5f)  return juce::String (hz / 1000.0f, 1) + "k";
                return juce::String (juce::roundToInt (hz));
            })
            .withValueFromStringFunction ([] (const juce::String& text)
            {
                auto t = text.trim().toLowerCase();
                const bool kilo = t.containsChar ('k');
                return t.retainCharacters ("0123456789.").getFloatValue() * (kilo ? 1000.0f : 1.0f);
            });
    }

    /** One-decimal dB text without "-0.0". */
    juce::AudioParameterFloatAttributes scGainAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float db, int)
            {
                auto t = juce::String (db, 1);
                return t.startsWithChar ('-') && ! t.containsAnyOf ("123456789") ? t.substring (1) : t;
            });
    }

    /** A level whose lowest value stands for silence. */
    juce::AudioParameterFloatAttributes levelAttributes (float silence)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([silence] (float db, int)
            {
                return db <= silence ? juce::String ("-inf") : juce::String (db, 1);
            })
            .withValueFromStringFunction ([silence] (const juce::String& text)
            {
                return text.containsIgnoreCase ("inf") ? silence : text.getFloatValue();
            });
    }
}

namespace ParameterLayout
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace Constants;
    using Range = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const juce::String& name, Range range, float def,
                               juce::AudioParameterFloatAttributes attributes = {})
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def, attributes));
    };
    auto addBool = [&layout] (const char* id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&layout] (const char* id, const juce::String& name, const juce::StringArray& items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    const auto dB = juce::AudioParameterFloatAttributes().withLabel ("dB");
    const auto ms = juce::AudioParameterFloatAttributes().withLabel ("ms");
    const auto percent = juce::AudioParameterFloatAttributes().withLabel ("%");

    // New parameters go to the end, so that hosts keep the order of the old ones.

    // ---- Dynamics ----
    addFloat (ParamIDs::kThreshold, "Threshold", { kMinThreshold, kMaxThreshold, 0.1f }, kDefaultThreshold, dB);
    addFloat (ParamIDs::kRatio, "Ratio", { kMinRatio, kMaxRatio, 0.01f, 0.3f }, kDefaultRatio);
    addFloat (ParamIDs::kRange, "Range", { kMinRange, kMaxRange, 0.1f, 0.7f }, kDefaultRange, dB);
    addFloat (ParamIDs::kKnee, "Knee", { kMinKnee, kMaxKnee, 0.1f, 0.5f }, kDefaultKnee, dB);
    addFloat (ParamIDs::kHysteresis, "Hysteresis", { kMinHysteresis, kMaxHysteresis, 0.1f, 0.6f }, kDefaultHysteresis, dB);
    addFloat (ParamIDs::kAttack, "Attack", { kMinAttack, kMaxAttack, 0.001f, 0.25f }, kDefaultAttack, ms);
    addFloat (ParamIDs::kHold, "Hold", { kMinHold, kMaxHold, 0.1f, 0.35f }, kDefaultHold, ms);
    addFloat (ParamIDs::kRelease, "Release", { kMinRelease, kMaxRelease, 0.1f, 0.3f }, kDefaultRelease, ms);
    addFloat (ParamIDs::kLookahead, "Lookahead", { kMinLookahead, kMaxLookahead, 0.01f, 0.5f }, kDefaultLookahead, ms);
    addChoice (ParamIDs::kLookaheadMax, "Maximum Lookahead", ParamIDs::getMaxLookaheadNames(), 0);
    addChoice (ParamIDs::kStyle, "Style", ParamIDs::getStyleNames(), 0);
    addBool (ParamIDs::kAutoThresh, "Auto Threshold", false);

    // ---- Levels ----
    addFloat (ParamIDs::kInputGain, "Input Gain", { kMinGainDB, kMaxGainDB, 0.01f }, 0.0f, dB);
    addFloat (ParamIDs::kInputPan, "Input Pan", { -1.0f, 1.0f, 0.01f }, 0.0f);
    addFloat (ParamIDs::kOutputGain, "Output Gain", { kMinGainDB, kMaxGainDB, 0.01f }, 0.0f, dB);
    addFloat (ParamIDs::kOutputPan, "Output Pan", { -1.0f, 1.0f, 0.01f }, 0.0f);
    addFloat (ParamIDs::kMix, "Mix", { 0.0f, 100.0f, 0.1f }, 100.0f, percent);
    addFloat (ParamIDs::kWetGain, "Wet Gain", { kMinGainDB, kMaxGainDB, 0.01f }, 0.0f, dB);
    addFloat (ParamIDs::kDryGain, "Dry Gain", { kMinDryGain, kMaxGainDB, 0.1f, 1.6f }, kMinDryGain, levelAttributes (kMinDryGain));
    addFloat (ParamIDs::kWetPan, "Wet Pan", { -1.0f, 1.0f, 0.01f }, 0.0f);
    addChoice (ParamIDs::kWetPanMode, "Wet Pan Mode", ParamIDs::getWetPanModeNames(), 0);

    // ---- Stereo ----
    addFloat (ParamIDs::kStereoLink, "Stereo Link", { 0.0f, 100.0f, 0.1f }, 100.0f, percent);
    addChoice (ParamIDs::kStereoMode, "Stereo Mode", ParamIDs::getStereoModeNames(), 0);

    // ---- Trigger ----
    addBool (ParamIDs::kSCExternal, "SC External", false);
    addBool (ParamIDs::kMIDITrigger, "MIDI Trigger", false);
    addBool (ParamIDs::kHostSync, "Host Sync", false);
    addChoice (ParamIDs::kSyncDiv, "Sync Division", ParamIDs::getSyncDivisionNames(), 3);
    addChoice (ParamIDs::kSyncShape, "Sync Shape", ParamIDs::getSyncShapeNames(), 0);
    addFloat (ParamIDs::kSyncSpeed, "Sync Speed", { 50.0f, 200.0f, 0.1f, 0.63f }, 100.0f, percent);
    addFloat (ParamIDs::kSyncLength, "Sync Length", { 1.0f, 100.0f, 0.1f }, 50.0f, percent);
    addFloat (ParamIDs::kSCLevel, "SC Level", { -kMaxSCLevel, kMaxSCLevel, 0.1f }, 0.0f, scGainAttributes());

    constexpr float defaultFreqs[] = { 20.0f, 200.0f, 1000.0f, 3000.0f, 8000.0f, 20000.0f };
    static_assert (std::size (defaultFreqs) == ParamIDs::kNumSidechainBands);
    for (int i = 0; i < ParamIDs::kNumSidechainBands; ++i)
    {
        const auto& band = ParamIDs::kSidechainBands[i];
        const juce::String name (band.name);
        const bool bell = band.defaultShape == 0, shelf = band.defaultShape == 1 || band.defaultShape == 2;
        addBool (band.on, name + " On", bell);
        addFloat (band.freq, name + " Freq", { kMinSCFreq, kMaxSCFreq, 0.0f, 0.25f }, defaultFreqs[i], scFreqAttributes());
        addFloat (band.gain, name + " Gain", { -15.0f, 15.0f, 0.1f }, 0.0f, scGainAttributes());
        addFloat (band.q, name + " Q", { 0.1f, 10.0f, 0.0f, 0.4f }, shelf ? 0.7071f : 1.0f);
        addChoice (band.slope, name + " Slope", ParamIDs::getSCSlopeNames(), 1);
        addChoice (band.shape, name + " Shape", ParamIDs::getSCShapeNames(), band.defaultShape);
        addChoice (band.channel, name + " Channel", ParamIDs::getSCChannelNames(), 0);
    }

    // ---- Listening, quality, display ----
    addBool (ParamIDs::kSCAudition, "SC Audition", false);
    addBool (ParamIDs::kDelta, "Delta", false);
    addBool (ParamIDs::kBypass, "Bypass", false);
    addChoice (ParamIDs::kOversample, "Oversampling", ParamIDs::getOversamplingNames(), 0);
    addBool (ParamIDs::kCompactMode, "Compact Mode", false);
    addChoice (ParamIDs::kMeterScale, "Meter Scale", ParamIDs::getMeterScaleNames(), kDefaultMeterScaleIndex);

    return layout;
}

} // namespace ParameterLayout
