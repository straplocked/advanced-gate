/*
 * Advanced Gate - Open-source gate and expander plugin
 * Copyright (C) 2026 Advanced Gate contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Runs the shared conformance tests (pfs-core/test) on this plugin.
 */

#define PFS_TEST_IMPLEMENTATION 1
#include <pfs_test/pfs_test.h>
#include <pfs_test/Presets.h>
#include <pfs_test/TrackLink.h>
#include <pfs_test/Window.h>
#include <pfs_test/AllPlugins.h>
#include "PluginProcessor.h"
#include "parameters/ParameterIDs.h"

namespace
{
    using juce::AudioProcessor;
    using pfs::test::setParam;

    pfs::test::Config makeConfig()
    {
        pfs::test::Config c;
        c.category = "AdvancedGate";
        c.create = [] { return std::make_unique<AdvancedGateProcessor>(); };

        // Ratio 1:1 never changes the gain.
        auto neutral = [] (float lookaheadMs, int oversampling)
        {
            return [=] (AudioProcessor& p)
            {
                setParam (p, ParamIDs::kRatio, 1.0f);
                setParam (p, ParamIDs::kLookahead, lookaheadMs);
                setParam (p, ParamIDs::kOversample, (float) oversampling);
            };
        };
        c.neutral = { { "no latency", neutral (0.0f, 0) },
                      { "lookahead 5 ms", neutral (5.0f, 0) },
                      { "oversampling 4x", neutral (0.0f, 2) },
                      { "lookahead 5 ms + 32x", neutral (5.0f, 5) },
                      { "lookahead 1 ms of a fixed 10 ms", [=] (AudioProcessor& p)
                      {
                          neutral (1.0f, 0) (p);
                          setParam (p, ParamIDs::kLookaheadMax, 5.0f);
                      } } };

        auto working = [] (int style, float mix)
        {
            return [=] (AudioProcessor& p)
            {
                setParam (p, ParamIDs::kThreshold, -14.0f);     // the test signal goes up and down around it
                setParam (p, ParamIDs::kRatio, 20.0f);
                setParam (p, ParamIDs::kStyle, (float) style);
                setParam (p, ParamIDs::kMix, mix);
            };
        };
        c.busy = { { "clean", working (0, 100.0f) },
                   { "classic, mix 50%", working (1, 50.0f) },
                   { "vocal", working (2, 100.0f) },
                   { "guitar", working (3, 100.0f) },
                   { "upward", working (4, 100.0f) },
                   { "ducking", working (5, 100.0f) },
                   { "auto threshold + dry gain + wet pan + low cut + 4x", [=] (AudioProcessor& p)
                   {
                       working (0, 100.0f) (p);
                       setParam (p, ParamIDs::kAutoThresh, 1.0f);
                       setParam (p, ParamIDs::kDryGain, -12.0f);
                       setParam (p, ParamIDs::kWetPan, 0.4f);
                       setParam (p, ParamIDs::kSCLCOn, 1.0f);
                       setParam (p, ParamIDs::kOversample, 2.0f);
                       setParam (p, ParamIDs::kLookahead, 2.0f);
                   } },
                   { "M/S unlinked, every sidechain band, fixed lookahead, 2x", [=] (AudioProcessor& p)
                   {
                       working (1, 70.0f) (p);
                       setParam (p, ParamIDs::kStereoMode, 1.0f);
                       setParam (p, ParamIDs::kStereoLink, 30.0f);
                       setParam (p, ParamIDs::kOversample, 1.0f);
                       setParam (p, ParamIDs::kLookaheadMax, 4.0f);
                       int shape = 5;                      // notch, band pass, tilt, all pass, brickwalls
                       for (const auto& band : ParamIDs::kSidechainBands)
                       {
                           setParam (p, band.on, 1.0f);
                           setParam (p, band.gain, 4.0f);
                           setParam (p, band.shape, (float) shape);
                           setParam (p, band.channel, (float) (shape % 5));
                           ++shape;
                       }
                   } } };

        c.sweepBase = working (0, 100.0f);
        // Attack jumps to its 10 microsecond minimum here: the gate then opens
        // within a sample, as asked. The rest are switches that change what you
        // hear at once.
        c.mayClick = { ParamIDs::kAttack, ParamIDs::kStyle, ParamIDs::kDelta, ParamIDs::kSCAudition, ParamIDs::kSCExternal,
                       ParamIDs::kMIDITrigger, ParamIDs::kHostSync, ParamIDs::kSyncDiv, ParamIDs::kSyncShape,
                       ParamIDs::kStereoMode, ParamIDs::kAutoThresh, ParamIDs::kWetPanMode };
        for (const auto& band : ParamIDs::kSidechainBands)
            for (auto* id : { band.on, band.slope, band.shape, band.channel })
                c.mayClick.add (id);
        pfs::test::addFactoryPresets<AdvancedGateProcessor> (c);
        return c;
    }
}

static pfs::test::ConformanceTests conformanceTests (makeConfig());
static pfs::test::TrackLinkTests<AdvancedGateProcessor> trackLinkTests ("AdvancedGate");
static pfs::test::PresetTests<AdvancedGateProcessor> presetTests ("AdvancedGate", "ratio", { "Synth Played by MIDI" });
static pfs::test::WindowTests<AdvancedGateProcessor> windowTests ("AdvancedGate");
static pfs::test::AllPluginsTests<AdvancedGateProcessor> allPluginsTests ("AdvancedGate");
