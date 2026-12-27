# CLAUDE.md -- Advanced Gate

JUCE 8 gate and expander plugin (VST3/AU/CLAP/Standalone). Sister of Advanced EQ, Compressor, Limiter and MB; the skeleton comes from the compressor.

![Advanced Gate](docs/images/plugin-screenshot.png)

## Shared code (pfs-core)

Fonts, value formatting, the oversampler, the spectrum visualiser, the help overlay, presets, MIDI learn and the track link live in the JUCE module `libs/pfs-core` (submodule, repo straplocked/pfs-core), namespace `pfs`. Change shared code there and keep all Advanced plugins building.

`tests/ConformanceTests.cpp` runs the shared conformance tests (`libs/pfs-core/test/README.md`): buffer sizes, latency, bypass, bad input, state, allocations, clicks. When you add a mode or a control that adds latency, add it to the setups there.

## Build and test

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DADVANCED_GATE_BUILD_TESTS=ON && cmake --build build
./build/tests/AdvancedGateTests
```

`GATE_PRESET_REPORT=1` prints what every preset does to its test track. Docs images: `tools/capture_screenshots.sh` (Linux, Xvfb).

## Rules

- The audio thread never allocates, locks or does I/O. Parameters are atomics (`GateParameterAttachment.h`), display data goes through lock-free queues.
- The gain comes from `StaticCurve::gainDB()` in `GateStyle.h`, for the audio and for the drawn curve. Do not write a second version for the display.
- Lookahead and oversampling change the latency: during playback they are faded (`GateEngine::applyLatencyChange`).
- New parameters go to the end of the layout, new styles to the end of the enum, so that sessions keep working.
- Presets never touch the parameters in `PresetManager::isGlobal()`. Add a parameter there if it belongs to the instance and not to the sound.
- Never `git commit -a`: it can commit changes inside the submodules.

## Where things are

See [docs/architecture.md](docs/architecture.md). Adding a parameter, style or preset: [CONTRIBUTING.md](CONTRIBUTING.md).
