# Code overview

```
Input gain/pan ─┬─ dry copy, delayed by the latency ──────────────────────┐
                └─ oversample ─ M/S encode ─ lookahead delay ─ gain ─ M/S decode ─ down ─ wet gain/pan ─ mix ─ output gain/pan
                       │                                       │
   trigger: track or sidechain input × level × auto threshold ─ sidechain EQ ─ level detector ─ link ─ GateCore
            or MIDI notes / host sync pulses (no EQ)
```

| Path | Purpose |
|---|---|
| `source/PluginProcessor` | Host interface, state, A/B, bypass, track link |
| `source/PluginEditor` | Window layout |
| `source/dsp/GateEngine` | The whole audio path |
| `source/dsp/GateCore` | Level detector; opening, hold, closing for one channel |
| `source/dsp/GateStyle.h` | The styles and the static curve |
| `source/dsp/AutoThreshold.h` | Scales the trigger to a fixed level |
| `source/dsp/MIDITrigger.h`, `HostSyncPulse.h` | Triggers without sound |
| `source/dsp/SidechainEQ` | 6 bands, also draws the graph's curves |
| `source/metering/HistoryFifo.h` | 5 ms columns for the scrolling display |
| `source/parameters/` | IDs, ranges, the atomics the audio thread reads |
| `source/presets/FactoryPresets.cpp` | The factory presets |
| `source/ui/components/GateDisplay` | Transfer curve, scrolling levels, meters, open lamp |
| `source/ui/components/BottomControlStrip` | The three tabs |
| `source/ui/help/HelpTextDatabase.h` | Help on hover |
| `source/utils/Constants.h` | Ranges and defaults |

## Tests

| File | Checks |
|---|---|
| `GateTests` | Curve, times, hysteresis, flutter, distortion, styles, stereo, triggers, mixing, display data |
| `PresetSoundTests` | Every preset on a kick, snare, tom, hi-hat, voice, guitar or bass with bleed: it must let the sound through and turn the rest down |
| `ConformanceTests` | The shared kit of pfs-core, track link, presets |
| `LatencyTransitionTests` | Lookahead and oversampling changes during playback |
| `AutomationTests`, `ProcessorTests` | State, automation, layouts |
