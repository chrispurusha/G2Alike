# Patch A/B log - the engine against the G2, patch by patch

Every patch that has been played on the engine and on the G2 side by side, by ear or by capture, with what was
heard, what was found and where it stands. One row per patch and date; a re-test gets a new row. The method for a
capture is `validation-sessions.md`; a module's own validation belongs in `engine-module-status.md`, not here.

| State | meaning |
|---|---|
| **Matches** | heard or measured alike after the fixes listed |
| **Fixed** | a difference found and fixed; not yet re-heard by CT |
| **Open** | a difference confirmed and not yet explained |
| **Reported** | heard by CT, not yet measured |

Files are the G2 Backups copies CT plays (iCloud `Patches/G2/G2 Backups`) unless noted - they can differ from
the factory bank (AdditiveG2's first variation sends to Bus 1/2 in the backup, Out 1/2 in the factory file).

## 2026-12-23

49 patches (9 stage, 40 factory), one held C4 and its release, against the reference model of the whole instrument
rather than a G2: three random starts a side, octave bands, and a difference counted only beyond what the starts
themselves move. 31 lie within that; the rest are below. Not a G2 in the room - `to-test.md` has what to hear.

| Patch | CT heard | Found | State |
|---|---|---|---|
| Basslines FM4 | engine not as bright | its synced oscillators restarted at the wrong point of the wave, 2-11 dB out in several bands; now within 0.1 dB while held (reference §6.6) | Fixed |
| DXBass FM4, OctaveOrgan FM4, FMLead FM4, G2Talk NL3 | - | the same Sync fault, smaller | Fixed |
| Select120 DZ | - | its bit-crushed drums were 6-16 dB out through ADConv, DAConv and WaveWrap: a silent OscPerc rests just below zero (§40.4) | Fixed |
| Moody, PadMaschine, ElectropopEFX, SpaceThePlace, Welcome, OctaveOrgan, NordicLight | - | what is left is a free-running LFO, chorus or phaser at another point of its cycle: with it removed they agree, mostly within 0.5 dB | Matches |
| 2001 Bell DX | - | every operator and pair within 0.1 dB; the detuned ones beat from random starts | Matches |
| S4 pattern seq | - | 18 dB quieter at ten voices: it sounds without the keyboard, on every assigned voice on the instrument and on one in the engine; and its OscPercs struck twice too hard, which hid 2-3 dB of it (at one voice it was too loud, not equal as first written). Both followed now: within 1 dB in most bands, +2.9 in one. Voice counts and the level per voice measured on a G2 | Fixed (notes §238, reference §40.1) |
| distant activity | - | a drone on every voice at rest, 7.9 dB quieter with one. Its notes come from sample-and-holds on free-running LFOs, so two renders hold different notes; with them disconnected it agrees within 0.3 dB | Matches |
| For Ripley, night sky textur | - | 9 dB quiet and dull: their up-rated Glides ran at a quarter of the speed (reference §36.3); now within 0.1 dB, compared with the 2-Out sent to Out 1/2 | Fixed |
| Alien | - | within about 1 dB, compared the same way. The reference model does not carry Bus 1/2, which all three play through. On a G2 (below) level within 0.1 dB | Matches |

The same day on a G2 (outputs 1/2 into desk inputs 5/6, that input's low shelf put on the engine's side, the offset set by 2001
Bell DX), whole patches with their FX, engine less G2: For Ripley -0.3 dB (-6.1 before §36.3), night sky textur -0.4 (-6.2), Alien
0.0, S4 pattern seq -0.1, waveform 0.99 alike once lined up at the G2's own 157 BPM. Single notes only: the G2's virtual key plays
one note at a time, so chords are not compared. Voices assigned as the engine has them on all five (22, 8, 8, 23, 24). S4's hits
are sharper here (+4.6 dB in the 4 kHz octave): the G2's DSPs each hand their voices on 3 samples after the last (24 voices over
0.22 ms). Left alone on purpose (CT).


## 2026-10-16

Measured with a single held note through the virtual key (velocity 127) in slot B, the G2 captured on the
Fireface and the engine rendered with RENDERWAV; held-tone balance in octave bands and the tail after release,
both relative to the held level, so no rig calibration enters.

