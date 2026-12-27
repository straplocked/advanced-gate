# Controls

## Basic

| Control | Range | Default | |
|---|---|---|---|
| Style | 6 styles | Clean | See the [README](../README.md#styles) |
| Auto Thr | on/off | off | The threshold follows how loud the track is |
| Threshold | -80 to 0 dB | -40 | Where the gate opens |
| Ratio | 1:1 to 100:1 | 10:1 | How steeply it turns down below the threshold. Upward uses it for the boost |
| Range | 0 to 100 dB | 60 | The most it turns down. 100 mutes |
| Attack | 0.01 to 250 ms | 1 | How fast it opens |
| Hold | 0 to 1000 ms | 20 | How long it stays open after the level fell |
| Release | 5 to 5000 ms | 100 | How fast it closes |
| Lookahead | 0 to 20 ms | 0 | Opens before the sound. Adds latency |
| Mix | 0 to 100 % | 100 | |
| Output | -30 to +30 dB | 0 | |

## Advanced

| Control | Range | Default | |
|---|---|---|---|
| Knee | 0 to 30 dB | 3 | Rounds the corner at the threshold |
| Hysteresis | 0 to 24 dB | 4 | How far the level must fall below the threshold before it closes |
| Wet, Wet Pan | ±30 dB, M/S or L/R | 0, center | The gated sound |
| Dry | off, -60 to +30 dB | off | Adds the untouched sound |
| Stereo | L/R, M/S, Mid only, Side only, M>S, S>M | L/R | M>S: the mid opens the side, S>M the reverse |
| Link | 0 to 100 % | 100 | How far both channels move together |
| Input, In Pan, Out Pan | ±30 dB, pan | 0, center | |

## Sidechain

| Control | Range | Default | |
|---|---|---|---|
| Trigger | Internal, External, MIDI, Host Sync | Internal | What opens the gate |
| Level | ±36 dB | 0 | Of the trigger |
| Listen | on/off | off | Hear the trigger |
| Division, Shape | 1/1 to 1/32, dotted, triplets; Square, Triangle, Sine, Sawtooth | 1/8, Square | Host sync |
| Speed, Length | 50 to 200 %, 1 to 100 % | 100, 50 | Host sync |
| 6 bands | 20 Hz to 20 kHz, ±15 dB, Q 0.1 to 10 | | 11 shapes, 6 to 96 dB/oct, on stereo, L, R, M or S |

## Below and above

| Control | |
|---|---|
| OS | Oversampling 1x to 32x. Adds latency |
| Max LA | Reserves a fixed latency, so that moving Lookahead never changes it |
| Meter | Range of the display: 9, 18, 36, 60 or 90 dB |
| Bypass | Without a click and at the same latency |
| Delta | Only what the gate removes |

Presets leave Bypass, Delta, Listen, External, OS, Max LA, Mini and Meter as they are.
