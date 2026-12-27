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
#include "dsp/GateEngine.h"

using namespace TestHelpers;

namespace
{
    constexpr double kRate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    Buffer render (const GateParameters& p, Buffer audio, const Buffer* sidechain = nullptr, const juce::MidiBuffer& midi = {},
                   juce::AudioPlayHead* playHead = nullptr, double rate = kRate)
    {
        GateEngine engine;
        engine.updateParameters (p);
        engine.prepare (rate, audio.getNumSamples(), audio.getNumChannels());
        engine.process (audio, sidechain, midi, playHead);
        return audio;
    }

    /** A sine that steps through levels: { seconds, dB }. */
    Buffer steps (std::initializer_list<std::pair<double, float>> parts, double freq = 1000.0, double rate = kRate)
    {
        double total = 0.0;
        for (const auto& part : parts)
            total += part.first;
        Buffer b (2, (int) std::ceil (total * rate));
        b.clear();
        int i = 0;
        for (const auto& [seconds, dB] : parts)
            for (const int end = i + (int) (seconds * rate); i < end; ++i)
            {
                const float v = juce::Decibels::decibelsToGain (dB, -150.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / rate);
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        return b;
    }

    float levelAt (const Buffer& b, double seconds, double window = 0.02, int ch = 0)
    {
        return rmsDB (b, ch, (int) (seconds * kRate), (int) (window * kRate)) + 3.0103f;    // peak of the sine
    }

    /** First moment after `from` at which the output is within `dB` of the input. */
    double timeUntil (const Buffer& in, const Buffer& out, double from, float dB, bool closing)
    {
        const int window = 48;
        for (int i = (int) (from * kRate); i + window < in.getNumSamples(); i += 4)
        {
            const float gain = rmsDB (out, 0, i, window) - rmsDB (in, 0, i, window);
            if (closing ? gain <= dB : gain >= dB)
                return i / kRate - from;
        }
        return 1.0e9;
    }

    GateParameters gate (GateStyle style = GateStyle::Clean)
    {
        GateParameters p;
        p.gate = { -30.0f, 10.0f, 0.0f, 40.0f, 4.0f, 1.0f, 0.0f, 100.0f, style };
        return p;
    }

    const GateStyle gatingStyles[] = { GateStyle::Clean, GateStyle::Classic, GateStyle::Vocal, GateStyle::Guitar };

    struct Transport : juce::AudioPlayHead
    {
        bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (120.0);
            info.setPpqPosition (0.0);
            info.setIsPlaying (playing);
            return info;
        }
    };
}

class GateTests : public juce::UnitTest
{
public:
    GateTests() : juce::UnitTest ("Gate", "AdvancedGate") {}

