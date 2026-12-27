# How the gate works

## Level

`LevelDetector` takes the highest peak of the last few milliseconds and then lets the level fall. The window is longer than half a period of a low note, so that the level does not follow single waves: that would make the gate rattle and distort bass. The styles set the window (6 to 15 ms) and the fall (3 to 18 ms).

## Open and closed

The gate opens when the level reaches the threshold. It starts to close when the level is below the threshold minus the hysteresis for as long as the hold time. In between it stays as it was.

Closed, the gain follows the ratio:

    gain = -min (range, (ratio - 1) × (threshold - level))

The knee rounds the corner below the threshold. At a range of 100 dB the gate mutes. At a ratio of 100:1 it is a switch.

**Upward** boosts what is above the point where it closes, by (1 - 1/ratio) dB per dB, at most 12 dB and never past 0 dBFS. **Ducking** turns down what is above that point.

## Movement

- **Attack** is linear in gain. In dB most of the way up from silence cannot be heard, and the gate would seem late.
- **Release** is an even fade in dB over the range, or, in Classic and Upward, fast at first and then slower.
- Clean, Vocal, Guitar, Upward and Ducking round the corners of the movement, so that it does not click.
- Clean, Classic, Vocal, Guitar and Upward open more slowly when the level only just reaches the threshold. Vocal does so the most, which is what makes breaths rise gently.

Lookahead delays the sound but not the trigger, so that the gate is open before the hit. The host makes up for the delay.

## Auto threshold

It scales the trigger so that the loud parts of the track reach -6 dB, which is the same as moving the threshold. It rises within 50 ms and falls over 6 seconds. More than 15 dB below the loud parts it counts as a pause: then it sinks by only 0.3 dB per second, so the bleed does not open the gate in a normal pause.

Set the threshold as a distance: -20 opens for whatever comes within 14 dB of the loud hits.

## Triggers

MIDI notes hold the gate open. Host sync pulses are a level between silence and full scale, so threshold, attack, hold and release still shape them. While the song is stopped, the gate stays open (Ducking: does nothing). Both skip the sidechain EQ.

## Stereo

The detectors run on left and right, or mid and side. Stereo link moves each level toward the louder of the two; at 100 % both share one gate and the image stands still.

## Latency

Lookahead (or the fixed amount chosen under Max LA) plus the oversampling filters. A change during playback fades out, waits until the new path has filled, and fades in.
