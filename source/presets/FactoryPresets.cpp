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
#include "FactoryPresets.h"
#include "../dsp/GateStyle.h"
#include "../parameters/ParameterIDs.h"

namespace
{

using Style = GateStyle;
using Setting = std::pair<const char*, float>;

constexpr float mute = Constants::kMaxRange, hard = Constants::kMaxRatio;

/** What most presets set. Anything else goes into `more`, or keeps its default. */
struct Settings
{
    Style style = Style::Clean;
    float threshold = -40, ratio = 10, range = 60;
    float attack = 1, hold = 20, release = 100, lookahead = 0;
    float knee = 3, hysteresis = 4, mix = 100;
    /** The threshold follows how loud the track is, so the preset fits at once. */
    bool autoThreshold = false;
    std::vector<Setting> more {};
};

enum Slope { db6, db12, db24, db48 };

/** The trigger hears only what is above or below a frequency, or between two. */
std::vector<Setting> hearAbove (float frequency) { return { { ParamIDs::kSCLCOn, 1 }, { ParamIDs::kSCLCFreq, frequency }, { ParamIDs::kSCLCSlope, db48 } }; }
std::vector<Setting> hearBelow (float frequency) { return { { ParamIDs::kSCHCOn, 1 }, { ParamIDs::kSCHCFreq, frequency }, { ParamIDs::kSCHCSlope, db48 } }; }

std::vector<Setting> operator+ (std::vector<Setting> a, const std::vector<Setting>& b)
{
    a.insert (a.end(), b.begin(), b.end());
    return a;
}
std::vector<Setting> hearBetween (float low, float high) { return hearAbove (low) + hearBelow (high); }

enum Division { whole, half, quarter, eighth, sixteenth, thirtySecond, dottedQuarter, dottedEighth, quarterTriplet, eighthTriplet };
enum Shape { square, triangle, sine, sawtooth };
std::vector<Setting> pulses (Division division, Shape shape, float length)
{
    return { { ParamIDs::kHostSync, 1 }, { ParamIDs::kSyncDiv, (float) division }, { ParamIDs::kSyncShape, (float) shape }, { ParamIDs::kSyncLength, length } };
}

} // namespace