    void runTest() override
    {
        testCurve();
        testTiming();
        testHysteresis();
        testSteadiness();
        testStyles();
        testLookahead();
        testStereo();
        testTriggers();
        testMixing();
        testHistory();
    }

private:
    void testCurve()
    {
        beginTest ("Settled gain follows ratio, range and knee, as drawn");
        for (auto style : gatingStyles)
            for (float ratio : { 1.5f, 3.0f, 100.0f })
                for (float knee : { 0.0f, 12.0f })
                    for (float level : { -10.0f, -29.0f, -34.0f, -45.0f, -60.0f })
                    {
                        auto p = gate (style);
                        p.gate.ratio = ratio;
                        p.gate.knee = knee;
                        const auto in = steps ({ { 0.5, level } });
                        const auto out = render (p, in);
                        const float expected = StaticCurve::gainDB (level, level >= -30.0f, -30.0f, ratio, knee, 40.0f, 4.0f, style);
                        expectWithinAbsoluteError (levelAt (out, 0.45) - level, expected, 0.6f,
                                                   "style " + juce::String ((int) style) + " ratio " + juce::String (ratio)
                                                   + " knee " + juce::String (knee) + " level " + juce::String (level));
                    }

        beginTest ("Range fully up mutes, ratio 1:1 does nothing");
        {
            auto p = gate();
            p.gate.ratio = 100.0f;
            p.gate.range = Constants::kMaxRange;
            const auto in = steps ({ { 0.3, -10.0f }, { 0.7, -45.0f } });
            auto out = render (p, in);
            expectEquals (out.getMagnitude ((int) (0.8 * kRate), (int) (0.2 * kRate)), 0.0f);
            p.gate.ratio = 1.0f;
            out = render (p, in);
            for (int i = 0; i < in.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i) - in.getSample (0, i)) > 1.0e-6f)
                {
                    expect (false, "1:1 changed sample " + juce::String (i));
                    break;
                }
        }
    }

    void testTiming()
    {
        beginTest ("Attack, hold and release take the time on the knob");
        for (float attack : { 5.0f, 50.0f })
        {
            auto p = gate();
            p.gate.attackMs = attack;
            const auto in = steps ({ { 0.2, -60.0f }, { 0.5, -6.0f } });
            const double ms = 1000.0 * timeUntil (in, render (p, in), 0.2, -0.45f, false);      // 95 %
            logMessage ("Attack " + juce::String (attack) + " ms: 95 % after " + juce::String (ms, 1) + " ms");
            expect (ms > attack * 0.6 && ms < attack * 1.4 + 1.5, "attack " + juce::String (ms, 2));
        }
        for (auto style : gatingStyles)
            for (float hold : { 0.0f, 100.0f })
                for (float release : { 50.0f, 300.0f })
                {
                    auto p = gate (style);
                    p.gate.holdMs = hold;
                    p.gate.releaseMs = release;
                    const auto in = steps ({ { 0.3, -6.0f }, { 1.2, -60.0f } });
                    const auto out = render (p, in);
                    const double starts = 1000.0 * timeUntil (in, out, 0.3, -1.0f, true);
                    const double ends = 1000.0 * timeUntil (in, out, 0.3, -38.0f, true);
                    logMessage ("Style " + juce::String ((int) style) + " hold " + juce::String (hold) + " release " + juce::String (release)
                                + ": starts after " + juce::String (starts, 1) + ", closed after " + juce::String (ends, 1) + " ms");
                    // The detector itself needs a moment to see that a sound is over
                    expect (starts >= hold && starts < hold + 85.0, "starts " + juce::String (starts, 1));
                    expect (ends - starts > release * 0.7 && ends - starts < release * 1.35 + 10.0, "takes " + juce::String (ends - starts, 1));
                }
    }

    void testHysteresis()
    {
        beginTest ("Stays open down to the threshold minus the hysteresis");
        auto p = gate();
        p.gate.hysteresis = 8.0f;
        const auto in = steps ({ { 0.3, -20.0f }, { 0.5, -36.0f }, { 0.5, -40.0f }, { 0.5, -32.0f }, { 0.3, -28.0f } });
        const auto out = render (p, in);
        expectWithinAbsoluteError (levelAt (out, 0.75), -36.0f, 0.1f, "open at -36, above the closing line");
        expect (levelAt (out, 1.25) < -70.0f, "closed at -40");
        expect (levelAt (out, 1.75) < -45.0f, "still closed at -32, below the threshold");
        expectWithinAbsoluteError (levelAt (out, 2.05), -28.0f, 0.1f, "open again");
    }

    void testSteadiness()
    {
        beginTest ("No flutter: a steady or wavering note never opens and closes on its own");
        for (auto style : gatingStyles)
            for (double freq : { 41.2, 82.4, 440.0 })
                for (float level : { -29.5f, -30.5f, -33.0f })
                {
                    Buffer in (2, (int) (3.0 * kRate));
                    for (int i = 0; i < in.getNumSamples(); ++i)
                    {
                        const double t = i / kRate;
                        const float dB = level + 1.0f * (float) std::sin (juce::MathConstants<double>::twoPi * 5.0 * t);     // vibrato
                        const float v = juce::Decibels::decibelsToGain (dB) * (float) std::sin (juce::MathConstants<double>::twoPi * freq * t);
                        in.setSample (0, i, v);
                        in.setSample (1, i, v);
                    }
                    auto p = gate (style);
                    p.gate.ratio = 100.0f;
                    GateEngine engine;
                    engine.updateParameters (p);
                    engine.prepare (kRate, 64, 2);
                    int changes = 0;
                    bool wasOpen = false;
                    for (int start = 0; start + 64 <= in.getNumSamples(); start += 64)
                    {
                        Buffer view (in.getArrayOfWritePointers(), 2, start, 64);
                        engine.process (view, nullptr, {}, nullptr);
                        changes += engine.isOpen() != wasOpen ? 1 : 0;
                        wasOpen = engine.isOpen();
                    }
                    // Guitar and Upward use less hysteresis, on purpose
                    expect (changes <= (style == GateStyle::Guitar ? 2 : 1), juce::String (changes) + " changes, style " + juce::String ((int) style)
                                             + ", " + juce::String (freq) + " Hz at " + juce::String (level));
                }

        beginTest ("An open gate adds no distortion, not even to low notes");
        for (auto style : gatingStyles)
        {
            const auto in = steps ({ { 1.0, -12.0f } }, 50.0);
            const auto out = render (gate (style), in);
            float worst = 0.0f;
            for (int i = (int) (0.5 * kRate); i < in.getNumSamples(); ++i)
                worst = std::max (worst, std::abs (out.getSample (0, i) - in.getSample (0, i)));
            expect (worst < 1.0e-6f, "error " + juce::String (worst));
        }

        beginTest ("Expanding a steady low note keeps the gain steady");
        for (auto style : gatingStyles)
        {
            auto p = gate (style);
            p.gate.ratio = 2.0f;
            const auto out = render (p, steps ({ { 2.0, -40.0f } }, 50.0));
            float lowest = 100.0f, highest = -100.0f;
            for (double t = 1.0; t < 1.9; t += 0.02)
            {
                lowest = std::min (lowest, levelAt (out, t, 0.02));
                highest = std::max (highest, levelAt (out, t, 0.02));
            }
            expect (highest - lowest < 0.1f, "varies by " + juce::String (highest - lowest, 2) + " dB");
        }
    }

    void testStyles()
    {
        beginTest ("Vocal opens gently on a soft sound and fast on a loud one");
        {
            auto p = gate (GateStyle::Vocal);
            p.gate.attackMs = 10.0f;
            const auto soft = steps ({ { 0.2, -60.0f }, { 0.5, -29.0f } });
            const auto loud = steps ({ { 0.2, -60.0f }, { 0.5, -10.0f } });
            const double softTime = timeUntil (soft, render (p, soft), 0.2, -0.45f, false);
            const double loudTime = timeUntil (loud, render (p, loud), 0.2, -0.45f, false);
            logMessage ("Soft " + juce::String (softTime * 1000.0, 1) + " ms, loud " + juce::String (loudTime * 1000.0, 1) + " ms");
            expect (softTime > 3.0 * loudTime);
        }

        beginTest ("Guitar fades out no faster than the string: no sudden cut");
        {
            Buffer in (2, (int) (4.0 * kRate));
            for (int i = 0; i < in.getNumSamples(); ++i)
            {
                const double t = i / kRate;
                const float v = (float) (0.5 * std::exp (-t * 1.7) * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t));     // 15 dB per second
                in.setSample (0, i, v);
                in.setSample (1, i, v);
            }
            auto p = gate (GateStyle::Guitar);
            p.gate = { -30.0f, 3.0f, 6.0f, 60.0f, 4.0f, 1.0f, 20.0f, 200.0f, GateStyle::Guitar };
            const auto out = render (p, in);
            float steepest = 0.0f, before = 0.0f;
            for (double t = 0.3; t < 3.9; t += 0.02)
            {
                const float gain = levelAt (out, t) - levelAt (in, t);
                steepest = std::max (steepest, before - gain);
                before = gain;
            }
            logMessage ("Steepest fall " + juce::String (steepest, 2) + " dB in 20 ms");
            expect (steepest < 2.5f);
            expect (before < -20.0f, "should have faded, is at " + juce::String (before, 1));
        }

        beginTest ("Ducking turns down what is above the threshold and comes back");
        {
            auto p = gate (GateStyle::Ducking);
            p.gate.ratio = 100.0f;
            p.gate.range = 12.0f;
            const auto in = steps ({ { 0.4, -40.0f }, { 0.4, -10.0f }, { 0.6, -40.0f } });
            const auto out = render (p, in);
            expectWithinAbsoluteError (levelAt (out, 0.3), -40.0f, 0.1f);
            expectWithinAbsoluteError (levelAt (out, 0.7), -22.0f, 0.1f);
            expectWithinAbsoluteError (levelAt (out, 1.3), -40.0f, 0.1f);
        }

        beginTest ("Upward raises what is above the threshold, by 12 dB at most and never over full scale");
        {
            auto p = gate (GateStyle::Upward);
            p.gate.ratio = 100.0f;
            for (float level : { -40.0f, -26.0f, -15.0f, -6.0f, 0.0f })
            {
                const float out = levelAt (render (p, steps ({ { 0.6, level } })), 0.55);
                expect (level < -30.0f ? std::abs (out - level) < 0.1f : out >= level - 0.1f, "at " + juce::String (level) + ": " + juce::String (out, 1));
                expect (out <= 0.1f && out - level <= 12.1f, "at " + juce::String (level) + ": " + juce::String (out, 1));
            }
            expectWithinAbsoluteError (levelAt (render (p, steps ({ { 0.6, -15.0f } })), 0.55), -3.0f, 0.2f);
        }
    }

    void testLookahead()
    {
        beginTest ("Lookahead lets the start of a hit through whole");
        auto p = gate();
        p.gate.attackMs = 2.0f;
        const auto in = steps ({ { 0.2, -100.0f }, { 0.2, -6.0f } });
        auto lost = [&] (float lookahead)
        {
            p.lookaheadMs = lookahead;
            const auto out = render (p, in);
            const int start = (int) (0.2 * kRate), delay = juce::roundToInt (lookahead * 0.001 * kRate), length = (int) (0.001 * kRate);
            return rmsDB (in, 0, start, length) - rmsDB (out, 0, start + delay, length);
        };
        const float without = lost (0.0f), with = lost (4.0f);
        logMessage ("First millisecond loses " + juce::String (without, 1) + " dB, with lookahead " + juce::String (with, 2) + " dB");
        expect (without > 3.0f);
        expect (with < 0.6f);
    }

    void testStereo()
    {
        beginTest ("Stereo link: together at 100 %, apart at 0 %, partly in between");
        auto in = steps ({ { 0.5, -10.0f } });
        in.applyGain (1, 0, in.getNumSamples(), juce::Decibels::decibelsToGain (-35.0f));      // right at -45
        auto p = gate();
        expectWithinAbsoluteError (levelAt (render (p, in), 0.45, 0.02, 1), -45.0f, 0.1f, "linked");
        p.stereoLink = 0.0f;
        auto out = render (p, in);
        expect (levelAt (out, 0.45, 0.02, 1) < -80.0f, "not linked");
        expectWithinAbsoluteError (levelAt (out, 0.45), -10.0f, 0.1f);
        p.stereoLink = 5.0f;        // the left counts 26 dB less: below the threshold
        expect (levelAt (render (p, in), 0.45, 0.02, 1) < -80.0f, "5 %");
        p.stereoLink = 50.0f;       // 6 dB less: still above it
        expectWithinAbsoluteError (levelAt (render (p, in), 0.45, 0.02, 1), -45.0f, 0.1f, "50 %");

        beginTest ("Mid and side modes gate only what they say");
        Buffer ms (2, (int) (0.5 * kRate));         // loud mid at 1 kHz, soft side at 3 kHz
        for (int i = 0; i < ms.getNumSamples(); ++i)
        {
            const float mid = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / kRate);
            const float side = 0.005f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000.0 * i / kRate);
            ms.setSample (0, i, mid + side);
            ms.setSample (1, i, mid - side);
        }
        auto levels = [&] (int mode, float link)
        {
            p.stereoMode = mode;
            p.stereoLink = link;
            auto b = render (p, ms);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float l = b.getSample (0, i), r = b.getSample (1, i);
                b.setSample (0, i, 0.5f * (l + r));
                b.setSample (1, i, 0.5f * (l - r));
            }
            return std::pair { levelAt (b, 0.45, 0.02, 0) - juce::Decibels::gainToDecibels (0.3f),
                               levelAt (b, 0.45, 0.02, 1) - juce::Decibels::gainToDecibels (0.005f) };
        };
        using P = GateParameters;
        struct Case { int mode; float link; bool midOpen, sideOpen; };
        for (const auto& c : { Case { P::midSide, 0.0f, true, false }, Case { P::midSide, 100.0f, true, true }, Case { P::midOnly, 0.0f, true, true },
                               Case { P::sideOnly, 0.0f, true, false }, Case { P::midGatesSide, 0.0f, true, true }, Case { P::sideGatesMid, 0.0f, false, true } })
        {
            const auto [mid, side] = levels (c.mode, c.link);
            const juce::String where = "mode " + juce::String (c.mode) + ": mid " + juce::String (mid, 1) + ", side " + juce::String (side, 1);
            expect (c.midOpen ? std::abs (mid) < 0.1f : mid < -30.0f, where);
            expect (c.sideOpen ? std::abs (side) < 0.1f : side < -30.0f, where);
        }

        beginTest ("Mono works");
        Buffer mono (1, 24000);
        mono.copyFrom (0, 0, steps ({ { 0.25, -10.0f }, { 0.25, -50.0f } }), 0, 0, 24000);
        p = gate();
        const auto monoOut = render (p, mono);
        expectWithinAbsoluteError (levelAt (monoOut, 0.2), -10.0f, 0.1f);
        expect (levelAt (monoOut, 0.45) < -85.0f);
    }

    void testTriggers()
    {
        const auto pad = steps ({ { 2.0, -20.0f } });

        beginTest ("External sidechain opens the gate");
        {
            auto p = gate();
            p.scExternal = true;
            const auto key = steps ({ { 0.5, -100.0f }, { 0.5, -10.0f }, { 1.0, -100.0f } });
            const auto out = render (p, pad, &key);
            expect (levelAt (out, 0.4) < -55.0f);
            expectWithinAbsoluteError (levelAt (out, 0.9), -20.0f, 0.1f);
            expect (levelAt (out, 1.9) < -55.0f);
        }

        beginTest ("MIDI notes open the gate for as long as one is held, at any velocity");
        {
            auto p = gate();
            p.midiTrigger = true;
            p.gate.releaseMs = 20.0f;
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 1), (int) (0.5 * kRate));
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), (int) (0.7 * kRate));
            midi.addEvent (juce::MidiMessage::noteOff (1, 60), (int) (0.9 * kRate));
            midi.addEvent (juce::MidiMessage::noteOff (1, 64), (int) (1.2 * kRate));
            const auto out = render (p, pad, nullptr, midi);
            expect (levelAt (out, 0.45) < -55.0f);
            expectWithinAbsoluteError (levelAt (out, 0.55), -20.0f, 0.1f);
            expectWithinAbsoluteError (levelAt (out, 1.15), -20.0f, 0.1f);
            expect (levelAt (out, 1.25) < -55.0f, "closes right after the note");
        }

        beginTest ("Host sync opens in the tempo, and stays open while the song is stopped");
        {
            auto p = gate();
            p.hostSync = true;
            p.syncDiv = 2;          // quarters: 0.5 s at 120 bpm, open for half of it
            p.gate.releaseMs = 20.0f;
            Transport transport;
            auto out = render (p, pad, nullptr, {}, &transport);
            for (double beat : { 0.5, 1.0, 1.5 })
            {
                expectWithinAbsoluteError (levelAt (out, beat + 0.1), -20.0f, 0.1f);
                expect (levelAt (out, beat + 0.4) < -55.0f);
            }
            transport.playing = false;
            out = render (p, pad, nullptr, {}, &transport);
            expectWithinAbsoluteError (levelAt (out, 1.9), -20.0f, 0.1f);
        }

        beginTest ("The sidechain EQ decides what opens the gate, and does not touch the sound");
        {
            auto p = gate();
            p.scBands[0] = { true, 1000.0f, 0.0f, 1.0f, 3, SidechainBand::LowCut, 0 };
            const auto low = steps ({ { 0.5, -10.0f } }, 100.0), high = steps ({ { 0.5, -10.0f } }, 5000.0);
            expect (levelAt (render (p, low), 0.45) < -45.0f, "bass must not open it");
            expectWithinAbsoluteError (levelAt (render (p, high), 0.45), -10.0f, 0.1f);
        }

        beginTest ("Auto threshold: the same take 18 dB softer is gated the same");
        {
            Buffer take (2, (int) (6.0 * kRate));
            for (int i = 0; i < take.getNumSamples(); ++i)
            {
                const double t = i / kRate;
                const double word = std::fmod (t, 1.0) < 0.6 ? 0.3 : 0.005;
                const float v = (float) (word * std::sin (juce::MathConstants<double>::twoPi * 300.0 * t));
                take.setSample (0, i, v);
                take.setSample (1, i, v);
            }
            auto p = gate();
            p.autoThresh = true;
            const auto loud = render (p, take);
            auto softer = take;
            softer.applyGain (juce::Decibels::decibelsToGain (-18.0f));
            const auto soft = render (p, softer);
            for (double t : { 4.3, 4.9, 5.3, 5.9 })
                expectWithinAbsoluteError (levelAt (soft, t) + 18.0f, levelAt (loud, t), 1.0f);
            expect (levelAt (loud, 5.9) < levelAt (take, 5.9) - 20.0f, "the pauses should close");
        }
    }

    void testMixing()
    {
        beginTest ("Mix, dry gain and delta add up to the input");
        const auto in = steps ({ { 0.3, -10.0f }, { 0.4, -45.0f } });
        for (float lookahead : { 0.0f, 3.0f })
        {
            auto p = gate();
            p.lookaheadMs = lookahead;
            const auto wet = render (p, in);
            p.delta = true;
            const auto delta = render (p, in);
            p.delta = false;
            p.mix = 0.0f;
            const auto dry = render (p, in);
            const int delay = juce::roundToInt (lookahead * 0.001 * kRate);
            float worst = 0.0f, dryError = 0.0f;
            for (int i = delay; i < in.getNumSamples(); ++i)
            {
                const float x = in.getSample (0, i - delay);
                worst = std::max (worst, std::abs (wet.getSample (0, i) + delta.getSample (0, i) - x));
                dryError = std::max (dryError, std::abs (dry.getSample (0, i) - x));
            }
            expect (worst < 1.0e-6f, "gated + delta: " + juce::String (worst));
            expect (dryError < 1.0e-6f, "mix 0: " + juce::String (dryError));
        }
    }

    void testHistory()
    {
        beginTest ("The scrolling display gets levels, gain and state");
        GateEngine engine;
        engine.updateParameters (gate());
        engine.prepare (kRate, 512, 2);
        auto in = steps ({ { 0.5, -10.0f }, { 0.5, -50.0f } });
        std::vector<HistoryColumn> columns;
        for (int start = 0; start + 512 <= in.getNumSamples(); start += 512)
        {
            Buffer view (in.getArrayOfWritePointers(), 2, start, 512);
            engine.process (view, nullptr, {}, nullptr);
            engine.getHistory().readAll ([&] (const HistoryColumn& c) { columns.push_back (c); });
        }
        expectWithinAbsoluteError ((int) columns.size(), 199, 1);
        const auto& loud = columns[80];
        const auto& quiet = columns[190];
        expect (loud.open && ! quiet.open);
        expectWithinAbsoluteError (loud.input, -10.0f, 0.1f);
        expectWithinAbsoluteError (loud.output, -10.0f, 0.1f);
        expectWithinAbsoluteError (loud.trigger, -10.0f, 0.1f);
        expectWithinAbsoluteError (quiet.input, -50.0f, 0.1f);
        expectWithinAbsoluteError (quiet.output, -90.0f, 0.2f);
        expectWithinAbsoluteError (quiet.gain, -40.0f, 0.1f);
    }
};

static GateTests gateTests;
