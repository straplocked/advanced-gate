# Presets

45 factory presets. Most use Auto Threshold, so they fit the level of your track at once. If a preset opens too often, raise the threshold; if it cuts off quiet notes, lower it.

Presets whose hint says "Set the trigger to External" need a sidechain input chosen in the host. A preset never switches the trigger to External by itself.

## Drums

| Preset | |
|---|---|
| **Kick Tight** | Only the kick, no bleed. The trigger hears the low end alone. Longer Release for more ring. |
| **Kick Natural** | Turns the bleed between kicks down by 18 dB instead of muting it. |
| **Snare Clean** | Keeps the hi-hat out of the snare: the trigger hears the body of the drum only. |
| **Snare Ghost Notes** | Gentle, so that quiet notes stay. Turns the bleed down by 10 dB. |
| **Snare 80s** | Put it on a snare with a big reverb: a full tail that stops dead. |
| **Tom Ring Out** | Opens on the hit and lets the tom sing before it closes. |
| **Tom Short** | Dry, short toms for busy fills. |
| **Hi-Hat Bleed** | On the hi-hat mic: opens for the cymbal, not for kick and snare. |
| **Overheads Calm** | A little less room between the hits. |
| **Room Mics Pump** | Set the trigger to External and send it the snare: the room opens with every hit. |
| **E-Drums Cross-Talk** | Removes the faint double hits and noise of electronic drums. |
| **Loop Tighten** | Shortens the tails in a drum loop. |
| **Loop Chop** | Only the peaks of a loop stay: instant stutter. |

## Vocals

| Preset | |
|---|---|
| **Vocal Gentle** | Headphone bleed and room noise fade between the lines. You should not hear it work. |
| **Vocal Tight** | Silence between the lines, for a dense mix. |
| **Vocal Breaths Down** | Breaths get quieter, words stay. Raise the threshold until the breaths drop. |
| **Vocal Booth Noise** | For a quiet booth: only computer hum and hiss go. |
| **Scream Tight** | Fast and firm for loud vocals with a lot of gain. |
| **Reverb Tail Cut** | On a reverb return: the tail ends when the singer stops. |

## Talk & Comedy

| Preset | |
|---|---|
| **Talk Mic** | One person, one mic. Keeps the pauses quiet without cutting words off. |
| **Several Mics** | Put it on every mic of a group: whoever talks is open, the others drop by 12 dB. |
| **Punchline Room** | Slow and shallow, so that laughter and timing stay alive. |
| **Phone Recording** | Heavy hiss and traffic: a deeper cut in the pauses. |

## Guitars

| Preset | |
|---|---|
| **Guitar Amp Hum** | Follows the note as it dies away, then the hum is gone. |
| **Metal Rhythm** | Stops with the palm mute. Before the amp plug-in works best. |
| **Before the Amp Plug-in** | On the clean DI, so that the distortion has no noise to raise. |
| **Clean Guitar Sustain** | Long notes ring out untouched, only the noise under them goes. |
| **Acoustic Room** | A little less room and handling noise. |

## Bass

| Preset | |
|---|---|
| **Bass Quiet Rests** | String noise and hum disappear in the rests. |
| **Bass Locks to Kick** | Set the trigger to External and send it the kick: the bass sounds only with it. |

## Synths

| Preset | |
|---|---|
| **Synth Noise Floor** | Takes the hiss of an analog synth out of the pauses. |
| **Synth Follows Drums** | Set the trigger to External and send it the hi-hat or a loop: a pad starts to play the groove. |
| **Synth Played by MIDI** | Send notes to the gate: the sound is there only while a key is held. |

## Rhythm

| Preset | |
|---|---|
| **Trance Gate 1/16** | Chops a pad into sixteenths while the song plays. Length on the Sidechain tab sets how short. |
| **Trance Gate 1/8** | Eighths with a soft edge. |
| **Dotted Groove** | Dotted eighths against the beat. Mix brings the straight sound back. |
| **Triplet Pulse** | Eighth triplets for a rolling feel. |
| **Soft Tremolo** | A slow swell in time with the song, for organs and keys. |

## Ducking

| Preset | |
|---|---|
| **Duck Under Voice** | On the music: set the trigger to External and send it the voice. Range is how far it drops. |
| **Duck Under Kick** | On the bass: set the trigger to External and send it the kick. |
| **Pump on the Beat** | The track breathes on every beat without a sidechain. |
| **Talkback Mute** | On the monitors: set the trigger to External and send it the talkback mic. |

## Upward

| Preset | |
|---|---|
| **Drum Punch Up** | Makes the hits louder and leaves the rest alone. Range is the most it adds. |
| **Bring Back Dynamics** | For flat, over-compressed recordings: loud moments rise by up to 3 dB. |
| **Snare Pop** | Lifts only the backbeat in a drum bus. |

## Your own

Save, rename, delete, export and import from the menu next to the preset name. An export is one JSON file; drop it on the preset browser to import it. Import never overwrites a preset and never changes the sound that is playing.

## Code

Add a factory preset to `source/presets/FactoryPresets.cpp`. `PresetSoundTests` then plays it the kind of track it is made for, chosen by category or name, and checks that it opens for the sound and turns down the rest. The shared preset code is `pfs::PresetLibrary` in `libs/pfs-core`.