std::vector<pfs::Preset> FactoryPresets::getAll()
{
    std::vector<pfs::Preset> presets;
    auto add = [&presets] (const char* name, const char* category, const char* hint, const Settings& s)
    {
        pfs::Preset preset { name, category, hint, true, {},
            { { ParamIDs::kStyle, (float) (int) s.style }, { ParamIDs::kThreshold, s.threshold }, { ParamIDs::kRatio, s.ratio },
              { ParamIDs::kRange, s.range }, { ParamIDs::kAttack, s.attack }, { ParamIDs::kHold, s.hold },
              { ParamIDs::kRelease, s.release }, { ParamIDs::kLookahead, s.lookahead }, { ParamIDs::kKnee, s.knee },
              { ParamIDs::kHysteresis, s.hysteresis }, { ParamIDs::kMix, s.mix }, { ParamIDs::kAutoThresh, s.autoThreshold ? 1.0f : 0.0f } } };
        for (const auto& [id, value] : s.more)
            preset.values.emplace_back (id, value);
        presets.push_back (std::move (preset));
    };

    //==========================================================================
    add ("Kick Tight", "Drums", "Only the kick, no bleed. The trigger hears the low end alone. Longer Release for more ring.",
         { .style = Style::Classic, .threshold = -20, .ratio = hard, .range = mute, .attack = 0.1f, .hold = 60, .release = 120, .lookahead = 1, .autoThreshold = true, .more = hearBelow (150) });
    add ("Kick Natural", "Drums", "Turns the bleed between kicks down by 18 dB instead of muting it.",
         { .threshold = -22, .ratio = 6, .range = 18, .attack = 0.5f, .hold = 80, .release = 200, .lookahead = 1, .knee = 6, .autoThreshold = true, .more = hearBelow (200) });
    add ("Snare Clean", "Drums", "Keeps the hi-hat out of the snare: the trigger hears the body of the drum only.",
         { .threshold = -20, .ratio = hard, .range = 40, .attack = 0.1f, .hold = 70, .release = 150, .lookahead = 1, .hysteresis = 6, .autoThreshold = true, .more = hearBetween (150, 900) });
    add ("Snare Ghost Notes", "Drums", "Gentle, so that quiet notes stay. Turns the bleed down by 10 dB.",
         { .threshold = -30, .ratio = 3, .range = 10, .attack = 0.5f, .hold = 60, .release = 200, .lookahead = 1, .knee = 10, .autoThreshold = true, .more = hearBetween (150, 2500) });
    add ("Snare 80s", "Drums", "Put it on a snare with a big reverb: a full tail that stops dead.",
         { .style = Style::Classic, .threshold = -18, .ratio = hard, .range = mute, .attack = 0.1f, .hold = 280, .release = 40, .lookahead = 1, .autoThreshold = true });
    add ("Tom Ring Out", "Drums", "Opens on the hit and lets the tom sing before it closes.",
         { .threshold = -18, .ratio = hard, .range = mute, .attack = 0.2f, .hold = 200, .release = 500, .lookahead = 2, .hysteresis = 8, .autoThreshold = true, .more = hearBetween (60, 500) });
    add ("Tom Short", "Drums", "Dry, short toms for busy fills.",
         { .style = Style::Classic, .threshold = -18, .ratio = hard, .range = 50, .attack = 0.2f, .hold = 90, .release = 180, .lookahead = 2, .hysteresis = 6, .autoThreshold = true, .more = hearBetween (60, 500) });
    add ("Hi-Hat Bleed", "Drums", "On the hi-hat mic: opens for the cymbal, not for kick and snare.",
         { .threshold = -24, .ratio = 4, .range = 14, .attack = 0.5f, .hold = 30, .release = 90, .lookahead = 1, .autoThreshold = true, .more = hearAbove (6000) });
    add ("Overheads Calm", "Drums", "A little less room between the hits.",
         { .threshold = -24, .ratio = 1.8f, .range = 8, .attack = 2, .hold = 40, .release = 300, .knee = 12, .autoThreshold = true });
    add ("Room Mics Pump", "Drums", "Set the trigger to External and send it the snare: the room opens with every hit.",
         { .style = Style::Classic, .threshold = -18, .ratio = hard, .range = 30, .attack = 0.5f, .hold = 120, .release = 160, .autoThreshold = true });
    add ("E-Drums Cross-Talk", "Drums", "Removes the faint double hits and noise of electronic drums.",
         { .threshold = -22, .ratio = hard, .range = mute, .attack = 0.05f, .hold = 40, .release = 120, .autoThreshold = true });
    add ("Loop Tighten", "Drums", "Shortens the tails in a drum loop.",
         { .threshold = -22, .ratio = 3, .range = 24, .attack = 0.2f, .hold = 10, .release = 60, .knee = 6, .autoThreshold = true });
    add ("Loop Chop", "Drums", "Only the peaks of a loop stay: instant stutter.",
         { .style = Style::Classic, .threshold = -14, .ratio = hard, .range = mute, .attack = 0.05f, .hold = 15, .release = 25, .hysteresis = 6, .autoThreshold = true });

    //==========================================================================
    add ("Vocal Gentle", "Vocals", "Headphone bleed and room noise fade between the lines. You should not hear it work.",
         { .style = Style::Vocal, .threshold = -34, .ratio = 2.5f, .range = 14, .attack = 3, .hold = 120, .release = 300, .lookahead = 5, .knee = 6, .autoThreshold = true });
    add ("Vocal Tight", "Vocals", "Silence between the lines, for a dense mix.",
         { .style = Style::Vocal, .threshold = -36, .ratio = 6, .range = 40, .attack = 2, .hold = 90, .release = 180, .lookahead = 5, .autoThreshold = true });
    add ("Vocal Breaths Down", "Vocals", "Breaths get quieter, words stay. Raise the threshold until the breaths drop.",
         { .style = Style::Vocal, .threshold = -30, .ratio = 2, .range = 9, .attack = 4, .hold = 60, .release = 150, .lookahead = 5, .knee = 8, .autoThreshold = true, .more = hearBelow (1500) });
    add ("Vocal Booth Noise", "Vocals", "For a quiet booth: only computer hum and hiss go.",
         { .style = Style::Vocal, .threshold = -34, .ratio = 4, .range = 20, .attack = 3, .hold = 200, .release = 500, .lookahead = 5, .autoThreshold = true });
    add ("Scream Tight", "Vocals", "Fast and firm for loud vocals with a lot of gain.",
         { .threshold = -28, .ratio = hard, .range = 50, .attack = 0.5f, .hold = 50, .release = 90, .lookahead = 2, .hysteresis = 6, .autoThreshold = true });
    add ("Reverb Tail Cut", "Vocals", "On a reverb return: the tail ends when the singer stops.",
         { .threshold = -32, .ratio = 4, .range = 40, .attack = 5, .hold = 150, .release = 400, .autoThreshold = true });

    //==========================================================================
    add ("Talk Mic", "Talk & Comedy", "One person, one mic. Keeps the pauses quiet without cutting words off.",
         { .style = Style::Vocal, .threshold = -34, .ratio = 3, .range = 16, .attack = 2, .hold = 250, .release = 400, .lookahead = 8, .autoThreshold = true });
    add ("Several Mics", "Talk & Comedy", "Put it on every mic of a group: whoever talks is open, the others drop by 12 dB.",
         { .style = Style::Vocal, .threshold = -28, .ratio = 8, .range = 12, .attack = 2, .hold = 300, .release = 350, .lookahead = 8, .hysteresis = 6, .autoThreshold = true });
    add ("Punchline Room", "Talk & Comedy", "Slow and shallow, so that laughter and timing stay alive.",
         { .style = Style::Vocal, .threshold = -34, .ratio = 2, .range = 8, .attack = 5, .hold = 500, .release = 800, .lookahead = 10, .knee = 8, .autoThreshold = true });
    add ("Phone Recording", "Talk & Comedy", "Heavy hiss and traffic: a deeper cut in the pauses.",
         { .style = Style::Vocal, .threshold = -34, .ratio = 4, .range = 26, .attack = 3, .hold = 220, .release = 300, .lookahead = 8, .autoThreshold = true, .more = hearBetween (200, 4000) });

    //==========================================================================
    add ("Guitar Amp Hum", "Guitars", "Follows the note as it dies away, then the hum is gone.",
         { .style = Style::Guitar, .threshold = -40, .ratio = 5, .range = 50, .attack = 1, .hold = 40, .release = 300, .lookahead = 1, .autoThreshold = true });
    add ("Metal Rhythm", "Guitars", "Stops with the palm mute. Before the amp plug-in works best.",
         { .style = Style::Classic, .threshold = -26, .ratio = hard, .range = mute, .attack = 0.2f, .hold = 15, .release = 40, .lookahead = 1, .hysteresis = 6, .autoThreshold = true });
    add ("Before the Amp Plug-in", "Guitars", "On the clean DI, so that the distortion has no noise to raise.",
         { .style = Style::Guitar, .threshold = -44, .ratio = 8, .range = 60, .attack = 0.5f, .hold = 30, .release = 200, .autoThreshold = true });
    add ("Clean Guitar Sustain", "Guitars", "Long notes ring out untouched, only the noise under them goes.",
         { .style = Style::Guitar, .threshold = -44, .ratio = 4, .range = 24, .attack = 2, .hold = 100, .release = 800, .autoThreshold = true });
    add ("Acoustic Room", "Guitars", "A little less room and handling noise.",
         { .style = Style::Guitar, .threshold = -36, .ratio = 1.6f, .range = 8, .attack = 3, .hold = 80, .release = 500, .knee = 10, .autoThreshold = true });

    //==========================================================================
    add ("Bass Quiet Rests", "Bass", "String noise and hum disappear in the rests.",
         { .style = Style::Guitar, .threshold = -40, .ratio = 3, .range = 36, .attack = 2, .hold = 60, .release = 250, .lookahead = 2, .autoThreshold = true });
    add ("Bass Locks to Kick", "Bass", "Set the trigger to External and send it the kick: the bass sounds only with it.",
         { .threshold = -18, .ratio = hard, .range = 24, .attack = 3, .hold = 60, .release = 140, .autoThreshold = true });
    add ("Synth Noise Floor", "Synths", "Takes the hiss of an analog synth out of the pauses.",
         { .threshold = -46, .ratio = 6, .range = 50, .attack = 1, .hold = 100, .release = 600, .autoThreshold = true });
    add ("Synth Follows Drums", "Synths", "Set the trigger to External and send it the hi-hat or a loop: a pad starts to play the groove.",
         { .threshold = -24, .ratio = hard, .range = mute, .attack = 2, .hold = 40, .release = 120, .autoThreshold = true });
    add ("Synth Played by MIDI", "Synths", "Send notes to the gate: the sound is there only while a key is held.",
         { .threshold = -20, .ratio = hard, .range = mute, .attack = 3, .hold = 0, .release = 80, .more = { { ParamIDs::kMIDITrigger, 1 } } });

    //==========================================================================
    add ("Trance Gate 1/16", "Rhythm", "Chops a pad into sixteenths while the song plays. Length on the Sidechain tab sets how short.",
         { .threshold = -20, .ratio = hard, .range = mute, .attack = 1.5f, .hold = 0, .release = 30, .more = pulses (sixteenth, square, 50) });
    add ("Trance Gate 1/8", "Rhythm", "Eighths with a soft edge.",
         { .threshold = -20, .ratio = hard, .range = mute, .attack = 4, .hold = 0, .release = 80, .more = pulses (eighth, square, 50) });
    add ("Dotted Groove", "Rhythm", "Dotted eighths against the beat. Mix brings the straight sound back.",
         { .threshold = -20, .ratio = hard, .range = 30, .attack = 3, .hold = 0, .release = 90, .mix = 85, .more = pulses (dottedEighth, square, 55) });
    add ("Triplet Pulse", "Rhythm", "Eighth triplets for a rolling feel.",
         { .threshold = -20, .ratio = hard, .range = 24, .attack = 3, .hold = 0, .release = 60, .more = pulses (eighthTriplet, square, 50) });
    add ("Soft Tremolo", "Rhythm", "A slow swell in time with the song, for organs and keys.",
         { .threshold = -20, .ratio = 2, .range = 9, .attack = 25, .hold = 0, .release = 250, .more = pulses (quarter, square, 50) });

    //==========================================================================
    add ("Duck Under Voice", "Ducking", "On the music: set the trigger to External and send it the voice. Range is how far it drops.",
         { .style = Style::Ducking, .threshold = -28, .ratio = 6, .range = 9, .attack = 60, .hold = 400, .release = 900, .knee = 6, .autoThreshold = true });
    add ("Duck Under Kick", "Ducking", "On the bass: set the trigger to External and send it the kick.",
         { .style = Style::Ducking, .threshold = -18, .ratio = hard, .range = 8, .attack = 1, .hold = 30, .release = 120, .lookahead = 1, .autoThreshold = true });
    add ("Pump on the Beat", "Ducking", "The track breathes on every beat without a sidechain.",
         { .style = Style::Ducking, .threshold = -20, .ratio = hard, .range = 14, .attack = 2, .hold = 0, .release = 260, .more = pulses (quarter, square, 12) });
    add ("Talkback Mute", "Ducking", "On the monitors: set the trigger to External and send it the talkback mic.",
         { .style = Style::Ducking, .threshold = -40, .ratio = hard, .range = 30, .attack = 10, .hold = 500, .release = 400 });

    //==========================================================================
    add ("Drum Punch Up", "Upward", "Makes the hits louder and leaves the rest alone. Range is the most it adds.",
         { .style = Style::Upward, .threshold = -20, .ratio = 2, .range = 5, .attack = 0.5f, .hold = 5, .release = 80, .autoThreshold = true });
    add ("Bring Back Dynamics", "Upward", "For flat, over-compressed recordings: loud moments rise by up to 3 dB.",
         { .style = Style::Upward, .threshold = -20, .ratio = 1.4f, .range = 3, .attack = 5, .hold = 10, .release = 150, .knee = 8, .autoThreshold = true });
    add ("Snare Pop", "Upward", "Lifts only the backbeat in a drum bus.",
         { .style = Style::Upward, .threshold = -20, .ratio = 3, .range = 4, .attack = 0.5f, .hold = 10, .release = 90, .autoThreshold = true, .more = hearBetween (180, 1200) });

    return presets;
}
