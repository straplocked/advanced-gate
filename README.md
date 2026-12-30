# Advanced Gate

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0--or--later-blue.svg)](LICENSE)
[![Build](https://github.com/straplocked/advanced-gate/actions/workflows/build.yml/badge.svg)](https://github.com/straplocked/advanced-gate/actions/workflows/build.yml)

A gate and expander plugin built with [JUCE 8](https://juce.com/). It keeps bleed, noise and tails out of a track, shapes drums, makes hits louder, or ducks one track under another. You see what goes in, what comes out, and the two lines where the gate opens and closes, and you can drag both. A sister of Advanced EQ, Compressor, Limiter and MB.

![Advanced Gate on a snare mic](docs/images/plugin-screenshot.png)

*Dark: what the microphone picks up, with kick and hi-hat bleed. Bright: what comes out. Red: the gain.*

![Dragging the threshold](docs/images/threshold-drag.gif)

## Features

- **Six styles:** Clean, Classic, Vocal, Guitar, Upward and Ducking
- **Scrolling level display** with the opening and closing levels as lines to drag
- **Hysteresis** you can set, so that the gate does not flutter when a note dies away
- **Auto threshold:** follows how loud the track is, so a preset fits quiet and loud takes
- **Threshold, ratio, range and knee,** from a gentle 1.5:1 expander to a hard gate that mutes
- **Attack from 0.01 ms, hold up to 1 s, release up to 5 s, lookahead up to 20 ms**
- **Triggers:** the track itself, an external sidechain, MIDI notes, or pulses in the tempo of the song
- **6-band sidechain EQ** with 11 shapes and slopes up to 96 dB/oct, per band on stereo, left, right, mid or side, with listen
- **Stereo:** left/right or mid/side with adjustable link, mid only, side only, mid drives side, side drives mid
- **Mix, separate dry level and wet pan,** and Delta to hear only what is removed
- **Oversampling** up to 32x
- **45 presets** for drums, vocals, talk and comedy, guitars, bass, synths, rhythm, ducking and upward expansion. Save, share and import your own
- **Undo, A/B, MIDI learn, View menu (mini view, sizes, bigger text and controls), help on hover**
- **Track link:** shares its spectrum, so Advanced EQ and Advanced MB can show where tracks mask each other
- **[All plugins in one window](https://github.com/straplocked/pfs-core/blob/main/docs/all-plugins.md):** see and change the Advanced plugins of every track from here

| Sidechain | Host sync |
|---|---|
| ![Sidechain EQ](docs/images/sidechain-eq.gif) | ![Pulses in the tempo of the song](docs/images/host-sync.gif) |

## Styles

| Style | For | What it does |
|---|---|---|
| **Clean** | Anything | Steady and smooth |
| **Classic** | Drums | Quick, with a release that falls fast and then slows down |
| **Vocal** | Voice | Opens gently on soft sounds such as breaths, fast on words; softer knee |
| **Guitar** | Guitar, bass, keys | Closes along with the natural decay of a note |
| **Upward** | Drums, flat recordings | What is above the threshold gets louder, by at most 12 dB and never past 0 dBFS |
| **Ducking** | Music under a voice, bass under a kick | What is above the threshold turns the track down |

## Formats

VST3, CLAP and Standalone on macOS, Windows and Linux; AU on macOS. AAX if you have the Avid SDK.

The AU is an effect without MIDI input in most hosts. Use the VST3 to play the gate from MIDI.

## Building

CMake 3.25+ and a C++20 compiler (Clang 14+, GCC 12+, MSVC 2022).

```bash
git clone --recurse-submodules https://github.com/straplocked/advanced-gate.git
cd advanced-gate
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

More in [docs/building.md](docs/building.md).

## Documentation

- [Controls](docs/parameters.md)
- [Window and display](docs/ui.md)
- [Presets](docs/presets.md)
- [How the gate works](docs/dsp.md)
- [Code overview](docs/architecture.md)

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

[GNU General Public License v3.0 or later](LICENSE).
