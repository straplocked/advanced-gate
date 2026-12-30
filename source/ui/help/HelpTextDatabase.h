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
#include <unordered_map>

namespace HelpText
{

inline juce::String getHelpText (const juce::String& componentID)
{
    static const std::unordered_map<std::string, const char*> database = {
        // ==================== Header ====================
        { "header.prevPreset",   "Previous Preset \xe2\x80\x94 cycles backward through the preset list." },
        { "header.nextPreset",   "Next Preset \xe2\x80\x94 cycles forward through the preset list." },
        { "header.presetName",   "Current Preset \xe2\x80\x94 click to browse and select factory or user presets." },
        { "header.savePreset",      "Presets \xe2\x80\x94 save, rename, import and export presets, copy and paste settings, or choose what new instances start with. You can also drop preset files on the window." },
        { "header.undo",         "Undo \xe2\x80\x94 reverses the last parameter change (Cmd+Z)." },
        { "header.redo",         "Redo \xe2\x80\x94 re-applies the last undone change (Cmd+Shift+Z)." },
        { "header.abToggle", "A/B Compare \xe2\x80\x94 switches between two independent settings." },
        { "header.copyAB",          "Copy to the other slot \xe2\x80\x94 puts the settings you hear into the other A/B slot." },
        { "header.delta", "Delta \xe2\x80\x94 plays only what the gate takes away. If you hear words or notes in it, the threshold is too high." },
        { "header.midiLearn",       "MIDI Learn \xe2\x80\x94 ties a hardware control to a parameter. Quicker: right-click any knob." },

        { "header.bypass",          "Bypass \xe2\x80\x94 passes the untouched signal, still in time with the other tracks." },
        { "header.view",            "View \xe2\x80\x94 mini view, window sizes, and bigger text and controls." },
        { "header.all", "All plugins \xe2\x80\x94 the Advanced plugins of every track in one window. Change, bypass and copy any of them from here." },
        { "all.track", "Track \xe2\x80\x94 click to keep it at the top." },
        { "all.card", "Plugin \xe2\x80\x94 drag or click a value to change it, double-click for its default. Click the name to select it, with Shift or Cmd for several: the same control then moves on all of them. Double-click the name for a large view. The arrow has presets, copy, paste and undo." },
        { "all.filter", "Filter \xe2\x80\x94 only shows the tracks with this in their name." },
        { "all.kind", "Type \xe2\x80\x94 only shows one kind of plugin." },
        { "all.size", "Size \xe2\x80\x94 larger cards with more controls, or more of them at once. Pinching does the same." },
        { "all.close", "Close \xe2\x80\x94 back to this plugin. Esc does the same." },

        // ==================== Display ====================
        { "display.compactMeters",  "Meters \xe2\x80\x94 input, gain reduction and output. The range follows Meter Scale." },

        // ==================== Tabs ====================
        { "tab.basic", "Basic \xe2\x80\x94 style, threshold, timing, mix and output." },
        { "tab.advanced", "Advanced \xe2\x80\x94 knee, hysteresis, wet and dry, stereo and input." },
        { "tab.sidechain", "Sidechain \xe2\x80\x94 what triggers the gate, and the EQ in front of the detector." },

        // ==================== Bottom Panel: Row 1 (Primary) ====================
        { "bottom.threshold", "Threshold \xe2\x80\x94 the level that opens the gate (-80 to 0 dB). The ring shows the level of the trigger." },
        { "bottom.ratio", "Ratio \xe2\x80\x94 how hard it turns down what is below the threshold. 2:1 is a gentle expander, above 5:1 it works like a gate, Inf:1 opens and closes fully." },
        { "bottom.attack", "Attack \xe2\x80\x94 how fast it opens (0.01 to 250 ms). If the start of a sound clicks, go slower or add lookahead." },
        { "bottom.release", "Release \xe2\x80\x94 how long it takes to close over the full range (5 to 5000 ms)." },
        { "bottom.outputGain", "Output Gain \xe2\x80\x94 level after the gate (-30 to +30 dB)." },
        { "bottom.style", "Style \xe2\x80\x94 Clean, quick Classic, Vocal (soft on breaths), Guitar (follows the decay), Upward (raises what is above the threshold) and Ducking (turns down above it)." },

        // ==================== Bottom Panel: Row 2 (Secondary) ====================
        { "bottom.knee", "Knee \xe2\x80\x94 how gradually it starts to turn down below the threshold (0 to 30 dB)." },
        { "bottom.range", "Range \xe2\x80\x94 the most it turns down. A small range such as 10 dB sounds more natural than silence. Fully up it mutes." },
        { "bottom.hold", "Hold \xe2\x80\x94 how long it stays open after the level fell below the closing line (0 to 1000 ms)." },
        { "bottom.lookahead", "Lookahead \xe2\x80\x94 opens this much before the sound arrives, so its start is complete (0 to 20 ms). Delays the track by the same time, which the host makes up for." },
        { "bottom.mix", "Mix \xe2\x80\x94 blends in the untouched signal (0 to 100%)." },
        { "bottom.wetGain", "Wet Gain \xe2\x80\x94 level of only the gated signal (-30 to +30 dB). Alt-drag moves the dry gain the opposite way." },
        { "bottom.stereoLink", "Stereo Link \xe2\x80\x94 at 100% both channels open together. At 0% each has a gate of its own." },
        { "bottom.stereoMode", "Stereo Mode \xe2\x80\x94 gate left and right, mid and side, only one of mid and side, or one of them triggered by the other." },
        { "bottom.inputGain", "Input Gain \xe2\x80\x94 level before the gate (-30 to +30 dB)." },
        { "bottom.oversample", "Oversampling \xe2\x80\x94 smoother gain movement with very fast attacks. Costs CPU and a little delay (1x to 32x)." },
        { "bottom.autoThresh", "Auto Threshold \xe2\x80\x94 moves the threshold with the loudness of the track. Set it as if the track averaged -20 dB. Right-click to keep the setting when loading presets." },
        { "bottom.meterScale", "Meter Scale \xe2\x80\x94 the range of the meters and the level display: 9 to 90 dB." },

        { "bottom.dryGain",         "Dry Gain \xe2\x80\x94 adds the untouched signal at this level (off to +30 dB). Alt-drag moves the wet gain the opposite way." },
        { "bottom.wetPan", "Wet Pan \xe2\x80\x94 moves only the gated signal between mid and side, or left and right." },
        { "bottom.wetPanMode",      "Wet Pan Mode \xe2\x80\x94 whether Wet Pan goes between mid and side or left and right." },
        { "bottom.inputPan", "Input Pan \xe2\x80\x94 balance of the signal before the gate." },
        { "bottom.outputPan",       "Output Pan \xe2\x80\x94 balance of the output." },
        { "bottom.maxLookahead",    "Maximum Lookahead \xe2\x80\x94 Auto delays the track by the lookahead in use. A fixed value keeps the delay constant, so the lookahead can be moved or automated without a gap." },

        { "display.curve", "Gate Curve \xe2\x80\x94 input level across, output level up. The dashed line is where it stays open while the level falls." },
        { "display.history", "Levels \xe2\x80\x94 the input dark, what the gate lets through bright. Drag the solid line to set the threshold and the dashed one for the hysteresis. Right-click for the time shown." },
        { "bottom.hysteresis", "Hysteresis \xe2\x80\x94 how far the level must fall below the threshold before it closes. More of it stops chattering (0 to 24 dB)." },
        // ==================== Sidechain ====================
        { "sc.internal", "Internal \xe2\x80\x94 the track opens its own gate." },
        { "sc.external", "External \xe2\x80\x94 the sidechain input of the plugin opens the gate." },
        { "sc.midi", "MIDI \xe2\x80\x94 the gate is open while a note is held." },
        { "sc.hostSync", "Host Sync \xe2\x80\x94 pulses in the tempo of the song open the gate. While the song is stopped it stays open." },
        { "sc.listen",              "Listen \xe2\x80\x94 plays the signal the detector hears, after level and EQ." },
        { "sc.level",               "Sidechain Level \xe2\x80\x94 level of the trigger signal (-36 to +36 dB). Does not change what you hear." },
        { "sc.syncDivision",        "Division \xe2\x80\x94 length of one pulse period." },
        { "sc.syncShape",           "Shape \xe2\x80\x94 course of each pulse." },
        { "sc.syncSpeed",           "Speed \xe2\x80\x94 speeds the pulses up or down: 67% gives dotted notes, 150% triplets." },
        { "sc.syncLength",          "Length \xe2\x80\x94 how much of each period the pulse fills." },
        { "sc.graph",                 "Sidechain EQ \xe2\x80\x94 shapes what the detector hears, not the sound. Drag a dot, double-click to add a band, scroll for Q, Alt-click to switch off, right-click for shapes." },
        { "sc.bandOn",              "Band On \xe2\x80\x94 switches the selected band on or off." },
        { "sc.bandShape",           "Shape \xe2\x80\x94 bell, shelves, cuts, notch, band pass, tilt, all pass or brickwall." },
        { "sc.bandSlope",           "Slope \xe2\x80\x94 steepness of a cut (6 to 96 dB/oct)." },
        { "sc.bandChannel",         "Channel \xe2\x80\x94 apply the band to stereo, or only to left, right, mid or side." },
        { "sc.bandFreq",            "Frequency \xe2\x80\x94 of the selected band. Double-click to type." },
        { "sc.bandGain",            "Gain \xe2\x80\x94 of the selected band. Double-click to type." },
        { "sc.bandQ",               "Q \xe2\x80\x94 bandwidth of the selected band. Higher is narrower." },
    };

    auto it = database.find (componentID.toStdString());
    if (it != database.end())
        return juce::String::fromUTF8 (it->second);

    return {};
}

} // namespace HelpText