| Patch | Heard (CT) | Found | State |
|---|---|---|---|
| Bassic FM4 | crackle at note start (plug-in) | a velocity morph on a mixer inside a feedback loop dropped the loop's leg in the morphed copy (notes §192, `build_module_node()`); fixed | Fixed |
| Bassic FM4 | more reverb on the engine | Reverb Dry/Wet law squared where the G2 cubes it (reference §20.5): tail 10-11 dB too high at Dry/Wet 24; now within 2 dB | Fixed |
| BassVaria NL3 | more reverb on the engine | same cause (Dry/Wet 21); tail now within 0.6 dB. Held tone 5-7 dB low above 1 kHz on the engine - not looked into | Fixed / Open |
| BriteTine | possibly more reverb on the engine | same cause (Dry/Wet 45); tail now within 2.3 dB | Fixed |
| BigSweepPad1 | more reverb and more detune/chorus on the G2 | the take was silent on BOTH (note 60, virtual key, slot B): the setup that makes it sound is not yet known | Reported |
| Backtalk DX | an extra higher tone on every note after the first | idle voices struck from 0 where the G2's rest at L4 (reference §14.2a); on the G2 three notes match within 0.7 dB; fixed | Fixed |
| AdditiveG2 | a tone missing on the engine | the backup's variation 1 sends its 2-Out to Bus 1/2 (silent alone on the engine); variation 2 plays all three oscillator groups offline. Not yet captured | Reported |
| basic sequence | a tone missing on variation 3 with the sequencers stopped | not yet measured (the backdoor has no variation command) | Reported |
| Basslines FM4 | engine not as bright | held balance within 2 dB to 1 kHz at velocity 127 (above that the G2 is at the capture's floor). The G2's release has a second, quieter stage (~0.7 s) the engine lacks. Velocity below 127 not tested | Open |

## 2026-10-16 (later) - variations, and the open items

The backdoor now selects a variation (DEVVARIATION). CT's backups of AdditiveG2 and BigSweepPad1 send their 2-Out
to Bus 1/2 on VARIATION 1, so they are silent there on the G2 and on the engine alike; variations 2-8 go to
Out 1/2.

| Patch | Heard (CT) | Found | State |
|---|---|---|---|
| AdditiveG2 (var 2) | a tone missing on the engine | the sync master is in Freq mode with Kbt on; the engine treated Freq as absolute and played it at 329.6 Hz on every key - the G2 tracks the key (reference §6.1a). Now within 1.4 dB in every octave band | Fixed |
| BigSweepPad1 (var 2) | more reverb and detune on the G2 | held tone within 2 dB per octave except 125 Hz (+7 dB, a small component); tail 1-5 dB HIGHER on the engine. Not yet explained | Open |
| basic sequence (var 3, clock off) | a tone missing on the engine | held level and balance agree; after release the G2 rings on at -30 to -58 dB for most of a second, the engine is silent within 0.1 s | Open |
| Basslines FM4 | engine not as bright | held balance within 2 dB; the G2's tail after release is the same kind as basic sequence's. Ruled out by test patches on the G2: the main envelope's release (its own Shape and times), the voice Chorus, polyphony, the delay (cable removed - the tail stays), the bypassed reverb. Take-to-take spread of the tail is large (5-10 dB) | Open |
| BassVaria NL3 | - | the "5-7 dB low above 1 kHz" of the first take is at the capture's noise floor - not a finding | Withdrawn |

## 2026-12-22 - patches stored in the G2, by capture

Notes 48, 60 and 72 at velocity 127, held 1 s, slot B, the G2 on the QU-24 (inputs 5/6, low-shelf corrected), the
engine rendered after a 3 s run-in. Engine less G2 is 14.15 dB on a plain OscB. The G2's master clock was stopped.

| Patch | Heard (CT) | Found | State |
|---|---|---|---|
| Select120_DZ | - | 4-17 dB low in the treble: 12 sequencers, the engine ran 8. Now 16 (§58): 2-8 kHz within about 2.3 dB | Fixed |
| my drum seq3soft | - | silent: its reverb returns to the Voice area on a bus (notes §222a), and its main Out was past the four-Out limit (notes §22). Now within 0.1 dB in level | Fixed |
| my drum seq | - | silent: the same two faults, and the note it sends as it loads was missing: a Toggled ClkDiv rests high with the clock stopped (reference §38.4). Now within 3 dB in level, near the G2's own spread between takes | Fixed |
| dumb blips | - | variation 1 within 0.3 dB. Its fifth Out was dropped (notes §22). Variation 3 differs from load to load on both, by the free phases of four oscillators | Matches |
| Arpeggiaperc, FlamChimes1 | - | mostly within 2 dB, inside the G2's own spread between takes | Matches |
| Feng Shui, RedSky, No matter_DZ, Strings & Pads NL, VintageOrgan2 | - | three takes each: no further apart than the G2's own takes | Matches |
| Transporter, Koto, Lead a la Wheel, Sasquatch | - | large differences in some bands in a single take; not repeated | Open |
| FM Basses | - | silent on the engine: Operators without a DXRouter were not played (reference §14.7). Now within 0.3 dB in level at three keys | Fixed |
| FM-LandScapes | - | silent for the same reason; then its Pitch and Freq jacks (§14.6), a full-Shape pulse (§6.3b) and an oscillator past 48 kHz (§6.4a). With its slow LFOs unplugged each of the two voices they sweep matches the G2; as written 8 kHz read 3-8 dB low: an oscillator above 24 kHz leaves a click each cycle (§6.3c), and the Pitch inputs stop at 64 semitones (§6.4b). Now 1-8 kHz within 0.3 dB; the lowest bands vary by up to 10 dB between the G2's own notes | Fixed |
| Robotico | - | its Operator, gated from a sequencer, plays (§14.7): level within 1.1 dB, bands mostly inside the G2's spread between takes | Fixed |
| Mixturtrautonium | - | level within 1.6 dB, but 2-9 dB brighter above 500 Hz at keys 48 and 60, and the G2 varied from note to note where the engine did not: an idle voice rests at its own last note (§14.2a). Now 500 Hz-8 kHz within 2 dB over five notes | Fixed |
| organ 4 my drum, economic choir, Addi-bells, prophet 5(defaul, Devine moods, DreamPad DLX, Basics NL2, EavyLeads NL2, TiluLead, mulch control, PitchPlay | - | silent on the engine and on the G2 at note 60, on the stored variation | Matches |
