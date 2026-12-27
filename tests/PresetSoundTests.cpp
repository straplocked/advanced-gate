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
#include <juce_core/juce_core.h>
#include "TestHelpers.h"
#include "PluginProcessor.h"
#include "parameters/ParameterIDs.h"
#include <map>

// Plays every preset the kind of track it is made for, and checks that it lets
// the wanted sound through and turns down what is in between.

namespace
{
    constexpr double kRate = 48000.0;
    constexpr double kTwoPi = juce::MathConstants<double>::twoPi;
    constexpr double kPeriod = 2.0;     // from one hit or phrase to the next
    constexpr double kLength = 14.0;
    using Buffer = juce::AudioBuffer<float>;

    enum class Source { kick, snare, tom, hiHat, voice, guitar, bass };

    /** The wanted sound and, apart from it, what else the mic picks up. */
    struct Track
    {
        Buffer wanted { 2, (int) (kLength * kRate) }, unwanted { 2, (int) (kLength * kRate) };
        double wantedEnd = 0.0;     // of each period: when the sound is over
    };

    Track make (Source source)
    {
        Track track;
        juce::Random rng (3);
        float smooth = 0.0f, last = 0.0f;
        for (int i = 0; i < track.wanted.getNumSamples(); ++i)
        {
            const double t = i / kRate, at = std::fmod (t, kPeriod);
            const double noise = rng.nextFloat() * 2.0 - 1.0;
            smooth += 0.2f * ((float) noise - smooth);
            const double bright = noise - last;
            last = (float) noise;

            // The other drums, half a beat away
            const double other = std::fmod (t + 0.5 * kPeriod, kPeriod);
            const double kick = std::exp (-at * 14.0) * std::sin (kTwoPi * (50.0 * at + 4.0 * (1.0 - std::exp (-at * 40.0))));
            const double otherKick = std::exp (-other * 14.0) * std::sin (kTwoPi * (50.0 * other + 4.0 * (1.0 - std::exp (-other * 40.0))));
            const double snare = std::exp (-at * 18.0) * (0.6 * std::sin (kTwoPi * 190.0 * at) + 0.5 * noise);
            const double otherSnare = std::exp (-other * 18.0) * (0.6 * std::sin (kTwoPi * 190.0 * other) + 0.5 * noise);
            const double tom = std::exp (-at * 7.0) * std::sin (kTwoPi * 110.0 * at);
            const double hat = std::exp (-at * 25.0) * bright * 0.5;
            const double otherHat = std::exp (-other * 40.0) * bright * 0.5;
            const double hiss = 0.0006 * noise;

            double wanted = 0.0, unwanted = hiss;
            switch (source)
            {
                case Source::kick:   wanted = 0.7 * kick;  unwanted += 0.045 * otherSnare + 0.02 * otherHat; track.wantedEnd = 0.2; break;
                case Source::snare:  wanted = 0.6 * snare; unwanted += 0.03 * otherKick + 0.06 * otherHat;   track.wantedEnd = 0.15; break;
                case Source::tom:    wanted = 0.6 * tom;   unwanted += 0.04 * otherKick + 0.05 * otherSnare; track.wantedEnd = 0.3; break;
                case Source::hiHat:  wanted = 0.3 * hat;   unwanted += 0.03 * otherSnare + 0.05 * otherKick; track.wantedEnd = 0.08; break;
                case Source::voice:
                {
                    // Syllables for 0.55 s, then a breath-like pause
                    const double env = at < 0.55 ? std::pow (std::abs (std::sin (kTwoPi * at / 0.366)), 0.4) * std::min (1.0, at / 0.01) * std::min (1.0, (0.55 - at) / 0.03) : 0.0;
                    for (int h = 1; h <= 12; ++h)
                        wanted += 0.22 / h * env * std::sin (kTwoPi * 140.0 * h * t);
                    wanted += 0.02 * env * noise;
                    unwanted = 0.0025 * noise + 0.002 * std::sin (kTwoPi * 60.0 * t);
                    track.wantedEnd = 0.5;
                    break;
                }
                case Source::guitar:
                case Source::bass:
                {
                    const double f = source == Source::bass ? 55.0 : 147.0;
                    const double env = std::min (1.0, at / 0.003) * std::exp (-at * 3.0) * std::min (1.0, std::max (0.0, (0.5 - at) / 0.04));
                    for (int h = 1; h <= 8; ++h)
                        wanted += 0.35 / h * env * std::sin (kTwoPi * f * h * t);
                    unwanted = 0.0008 * std::sin (kTwoPi * 60.0 * t) + 0.0006 * std::sin (kTwoPi * 180.0 * t) + 0.0006 * noise;
                    track.wantedEnd = 0.35;
                    break;
                }
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                track.wanted.setSample (ch, i, (float) wanted);
                track.unwanted.setSample (ch, i, (float) unwanted);
            }
        }
        return track;
    }

    Source sourceFor (const pfs::Preset& preset)
    {
        static const std::map<juce::String, Source> special { { "Snare Clean", Source::snare }, { "Snare Ghost Notes", Source::snare },
            { "Snare 80s", Source::snare }, { "Tom Ring Out", Source::tom }, { "Tom Short", Source::tom }, { "Hi-Hat Bleed", Source::hiHat },
            { "Snare Pop", Source::snare }, { "Duck Under Voice", Source::voice }, { "Talkback Mute", Source::voice }, { "Bass Quiet Rests", Source::bass } };
        if (const auto it = special.find (preset.name); it != special.end())
            return it->second;
        if (preset.category == "Vocals" || preset.category == "Talk & Comedy")
            return Source::voice;
        return preset.category == "Guitars" || preset.category == "Synths" ? Source::guitar : Source::kick;
    }

    float valueOf (const pfs::Preset& preset, const char* id, float fallback)
    {
        for (const auto& [name, value] : preset.values)
            if (name == id)
                return value;
        return fallback;
    }
}

class PresetSoundTests : public juce::UnitTest
{
public:
    PresetSoundTests() : juce::UnitTest ("Presets on their tracks", "AdvancedGate") {}

    void runTest() override
    {
        beginTest ("Every preset opens for its sound and turns down the rest");
        std::map<Source, Track> tracks;
        const bool print = juce::SystemStats::getEnvironmentVariable ("GATE_PRESET_REPORT", {}).isNotEmpty();

        const auto count = AdvancedGateProcessor().getPresetManager().getAllPresets().size();
        for (size_t index = 0; index < count; ++index)
        {
            AdvancedGateProcessor p;
            const auto preset = p.getPresetManager().getAllPresets()[index];
            if (! preset.isFactory || valueOf (preset, ParamIDs::kHostSync, 0.0f) > 0.5f || valueOf (preset, ParamIDs::kMIDITrigger, 0.0f) > 0.5f)
                continue;
            const bool external = preset.hint.contains ("External");
            const auto source = sourceFor (preset);
            if (tracks.count (source) == 0)
                tracks.emplace (source, make (source));
            const auto& track = tracks.at (source);

            p.enableAllBuses();
            p.prepareToPlay (kRate, 512);
            p.getPresetManager().applyPreset ((int) index);
            if (external)
                p.getAPVTS().getParameter (ParamIDs::kSCExternal)->setValueNotifyingHost (1.0f);

            const int length = track.wanted.getNumSamples();
            Buffer mixed (2, length);
            for (int ch = 0; ch < 2; ++ch)
            {
                mixed.copyFrom (ch, 0, track.wanted, ch, 0, length);
                mixed.addFrom (ch, 0, track.unwanted, ch, 0, length);
            }
            std::vector<HistoryColumn> columns;
            juce::MidiBuffer midi;
            for (int start = 0; start + 512 <= length; start += 512)
            {
                Buffer block (p.getTotalNumInputChannels(), 512);
                for (int ch = 0; ch < block.getNumChannels(); ++ch)
                    block.copyFrom (ch, 0, mixed, ch % 2, start, 512);
                p.processBlock (block, midi);
                p.getGateEngine().getHistory().readAll ([&] (const HistoryColumn& c) { columns.push_back (c); });
            }

            // Gain while the sound plays, and shortly before the next one. The
            // first seconds are for the auto threshold to settle.
            const double delay = p.getLatencySamples() / kRate;
            float leastInSound = 100.0f, mostInSound = -100.0f, before = 0.0f;
            int chatter = 0, periods = 0;
            for (double start = 2.0 * kPeriod; start < kLength - 1.1 * kPeriod; start += kPeriod)
            {
                auto columnAt = [&] (double t) -> const HistoryColumn& { return columns[(size_t) ((start + t) / HistoryFifo::kColumnSeconds)]; };
                for (double t = 0.012 + delay; t < track.wantedEnd * 0.6; t += HistoryFifo::kColumnSeconds)
                {
                    leastInSound = std::min (leastInSound, columnAt (t).gain);
                    mostInSound = std::max (mostInSound, columnAt (t).gain);
                }
                before += columnAt (0.98 * kPeriod).gain;
                bool open = columnAt (-0.1).open;
                for (double t = -0.1; t < kPeriod - 0.1; t += HistoryFifo::kColumnSeconds)
                    if (columnAt (t).open != open)
                    {
                        open = ! open;
                        ++chatter;
                    }
                ++periods;
            }
            before /= (float) periods;
            const float switches = (float) chatter / (float) periods;
            const float range = valueOf (preset, ParamIDs::kRange, 60.0f);
            const auto style = (GateStyle) (int) valueOf (preset, ParamIDs::kStyle, 0.0f);

            const auto report = preset.name + ": in the sound " + juce::String (leastInSound, 1) + " to " + juce::String (mostInSound, 1)
                                + " dB, before the next " + juce::String (before, 1) + " dB, range " + juce::String (range, 0)
                                + ", threshold moved " + juce::String (p.getGateEngine().getThresholdOffsetDB(), 1) + ", switches " + juce::String (switches, 1);
            if (print)
                logMessage (report);

            if (style == GateStyle::Ducking)
            {
                expect (mostInSound < -0.7f * range || valueOf (preset, ParamIDs::kAttack, 1.0f) > 20.0f, report);
                expect (before > -0.5f * range, report);
            }
            else if (style == GateStyle::Upward)
            {
                expect (mostInSound > 0.6f * range, report);
                expect (before < 0.5f, report);
            }
            else
            {
                expect (leastInSound > -1.5f, report);
                // Shallow expanders need not reach their range, but must do something
                expect (before < -std::min (0.5f * range, 12.0f), report);
            }
            // Opens and closes once per sound. Syllables may add a few, and the
            // overheads are meant to open for the other drums too.
            const bool several = source == Source::voice || preset.name == "Overheads Calm";
            expect (switches <= (several ? 6.0f : 2.5f), report);
        }
    }
};

static PresetSoundTests presetSoundTests;
