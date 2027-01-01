/*
 * The G2Alike application.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// Notes: Docs/code-notes/tips.c.md

#ifdef __cplusplus
extern "C" {
#endif

#include <math.h>
#include "sysIncludes.h"
#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "geometry.h"
#include "globalVars.h"
#include "utils.h"
#include "utilsGraphics.h"
#include "controlHelp.h"
#include "tooltip.h"
#include "inputState.h"
#include "contextMenu.h"
#include "mouseHandle.h"
#include "moduleResourcesAccess.h"
#include "splitView.h"
#include "palette.h"
#include "misc.h"
#include "tips.h"

#define TIP_MAX         (480)
#define TIP_NAME_MAX    (96)

typedef struct {
    const char * module;
    const char * about;
} tModuleAbout;

typedef struct {
    const char * module;
    const char * key;
    const char * name;    // NULL the face's own; a # is the number of this row's controls it is
    const char * help;    // NULL none
} tModuleTip;

// *INDENT-OFF*
// What each module is for, by its type's name; the palette's tiles and a module's name on the canvas show it
static const tModuleAbout kAbout[] = {
    {"2-Out", "Sends a pair of signals out of the patch: to the outputs, to the FX Area, or to a bus other slots can pick up."},
    {"4-Out", "Sends four signals out of the patch at once: to the four outputs, to the FX Area or to the buses."},
    {"2-In", "Brings a pair of signals into the patch, from the audio inputs or from a bus."},
    {"4-In", "Brings all four audio inputs, or all four buses, into the patch."},
    {"Fx-In", "Brings what the Voice Area sends to FX into the FX Area, with every voice already mixed together."},
    {"Keyboard", "What is played: the pitch, the gate and the velocities of this voice's note, as signals to patch."},
    {"MonoKey", "Follows one key at a time for every voice alike: the last, the lowest or the highest held. For a bass or lead under chords."},
    {"Device", "The wheels, pedals, stick and aftertouch as signals to patch anywhere."},
    {"Status", "Tells the patch about itself: whether it is active, when the variation changes, and which voice this is."},
    {"NoteDet", "Watches for one particular key, and gives its gate and velocities whatever else is played."},
    {"Name", "A label to put on the canvas. It makes no sound and takes no cables."},

    {"OscA", "A plain oscillator: sine, triangle, saw and three fixed pulses. Light on the instrument's power."},
    {"OscB", "The all-round oscillator: five waves, shape modulation, FM and sync."},
    {"OscC", "An oscillator of fixed waves with FM and sync."},
    {"OscD", "The simplest oscillator: a wave and a pitch."},
    {"OscPM", "A sine or triangle whose phase can be modulated, for clean FM tones that stay in tune."},
    {"OscShpA", "An oscillator whose waves bend with Shape, from a plain sine towards brighter and stranger forms, with FM and sync."},
    {"OscShpB", "An oscillator whose eight waves each bend with Shape, with FM and sync."},
    {"OscDual", "A pulse, a saw and a sub oscillator in one, each with its level, for thick analogue-style sounds."},
    {"OscNoise", "Noise narrowed round a pitch: from a whistling, breathy tone that can be played to broad noise."},
    {"Noise", "A steady hiss, from white down to a duller, darker colour."},
    {"MetNoise", "Metallic noise made of clashing tones, for hi-hats and cymbals."},
    {"OscPerc", "A struck sine that dies away by itself: tuned drums, blocks and bells from a single trigger."},
    {"DrumSynth", "A whole drum voice: two falling tones, filtered noise and a click, struck by one trigger."},
    {"OscString", "A plucked or blown string: the sound fed in rings round a tuned loop and dies away."},
    {"Operator", "One FM operator with its own envelope and key scaling. Six of them with a DX Router make a classic FM voice."},
    {"DXRouter", "Wires six Operators together by one of 32 algorithms: which ones are heard and which modulate the others."},
    {"Driver", "The reed, bow or lips of a modelled instrument. It drives a Resonator and listens to what comes back."},
    {"Resonator", "The body of a modelled instrument: a string or a tube that rings at the played pitch when something drives it."},
    {"OscMaster", "Makes no sound: it gives out one pitch for several oscillators to follow together."},

    {"RandomA", "A random signal at its own speed, stepped or gliding, in place of an LFO."},
    {"RandomB", "A random signal whose speed can be modulated and can follow the keyboard, and whose steps can be any size."},
    {"RndClkA", "Gives a new random value with each clock pulse."},
    {"RndClkB", "Gives a new random value with each clock pulse, with the size of the jumps open to modulation and two kinds of randomness."},
    {"RndTrig", "Lets each clock pulse through or drops it at random, for rhythms that are never quite the same."},
    {"RndPattern", "A random pattern that repeats: the same settings always give the same pattern, of 1 to 16 steps."},

    {"FltLP", "A plain low-pass filter without resonance: takes the highs away, from gently to very steeply."},
    {"FltHP", "A plain high-pass filter without resonance: takes the lows away, from gently to very steeply."},
    {"FltNord", "The full filter: low-pass, band-pass, high-pass or band-reject, with resonance, FM and modulation of everything."},
    {"FltClassic", "A ladder low-pass filter like those of the old analogue synths. It whistles by itself when Res is near the top."},
    {"FltMulti", "One filter with low-pass, band-pass and high-pass outputs at the same time."},
    {"FltPhase", "Cuts a row of notches or peaks into the sound, as a phaser does, with the sweep left to you."},
    {"FltComb", "A tuned comb filter: a very short echo that rings at a pitch. Hollow, metallic or string-like."},
    {"FltStatic", "A filter that stays where it is set: nothing can modulate it, and it takes little power."},
    {"FltVoice", "Makes the sound speak: three vowels to move between."},
    {"WahWah", "A wah pedal's filter: one resonant peak that sweeps up and down."},
    {"Vocoder", "Prints the tone of one sound on another in 16 bands: a voice at Ctrl makes a synth speak."},
    {"Eq2Band", "Two tone controls: more or less bass, more or less treble."},
    {"Eq3band", "Three tone controls: bass, a movable middle, and treble."},
    {"EqPeak", "One bell-shaped boost or cut, placed and widened at will."},

    {"DlySingleA", "A plain delay: what goes in comes out later."},
    {"DlySingleB", "A plain delay whose time can be modulated. Slow movement gives vibrato, chorus and flanging."},
    {"DelayDual", "One delay line listened to in two places, each with its own time and modulation."},
    {"DelayQuad", "One delay line listened to in four places, each with its own time and modulation."},
    {"DelayA", "An echo with feedback and a tone control for the repeats."},
    {"DelayB", "An echo whose repeats pass a low-pass and a high-pass filter, with feedback and mix open to modulation."},
    {"DlyStereo", "A stereo echo with a time for each side, and feedback that can cross from side to side."},
    {"DlyClock", "Holds a signal back by a number of clock pulses instead of a time."},
    {"DlyEight", "One delay line with eight outputs, evenly spaced along its time."},
    {"DlyShiftReg", "Takes a value in with each clock pulse and passes it along eight outputs, one place per pulse."},

    {"Constant", "A steady value, set by hand. Assign it to a knob or a morph to reach several places at once."},
    {"ConstSwM", "A steady value that is there only while its button is held."},
    {"ConstSwT", "A steady value with a button to switch it on and off."},
    {"CompLev", "Says whether a signal is at or above a set level: turns a moving signal into a gate."},
    {"CompSig", "Says whether one signal is at or above another."},
    {"LevAdd", "Adds a set amount to a signal, to shift it up or down."},
    {"LevAmp", "Makes a signal larger or smaller."},
    {"LevConv", "Refits a signal from one range to another: both ways round zero, above it only, below it only, or upside down."},
    {"LevMod", "Moves one signal's level with another, from clean through amplitude modulation to ring modulation."},
    {"LevMult", "Multiplies two signals. Two sounds give ring modulation; a sound and an envelope make an amplifier."},
    {"MinMax", "Compares two signals and gives the lower at one output and the higher at the other."},
    {"ModAmt", "Lets one signal set how much of another gets through: vibrato by the wheel, for example."},
    {"NoiseGate", "Shuts off quiet passages and opens for loud ones, to keep hiss and spill out."},
    {"EnvFollow", "Turns the loudness of a sound into a control signal."},
    {"Red2Blue", "Takes an audio signal into the control world. Movement too fast for a control signal is lost."},
    {"Blue2Red", "Smooths a control signal into an audio one, so that its steps are not heard."},

    {"SwOnOffM", "Lets a signal through only while its button is held."},
    {"SwOnOffT", "A switch that lets a signal through or stops it."},
    {"Sw2-1", "Chooses one of two inputs with its buttons."},
    {"Sw2-1M", "Passes input 1, and input 2 only while its button is held."},
    {"Sw4-1", "Chooses one of four inputs with its buttons."},
    {"Sw8-1", "Chooses one of eight inputs with its buttons."},
    {"Sw1-2", "Sends its input to one of two outputs."},
    {"Sw1-2M", "Sends its input to output 1, and to output 2 only while its button is held."},
    {"Sw1-4", "Sends its input to one of four outputs."},
    {"Sw1-8", "Sends its input to one of eight outputs."},
    {"ValSw2-1", "Swaps to its second input when a control signal is exactly at a chosen value."},
    {"ValSw1-2", "Sends its input to one output when a control signal is exactly at a chosen value, and to the other when it is not."},
    {"Mux8-1", "Chooses one of eight inputs by a control signal, a new one every 4 units."},
    {"Mux1-8", "Sends its input to one of eight outputs by a control signal, a new one every 4 units."},
    {"Mux8-1X", "Moves through eight inputs by a control signal, crossfading from each to the next."},
    {"SandH", "Takes a sample of its input each time Ctrl goes high and holds it until the next."},
    {"T&H", "Follows its input while Ctrl is high and holds the last value while it is low."},
    {"WindSw", "Lets its input through while a control signal is within a range."},

    {"SeqEvent", "A 16-step sequencer with two rows of on/off events: rhythms and gates."},
    {"SeqVal", "A 16-step sequencer with a row of values and a row of events, for filters, levels or anything else."},
    {"SeqLev", "A 16-step sequencer with a row of levels and a row of events."},
    {"SeqNote", "A 16-step sequencer whose steps are notes, with a row of events for the gate. It can record what is played."},
    {"SeqCtr", "Sixteen values and events chosen by a control signal instead of a clock: an LFO or the keyboard sweeps through them."},

    {"NoteQuant", "Snaps a moving signal to even steps of so many semitones."},
    {"KeyQuant", "Snaps a moving signal to the keys lit on its keyboard: anything becomes a tune in that scale."},
    {"PartQuant", "Snaps a moving signal to the pitches of the harmonic series."},
    {"NoteScaler", "Scales a pitch signal to an exact number of semitones or octaves."},
    {"Glide", "Makes a stepped signal slide from value to value, as portamento does."},
    {"PitchTrack", "Listens to a sound and gives its pitch, a gate while it sounds, and a square wave following it."},
    {"ZeroCnt", "Measures a sound's pitch by how often it crosses zero. Quick, and best with simple waves."},
    {"LevScaler", "Changes level across the keyboard: louder or softer to the left and right of a chosen key."},

    {"LfoA", "A slow oscillator for movement: six waves, with its speed open to modulation."},
    {"LfoB", "A slow oscillator whose phase can be set, reset and modulated, with a sync output."},
    {"LfoC", "The simplest slow oscillator: a wave and a speed."},
    {"LfoShpA", "A slow oscillator whose waves bend with Shape, and whose phase, direction and speed can all be modulated."},
    {"ClkGen", "The patch's clock: pulses at a tempo of its own or at the master clock's, with swing."},

    {"EnvADSR", "The usual envelope: attack, decay, sustain and release, with an amplifier built in."},
    {"EnvAHD", "Rises, holds and falls by itself from a trigger. Good for drums and plucks."},
    {"EnvADR", "Rises and falls, either by itself or holding while the key is down. Its End output can start the next one."},
    {"EnvADDSR", "An ADSR with a second decay, for a quick fall and then a slow one."},
    {"EnvH", "Opens fully for a set time and shuts: a pulse with a length."},
    {"EnvD", "Jumps to full and dies away: the shortest way to a percussive sound."},
    {"EnvMulti", "An envelope of four times and four levels, for shapes an ADSR cannot draw."},
    {"ModAHD", "An attack, hold, decay envelope whose three times can each be modulated, by velocity for one."},
    {"ModADSR", "An ADSR whose four settings can each be modulated."},

    {"Compress", "Evens out loud and soft in stereo, and can duck to another sound."},
    {"Digitizer", "Roughens a sound as an early sampler would, with fewer bits and a lower sample rate."},
    {"FreqShift", "Moves every frequency by the same number of hertz, so harmonics no longer line up: from slow phasing to clangour."},
    {"Flanger", "Mixes the sound with a copy moving closer and further behind, for a jet-like sweep."},
    {"StChorus", "Thickens a sound and spreads it in stereo."},
    {"Phaser", "Sweeps notches through the sound for a soft, swirling movement."},
    {"PShift", "Moves a sound up or down in pitch without changing its speed."},
    {"Reverb", "Puts the sound in a room, from small to hall."},
    {"Scratch", "Plays the incoming sound faster, slower or backwards in short pieces, as a hand on a record would."},

    {"Saturate", "Rounds and thickens a sound as it gets louder. Warm rather than harsh."},
    {"Clip", "Cuts the tops off a sound at a set level. Hard and buzzy."},
    {"Overdrive", "Drives a sound into distortion, from soft to heavy."},
    {"ShpExp", "Bends a sound by a power curve: quiet parts shrink and peaks stay, which adds harmonics."},
    {"WaveWrap", "Folds the peaks of a sound back on themselves. Modulated, it gives bright, moving tones from a plain wave."},
    {"ShpStatic", "Bends a sound by one of four fixed curves."},
    {"Rect", "Removes or flips half of the wave. Flipping it makes a sound an octave brighter."},

    {"Mix1-1A", "One level control with an on/off button, and an input to chain another mixer into."},
    {"Mix1-1S", "One stereo level control with an on/off button, and inputs to chain another mixer into."},
    {"Mix2-1A", "Mixes two signals, each with a level and an on/off button."},
    {"Mix4-1A", "Adds four signals together at full level."},
    {"Mix4-1B", "Mixes four signals, each with its level."},
    {"Mix4-1C", "Mixes four signals, each with a level and an on/off button."},
    {"Mix4-1S", "Mixes four stereo signals, each with a level and an on/off button."},
    {"Mix2-1B", "Mixes two signals, either of which can be turned upside down."},
    {"Mix8-1A", "Adds eight signals together at full level."},
    {"Mix8-1B", "Mixes eight signals, each with its level."},
    {"MixFader", "Mixes eight signals with faders and on/off buttons."},
    {"MixStereo", "Mixes six signals into stereo, each with a level and a place from left to right."},
    {"Fade1-2", "Sends one signal towards either of two outputs, and to neither in the middle."},
    {"Fade2-1", "Brings in either of two signals, and neither in the middle."},
    {"X-Fade", "Crossfades from one signal to another."},
    {"Pan", "Places a signal between left and right."},

    {"Invert", "Two inverters: each gives high for low and low for high."},
    {"Pulse", "Turns the edge of a gate into a pulse of a set length."},
    {"Delay", "Holds back a gate or a pulse by a set time."},
    {"Gate", "Two logic gates: each combines two on/off signals into one."},
    {"FlipFlop", "Remembers one on/off state: a clock pulse makes it take a new one or change over."},
    {"ClkDiv", "Lets only every so many clock pulses through, for slower rhythms from one clock."},
    {"8Counter", "Steps through eight outputs, one per clock pulse."},
    {"BinCounter", "Counts clock pulses and gives the count as eight on/off signals, each half as fast as the last."},
    {"ADConv", "Turns a level into eight on/off signals, as a binary number."},
    {"DAConv", "Turns eight on/off signals, as a binary number, into a level."},

    {"CtrlSend", "Sends a MIDI controller from the patch, to another instrument or to another slot."},
    {"PCSend", "Sends a MIDI program change from the patch."},
    {"NoteSend", "Plays MIDI notes from the patch, on another instrument or another slot."},
    {"CtrlRcv", "Brings a MIDI controller into the patch as a signal."},
    {"NoteRcv", "Watches for one MIDI note on a channel, and gives its gate and velocities."},
    {"NoteZone", "Passes the notes of a range of keys on to another channel or slot, moved up or down if wanted."},
    {"Automate", "A value that sends its MIDI controller when moved and moves when that controller arrives."},
    {"Sampler", "Plays a sample from a file, with its pitch and its speed set apart, or broken into a cloud of grains. Only G2Alike's own sound engine plays it: the G2 has no such module."},
};

#define ENVS        "Env*|ModAHD|ModADSR"
#define LFOS        "Lfo*|RandomA|RandomB"
#define RNDS        "RndClkA|RndClkB|RndTrig|RndPattern"
#define SEQS        "SeqEvent|SeqVal|SeqLev|SeqNote|SeqCtr"
#define SHAPERS     "Saturate|Clip|Overdrive|ShpExp|WaveWrap"
#define LOGIC_TIMED "Pulse|Delay"

// notes §2: the first row that fits is used. A parameter goes by its number (p0), the label on the face or its
// role in moduleResources.h; `name` stands in where the face has no label
static const tModuleTip kParams[] = {
    // in and out
    {"2-Out", "p0", NULL, "Where the pair goes: an output pair, the FX Area, or a bus. Outs 5 and up are G2Alike's own, and the G2 has none."},
    {"4-Out", "p0", NULL, "Where the four go: the outputs, the FX Area or the buses."},
    {"2-In|4-In|Fx-In", "p0", NULL, "Where the signals come from."},
    {"2-Out|4-Out|2-In|4-In|Fx-In", "p1", "On/Off", "Off silences these signals."},
    {"2-Out|4-Out", "Pad", NULL, "+6dB makes what goes out twice as large. 0dB leaves it as it is."},
    {"2-In|4-In|Fx-In", "Pad", NULL, "Makes what comes in larger or smaller. Loud sources can be turned down here before they clip."},
    {"MonoKey", "p0", "Priority", "Which key wins when several are held: the last one played, the lowest or the highest."},
    {"NoteDet", "Note", NULL, "The key to watch for."},

    // oscillators
    {"OscMaster", "p0", NULL, "The pitch given out, in the units its menu shows: semitones, hertz, or a multiple or partial of the played note."},
    {"OscMaster", "Pitch M", NULL, "How far the input beside it moves the pitch."},
    {"Resonator", "p0", NULL, "The pitch the string or tube rings at, in the units its menu shows."},
    {"Osc*", "p0", NULL, "The pitch, in the units its menu shows: semitones, hertz, or a multiple or partial of the played note."},
    {"Osc*|Resonator", "Cent", NULL, "Tunes it by up to half a semitone either way. Slightly apart from another oscillator, the two beat slowly."},
    {"Osc*", "KBT", "Keyboard", "On, the pitch follows the keys. Off, it stays put whatever is played."},
    {"Resonator", "p2", "Keyboard", "On, the pitch follows the keys. Off, it stays put whatever is played."},
    {"Osc*", "TuneMode", "Tuning", "How the pitch is set and shown: in semitones, in hertz, as a multiple of the played note, or as one of its harmonics."},
    {"OscMaster", "p3", "Tuning", "How the pitch is set and shown: in semitones, in hertz, as a multiple of the played note, or as one of its harmonics."},
    {"Resonator", "p4", "Tuning", "How the pitch is set and shown: in semitones, in hertz, as a multiple of the played note, or as one of its harmonics."},
    {"OscPerc", "Decay", NULL, "How long it rings after each strike. Short is a tick or a block; long is a bell or a boomy drum."},
    {"OscPerc", "Click", NULL, "Adds brightness to the strike. At zero it is a soft thud."},
    {"OscPerc", "Punch", NULL, "Starts each strike an octave up for an instant, for a harder knock."},
    {"OscString", "Decay", NULL, "How long the string rings once it is excited."},
    {"OscString", "Damp", NULL, "How fast the high harmonics die compared with the low ones. More is duller, like a muted string."},
    {"OscDual", "SqrL", NULL, "The level of the pulse wave."},
    {"OscDual", "SawL", NULL, "The level of the saw wave."},
    {"OscDual", "SubL", NULL, "The level of the sub oscillator, which sounds below the others and adds weight."},
    {"OscDual", "PW", NULL, "How wide the pulse is. An even one is hollow; a narrow one is thin and nasal."},
    {"OscDual", "SqrM", NULL, "How far its input moves the pulse width."},
    {"OscDual", "SawM", NULL, "How far its input moves the saw's phase against the pulse."},
    {"OscDual", "Phase", NULL, "Where the saw stands against the pulse in each cycle. It changes the tone when both are heard."},
    {"OscDual", "Soft", NULL, "On rounds off the edges for a mellower tone."},
    {"OscNoise", "Width", NULL, "How wide the noise spreads round its pitch. Narrow whistles the note; wide is a breathy rush."},
    {"OscNoise", "WidthM", NULL, "How far its input moves Width."},
    {"Noise", "Colour", NULL, "From white, with all the highs, to a darker, rumbling noise."},
    {"MetNoise", "Colour", NULL, "Changes the mix of clashing tones."},
    {"MetNoise", "Freq", NULL, "Moves the whole cluster of tones up or down."},
    {"MetNoise", "Colour M", NULL, "How far its input moves Colour."},
    {"MetNoise", "Freq M", NULL, "How far its input moves Freq."},
    {"OscB", "Shape", NULL, "Bends the wave chosen: the pulse gets narrower and the twin saws move apart."},
    {"OscShpA|OscShpB", "Shape", NULL, "Bends the wave chosen, from its plain form at zero to its most extreme."},
    {"OscB", "ShpM", NULL, "How far its input moves Shape. A slow LFO there gives the shimmer of pulse width modulation."},
    {"OscShpA|OscShpB", "ShpCtrl", NULL, "How far its input moves Shape. A slow LFO there keeps the tone moving."},
    {"OscShpA", "Wave", NULL, "The waveform: the basic tone, which Shape then bends."},
    {"OscA|OscB", "Wave", NULL, "The waveform: the basic tone. Sine is pure, triangle soft, saw bright and full, pulse hollow."},
    {"Osc*", "FM", NULL, "How far its input bends the pitch at audio speed. A little adds edge; a lot turns to bells and noise."},
    {"Osc*", "PhM", NULL, "How far its input pushes the phase. More is brighter and more bell-like, and the pitch stays in tune."},
    {"Osc*", "FM Type", "FM type", "Lin moves the pitch by the same number of hertz on every key. Trk grows with the pitch, so the tone stays alike along the keyboard."},
    {"OscC", "p6", "FM type", "Lin moves the pitch by the same number of hertz on every key. Trk grows with the pitch, so the tone stays alike along the keyboard."},
    {"Osc*|Resonator", "Pitch", NULL, "How far its input moves the pitch. Small for vibrato; full for wide sweeps."},

    {"DrumSynth", "p0", "Master freq", "The pitch of the main tone, the body of the drum."},
    {"DrumSynth", "p1", "Slave ratio", "The pitch of the second tone as a multiple of the first."},
    {"DrumSynth", "p2", "Master decay", "How long the main tone rings."},
    {"DrumSynth", "p3", "Slave decay", "How long the second tone rings. Usually shorter than the main one."},
    {"DrumSynth", "p4", "Master level", "How loud the main tone is."},
    {"DrumSynth", "p5", "Slave level", "How loud the second tone is."},
    {"DrumSynth", "p6", "Noise filter freq", "Where the filter on the noise rests. Low is a rumble, high a hiss."},
    {"DrumSynth", "p7", "Noise filter res", "How sharply the noise filter rings. More gives the noise a pitch."},
    {"DrumSynth", "p8", "Noise filter sweep", "How far above its resting place the noise filter starts on each hit."},
    {"DrumSynth", "p9", "Noise decay", "How long the noise lasts, and how long its filter takes to fall."},
    {"DrumSynth", "p10", "Noise filter type", "Which part of the noise is heard: the lows, a band, or the highs."},
    {"DrumSynth", "p11", "Bend amount", "How far above their pitch the tones start on each hit. More is a zap or an electronic tom."},
    {"DrumSynth", "p12", "Bend decay", "How fast the tones fall to their pitch. Short is a punch, long is a swoop."},
    {"DrumSynth", "Click", NULL, "A sharp tick at the start of each hit."},
    {"DrumSynth", "Noise", NULL, "How loud the noise is: none for a kick, plenty for a snare or a hat."},

    {"Operator", "p0", NULL, "On, the pitch follows the Note input. Off, it stays put."},
    {"Operator", "Sync", NULL, "On, the wave starts from the same point with each gate, so every attack is alike."},
    {"Operator", "p2", "Tuning", "Ratio tunes it as a multiple of the played note. Fixed gives it a pitch in hertz that the keys do not change."},
    {"Operator", "Coarse", NULL, "The frequency in large steps. As a ratio, whole multiples of the note sound in tune; others ring like bells."},
    {"Operator", "Fine", NULL, "The frequency between the coarse steps."},
    {"Operator", "Detune", NULL, "Shifts it very slightly, so that it beats against the others."},
    {"Operator", "Vel", NULL, "How much harder playing raises its level. On a modulator that makes hard notes brighter."},
    {"Operator", "RateScale", NULL, "How much faster the envelope runs on higher keys, as on a piano."},
    {"Operator", "R1", NULL, "How fast the envelope goes to L1 when the gate opens. Higher is faster."},
    {"Operator", "R2", NULL, "How fast the envelope goes on from L1 to L2. Higher is faster."},
    {"Operator", "R3", NULL, "How fast the envelope goes on from L2 to L3. Higher is faster."},
    {"Operator", "R4", NULL, "How fast the envelope goes to L4 when the gate closes. Higher is faster."},
    {"Operator", "L1", NULL, "The level the attack reaches."},
    {"Operator", "L2", NULL, "The level after the attack, on the way to L3."},
    {"Operator", "L3", NULL, "The level held while the gate is open."},
    {"Operator", "L4", NULL, "The level the envelope ends at, and the one the next note starts from. Usually 0."},
    {"Operator", "AMod", NULL, "How strongly the AMod input changes the level."},
    {"Operator", "BrPt", NULL, "The key from which the level is scaled to either side."},
    {"Operator", "p18", "Left curve", "The way the level changes below the break point: up or down, in a straight line or a steepening curve."},
    {"Operator", "p20", "Right curve", "The way the level changes above the break point: up or down, in a straight line or a steepening curve."},
    {"Operator", "Ldepth", NULL, "How much the level changes on the keys below the break point."},
    {"Operator", "Rdepth", NULL, "How much the level changes on the keys above the break point."},
    {"Operator", "Level", NULL, "How loud it is, or how brightly it modulates when it feeds another operator."},
    {"Operator", "KBEnv", NULL, "On, the keyboard opens the envelope as well as the Gate input."},
    {"DXRouter", "Algorithm", NULL, "Which operators are heard and which modulate which. The picture on the module shows it."},
    {"DXRouter", "Feedback", NULL, "How much one operator modulates itself. More is brighter, and at the top noisy."},
    {"Driver", "Stiffness", NULL, "How stiff the reed, lips or bow is: how sharply it answers pressure."},
    {"Driver", "Embouchure", NULL, "How tightly the mouth or bow is set. It decides where the instrument starts to speak."},
    {"Resonator", "Decay", NULL, "How long it rings once it is driven."},
    {"Resonator", "Damp", NULL, "How fast the high harmonics die compared with the low ones. More is duller."},
    {"Resonator", "Pos", NULL, "Where along its length it is struck or blown. Near the middle the fundamental leads; near an end the tone is thinner."},
    {"Resonator", "Alg", NULL, "What is modelled: two kinds of string that ring by themselves, or three kinds of tube that want a Driver in a loop."},
    {"Osc*|Noise|MetNoise|DrumSynth|Operator|Resonator", "Mute|Bypass", "On/Off", "Off silences the module."},

    // random
    {"RndTrig", "Step", NULL, "How likely each pulse is to get through: none at zero, half in the middle, nearly all at the top."},
    {"RndTrig", "StepM", NULL, "How far the input beside it moves the chance of a pulse getting through."},
    {"RndPattern", "PatA", NULL, "Chooses the pattern, in large steps. Each setting is another pattern, and always the same one."},
    {"RndPattern", "PatB", NULL, "Chooses the pattern, in fine steps."},
    {"RndPattern", "Loop", NULL, "How many clock pulses the pattern lasts before it repeats, from 1 to 16."},
    {"RndPattern", "Step", NULL, "With Val, how far each value may jump from the last. With State, how likely each step is to be on."},
    {"RndPattern|RndClkB", "StepM", NULL, "How far the input beside it moves Step."},
    {"RandomA|RandomB|RndClkA|RndClkB", "Step", NULL, "How far each new value may jump from the last. Small wanders slowly; full picks freshly each time."},
    {"RandomA|RandomB", "Edge", NULL, "0% glides all the way from value to value; 100% jumps."},
    {RNDS, "Mode", NULL, "At 0 each voice gets its own random values. Above 0 every voice starts from the same one, so they move together."},
    {"RndClkA", "Dice", NULL, NULL},
    {"RandomA|RandomB|" RNDS, "LevShift", "Output", "Where the values lie: both sides of zero, above it only, or below it only."},
    {"RandomA|RandomB|" RNDS, "Active", "On/Off", "Off stops the random signal."},

    // LFOs, and the two random ones that share their dials
    {LFOS, "Rate|p0", "Rate", "How fast it runs, in the units its range shows."},
    {"LfoA", "p3", "Rate M", "How far the input beside it moves the speed."},
    {LFOS, "Rate M", NULL, "How far the input beside it moves the speed."},
    {LFOS, "Kbt", NULL, "How much higher keys speed it up. At 100% the speed doubles with each octave."},
    {LFOS, "Mono|Params Mono", "Voices", "Poly gives every voice its own. Mono shares one, so that a whole chord moves together."},
    {LFOS, "Range|Params Range", "Range", "The span of the speed: very slow, slow or fast, in beats per minute, or as a length of the master clock."},
    {"LfoA", "p4", "Wave", "The shape of the movement: smooth, straight, falling, on and off, or random, stepped or gliding."},
    {"LfoB", "p4", "Wave", "The shape of the movement: smooth, straight, falling, or on and off."},
    {"LfoShpA", "p11", "Wave", "The shape of the movement, which Shape then bends."},
    {"LfoShpA", "Shape", NULL, "Bends the wave: how its rise compares with its fall, or its time up with its time down."},
    {"LfoShpA", "Shape M", NULL, "How far the input beside it moves Shape."},
    {LFOS, "Phase", NULL, "Where in its cycle it starts when it is reset. Two LFOs a quarter apart give circular movement."},
    {LFOS, "Phase M", NULL, "How far the input beside it moves the phase."},
    {LFOS, "LevelShift", "Output", "Where the wave lies: above zero, below it, or both ways. Inv turns it upside down."},
    {LFOS, "Params Mute", "On/Off", "Off stops the LFO's output."},
    {"ClkGen", "Tempo", NULL, "The tempo of its own clock."},
    {"ClkGen", "p1", "Run", "Starts and stops the clock."},
    {"ClkGen", "Source", NULL, "Internal runs at the Tempo dial. Master follows the master clock in the top bar."},
    {"ClkGen", "Sync every", NULL, "How many beats lie between the pulses at the Sync output, which can restart sequencers at the top of a phrase."},
    {"ClkGen", "Swing", NULL, "Delays every second sixteenth, for a shuffle. 50% is straight."},

    // filters
    {"FltVoice", "p0", "Vowel 1", "The vowel at the left end of the Vowel dial."},
    {"FltVoice", "p1", "Vowel 2", "The vowel in the middle of the Vowel dial."},
    {"FltVoice", "p2", "Vowel 3", "The vowel at the right end of the Vowel dial."},
    {"FltVoice", "Vowel", NULL, "Moves through the three vowels from left to right."},
    {"FltVoice", "Vowel M", NULL, "How far its input moves Vowel: an LFO there makes it talk."},
    {"FltVoice", "Freq", NULL, "Moves the vowels up or down, as a smaller or larger mouth would."},
    {"FltVoice", "Res", NULL, "How sharply the vowel stands out. More is clearer and more nasal."},
    {"FltVoice", "Level", NULL, "How loud the filtered sound is."},
    {"WahWah", "Sweep", NULL, "Where the peak sits, like the angle of the pedal."},
    {"WahWah", "Sweep M", NULL, "How far its input moves the peak."},
    {"Vocoder", "Emp", NULL, "Lifts the highs of the controlling sound, so that consonants come through."},
    {"Vocoder", "Mon", NULL, "Lets you hear the controlling sound by itself, to check it."},
    {"Vocoder", "#", "Band #", "Which band of the controlling sound opens this band. Its own number is normal; others shift or scramble the voice, and Off silences the band."},
    {"Eq2Band", "p0", "Lo", "Boosts or cuts the bass below the frequency chosen."},
    {"Eq2Band", "p1", "Hi", "Boosts or cuts the treble above the frequency chosen."},
    {"Eq3band", "Lo", NULL, "Boosts or cuts the bass below the frequency chosen."},
    {"Eq3band", "Hi", NULL, "Boosts or cuts the treble above the frequency chosen."},
    {"Eq3band", "MidGn", NULL, "Boosts or cuts the middle, round Freq."},
    {"Eq3band", "Freq", NULL, "The centre of the middle band."},
    {"Eq2Band", "p4", "Lo freq", "Where the bass control starts to act."},
    {"Eq2Band", "p5", "Hi freq", "Where the treble control starts to act."},
    {"Eq3band", "p6", "Lo freq", "Where the bass control starts to act."},
    {"Eq3band", "p7", "Hi freq", "Where the treble control starts to act."},
    {"EqPeak", "Freq", NULL, "The centre of the boost or cut."},
    {"EqPeak", "Gain", NULL, "How much it boosts, above zero, or cuts, below it."},
    {"EqPeak", "BW", NULL, "How wide the boost or cut is, in octaves."},
    {"FltPhase", "Freq", NULL, "Where the row of notches sits. Moving it is what makes the sweep."},
    {"FltPhase", "Pitch", NULL, "How far its input moves the notches."},
    {"FltPhase", "Notch", NULL, "How many notches or peaks there are. More is richer and more hollow."},
    {"FltPhase", "Spread", NULL, "How far apart the notches are."},
    {"FltPhase", "Spread M", NULL, "How far its input moves Spread."},
    {"FltPhase|FltComb", "FB", NULL, "Feedback: how deep and sharp the effect is, one way or the other from the middle. Near the ends it rings."},
    {"FltPhase|FltComb", "FB M", NULL, "How far its input moves the feedback."},
    {"FltPhase|FltComb", "Variant", "Type", "Notch cuts the frequencies out, Peak makes them stand out, and Deep cuts harder."},
    {"FltPhase|FltComb|Eq*", "Level", NULL, "How loud the sound goes in. Turn it down if boosting makes it clip."},
    {"FltComb", "Freq", NULL, "The pitch the comb is tuned to."},
    {"FltComb", "Pitch", NULL, "How far its input moves the comb's pitch."},
    {"FltLP|FltClassic", "Freq", NULL, "Everything above this is turned down. Lower is darker."},
    {"FltHP", "Freq", NULL, "Everything below this is turned down. Higher is thinner."},
    {"Flt*", "Freq", NULL, "The frequency the filter works at: where its slopes begin and where resonance peaks."},
    {"FltClassic", "Env", NULL, "How far its input opens the filter: most often an envelope."},
    {"Flt*", "Freq M|Pitch", NULL, "How far its input moves the filter's frequency: an envelope or an LFO, for instance."},
    {"Flt*", "Kbt", NULL, "How much the filter follows the keyboard. At 100% it moves with the notes, so high ones stay as bright as low ones."},
    {"Flt*", "Res", NULL, "Resonance: how strongly the frequency itself stands out. More is sharper and more liquid; near the top it may whistle."},
    {"Flt*", "Res M", NULL, "How far its input moves the resonance."},
    {"FltNord", "Fm Lin", NULL, "How far its input moves the frequency at audio speed. Adds growl and clang."},
    {"FltNord|FltMulti", "p3", "Gain control", "On, the sound is turned down as resonance goes up, so the peak does not clip."},
    {"FltStatic", "p4", "Gain control", "On, the sound is turned down as resonance goes up, so the peak does not clip."},
    {"FltNord|FltMulti", "p5", "Slope", "How steeply it cuts. More dB is a stronger filter."},
    {"FltClassic", "p4", "Slope", "How steeply it cuts. 24 dB is the full, dark one; 12 dB lets more of the highs through."},
    {"FltNord", "p8", "Type", "LP keeps the lows, BP a band, HP the highs, and BR cuts a band out."},
    {"FltStatic", "p2", "Type", "LP keeps the lows, BP a band, and HP the highs."},
    {"Flt*|WahWah|Eq*", "Bypass", "On/Off", "Off lets the sound through as it came."},

    // delays; the logic module called Delay comes first, and has rows of its own
    {"Pulse", "Time", NULL, "How long the pulse lasts."},
    {"Delay", "Time", NULL, "How long the gate is held back."},
    {LOGIC_TIMED, "Time M", NULL, "How far its input moves the time."},
    {LOGIC_TIMED, "p2", "Range", "The span of the Time dial. Lo is ten times Sub's, and Hi a hundred times."},
    {"DlyEight", "Time", NULL, "The delay at the last output. The others lie at even steps before it."},
    {"DlyClock", "p0", NULL, "How many clock pulses the value is held back by."},
    {"DlySingleA|DlySingleB|DelayA|DelayB", "Time|p0", "Time", "How long the sound is held back. Under about 20 ms it colours the tone; longer is heard as an echo."},
    {"DelayDual|DelayQuad", "Time#", NULL, "The delay at the output with this number."},
    {"DelayDual|DelayQuad", "Time M", NULL, "How far the input beside it moves this output's time."},
    {"DlySingleB", "Time M", NULL, "How far the input beside it moves the time."},
    {"DlyStereo", "Left", NULL, "The delay on the left side."},
    {"DlyStereo", "Right", NULL, "The delay on the right side."},
    {"DlyStereo", "FB L", NULL, "How much of the left echo goes round again: more repeats on that side."},
    {"DlyStereo", "FB R", NULL, "How much of the right echo goes round again: more repeats on that side."},
    {"DlyStereo", "X-FB L|X-FB R", NULL, "Feedback that crosses between the sides, so echoes bounce from one to the other."},
    {"DelayA|DelayB", "FB", NULL, "Feedback: how much of each echo goes round again. More gives more repeats."},
    {"DelayB", "FB Mod", NULL, "How far its input moves the feedback."},
    {"DelayA", "Filter", NULL, "The tone of the repeats, which lose more highs each time round."},
    {"DelayB|DlyStereo", "LP", NULL, "Takes highs out of the repeats, so that each is darker than the last."},
    {"DelayB|DlyStereo", "HP", NULL, "Takes lows out of the repeats, so that they do not build up into mud."},
    {"DelayA|DelayB|DlyStereo", "Dry/Wet", NULL, "The balance between the sound itself and its echoes."},
    {"DelayB", "Dry/Wet Mod", NULL, "How far its input moves the balance."},
    {"DelayA", "p4", "On/Off", "Off lets the sound through without echoes."},
    {"DelayB", "p7", "On/Off", "Off lets the sound through without echoes."},
    {"DlyStereo", "p9", "On/Off", "Off lets the sound through without echoes."},
    {"DelayA|DelayB|DlyStereo|DelayQuad", "p4|p5|p6|p8", "Time unit", "Time sets the delay in seconds. Clk sets it as a length of the master clock, so echoes stay in tempo."},

    // levels
    {"Constant|ConstSwM|ConstSwT", "Value|Level", NULL, "The value given out."},
    {"LevAdd", "Value", NULL, "How much is added to the signal."},
    {"LevAmp", "p1", "Scale", "Whether the dial counts in multiples or in decibels."},
    {"LevConv", "Out", NULL, "The range it should leave in: above zero, below it, or both. Inv turns it upside down."},
    {"LevConv", "In", NULL, "The range the signal arrives in: both sides of zero, above it only, or below it only."},
    {"Constant|ConstSwM|ConstSwT|LevAdd", "Params Range", "Range", "Bipolar reaches both sides of zero. Unipolar stays above it."},
    {"ConstSwM", "p1", "Hold", "The value is there while this is held down, and zero when it is let go."},
    {"ConstSwT", "p1", "On/Off", "On gives out the value, off gives zero."},
    {"CompLev", "C", NULL, "The level the input is compared with."},
    {"LevAmp", "Gain", NULL, "How much the signal is multiplied by: below 1 it shrinks, above 1 it grows."},
    {"LevMod", "Depth", NULL, "How far the input beside it moves Type."},
    {"LevMod", "Type", NULL, "From a clean signal at the left, through amplitude modulation in the middle, to ring modulation at the right."},
    {"ModAmt", "Depth", NULL, "How strongly the modulating input acts."},
    {"ModAmt", "p1", "On/Off", "Off, a module set to m is silent, and one set to 1-m lets its signal through unchanged."},
    {"ModAmt", "p2", "Curve", "How the dial's travel is spread: Exp and dB are finer at low settings, Lin is even. dB shows decibels."},
    {"ModAmt", "p3", "Mode", "m: no modulation, no signal. 1-m: the whole signal passes at depth zero, and modulation takes hold as depth goes up."},
    {"NoiseGate", "Threshold", NULL, "How loud the sound must be to open the gate. It shuts again a little lower."},
    {"NoiseGate", "Attack", NULL, "How fast the gate opens."},
    {"NoiseGate", "Release", NULL, "How slowly the gate shuts. Too short chops the tails off notes."},
    {"NoiseGate", "Bypass", "On/Off", "Off leaves the gate open."},
    {"EnvFollow", "Attack", NULL, "How fast it follows a sound getting louder."},
    {"EnvFollow", "Release", NULL, "How slowly it falls when the sound gets quieter. Longer is smoother."},

    // switches
    {"SwOnOffM", "p0", "Hold", "The signal passes while this is held down."},
    {"SwOnOffT", "p0", "On/Off", "On lets the signal through."},
    {"Sw2-1M", "p0", "Hold", "While held, input 2 passes instead of input 1."},
    {"Sw1-2M", "p0", "Hold", "While held, the signal goes to output 2 instead of output 1."},
    {"Sw#-1", "p0", "Select", "Which input passes."},
    {"Sw1-#", "p0", "Select", "Which output the signal goes to."},
    {"ValSw2-1|ValSw1-2", "p0", "Value", "The value Ctrl must be at for the switch to change over."},
    {"Mux8-1X", "X-fade", NULL, "How widely neighbouring inputs blend into each other. At zero they switch."},
    {"WindSw", "From", NULL, "The lowest value of Ctrl that lets the signal through."},
    {"WindSw", "To", NULL, "The highest value of Ctrl that lets the signal through."},

    // sequencers
    {"SeqEvent", "Value #", "Row 1, step #", "Whether the first row sounds on this step."},
    {"SeqEvent", "Event #", "Row 2, step #", "Whether the second row sounds on this step."},
    {"SeqNote", "Value #", "Step #", "The note played on this step."},
    {SEQS, "Value #", "Step #", "The value given out on this step."},
    {SEQS, "Event #", "Event #", "Whether the event output sounds on this step: most often the gate of a note."},
    {SEQS, "Cycle", NULL, "On, it starts again after the last step. Off, it plays once and stops."},
    {SEQS, "Length", NULL, "How many steps it plays before it repeats or stops. A change starts it again from the first step."},
    {"SeqEvent", "p34", "Row 1 output", "Trig gives a pulse on each step that is on, even two in a row. Gate stays up across neighbouring ones."},
    {"SeqEvent", "p35", "Row 2 output", "Trig gives a pulse on each step that is on, even two in a row. Gate stays up across neighbouring ones."},
    {SEQS, "Gate", "Event output", "Trig gives a pulse on each step that is on, even two in a row. Gate stays up across neighbouring ones."},
    {SEQS, "Polarity", "Range", "Bipolar steps reach both sides of zero. Unipolar ones stay above it."},
    {SEQS, "Rnd", NULL, "Fills the steps with random values."},
    {SEQS, "Clr", NULL, "Clears the steps."},
    {"SeqNote", "Mag", NULL, "How many octaves the faders show at once. It changes the view, not the notes."},
    {"SeqNote", "Oct", NULL, "The lowest octave the faders show. It changes the view, not the notes."},
    {"SeqCtr", "XFade", NULL, "How much of each step is spent gliding into the next. Off jumps, 100% is always moving."},

    // notes
    {"NoteQuant", "Notes", NULL, "How many semitones lie between the steps. Off leaves the signal alone."},
    {"KeyQuant", "Capture", NULL, "Closest goes to the nearest lit key. Evenly gives every lit key an equal share of the range."},
    {"NoteScaler", "Range", NULL, "How far the output moves for a full swing at the input, in semitones and octaves."},
    {"NoteQuant|KeyQuant|PartQuant", "Range", NULL, "Scales the signal before it is snapped, so it sets how wide a stretch of notes is used."},
    {"KeyQuant", "p#", "Key", "Whether this note may come out. The lit keys make the scale the signal is snapped to."},
    {"Glide", "Time", NULL, "How long a slide takes."},
    {"Glide", "p1", "On/Off", "On slides between values, off jumps. The Glide on input can switch it too."},
    {"Glide", "p2", "Shape", "Log starts fast and eases in, and takes the same time for any distance. Lin moves steadily, so longer leaps take longer."},
    {"PitchTrack", "Threshold", NULL, "How loud the sound must be before it is followed. Raise it if noise upsets the tracking."},
    {"LevScaler", "L", NULL, "How much the level changes with each octave below the break point. Above zero raises it, below zero lowers it."},
    {"LevScaler", "R", NULL, "How much the level changes with each octave above the break point. Above zero raises it, below zero lowers it."},
    {"LevScaler", "BP", NULL, "The break point: the key where the level is left alone."},
    {"LevScaler", "Kbt", NULL, "On, the played key sets the level. Off, only the Note input does."},

    // envelopes
    {"EnvADR", "p3", "Decay", "How long it takes to fall back to nothing."},
    {"EnvADR", "p4", "Start", "Trig runs it through from a short pulse. Gate lets it hold as long as the key is down."},
    {"EnvADR", "p7", "Mode", "Decay falls as soon as the top is reached. Release waits there until the gate closes."},
    {"EnvAHD", "Release", NULL, "How long it takes to fall back to nothing."},
    {"EnvH", "Hold", NULL, "How long it stays open."},
    {"EnvMulti", "L1|L2|L3|L4", NULL, "The level reached at the end of the time with the same number."},
    {"EnvMulti", "T1", NULL, "How long it takes from the start to L1."},
    {"EnvMulti", "T2", NULL, "How long it takes from L1 to L2."},
    {"EnvMulti", "T3", NULL, "How long it takes from L2 to L3."},
    {"EnvMulti", "T4", NULL, "How long it takes from L3 to L4: the release, when it is held at L3."},
    {"EnvMulti", "Sust", NULL, "The level held while the gate is open. Trg holds nowhere and runs straight through."},
    {"EnvADDSR", "D1", NULL, "How long it takes from the top to L1."},
    {"EnvADDSR", "L1", NULL, "The level between the two decays."},
    {"EnvADDSR", "D2", NULL, "How long it takes from L1 to L2."},
    {"EnvADDSR", "L2", NULL, "The level after the second decay."},
    {"EnvADDSR", "Sustain", NULL, "Which level is held while the gate is open."},
    {"ModADSR", "A Mod", NULL, "How far its input changes the attack time."},
    {"ModADSR", "D Mod", NULL, "How far its input changes the decay time."},
    {"ModADSR", "S Mod", NULL, "How far its input changes the sustain level."},
    {"ModADSR", "R Mod", NULL, "How far its input changes the release time."},
    {"ModAHD", "Attack M|Hold M|Decay M", NULL, "How far its input changes this time."},
    {ENVS, "Attack|A", NULL, "How long it takes to rise to full. Short is a hit, long is a swell."},
    {ENVS, "Hold", NULL, "How long it stays at the top before it falls."},
    {ENVS, "Decay|D", NULL, "How long it takes to fall from the top, to the sustain level where there is one."},
    {ENVS, "Sus|S", NULL, "The level held while the gate stays open."},
    {ENVS, "Rel|R", NULL, "How long it takes to fade once the gate closes."},
    {ENVS, "Shape", "Shape", "The curves of the rise, then of the fall. Exp falls fast and then tails off, which sounds natural; Lin is straight."},
    {ENVS, "Type", "Output", "Whether the envelope goes up from zero, down from it, or both ways. Inv starts high and dips instead."},
    {ENVS, "KBG", "Keyboard", "On, the keys open the envelope as well as whatever is patched in."},
    {ENVS, "Reset", "Restart", "Normal rises from wherever it is when played again. Reset starts from nothing each time."},

    // effects
    {"Compress", "Thr", NULL, "The level above which it starts turning the sound down."},
    {"Compress", "Ratio", NULL, "How hard it holds down what is over the threshold. Higher is flatter."},
    {"Compress", "Att", NULL, "How fast it clamps down. Slower lets the front of each hit through."},
    {"Compress", "Rel", NULL, "How fast it lets go. Short pumps, long is smooth."},
    {"Compress", "RefLvl", NULL, "The level it makes up towards after compressing, so that quiet sounds come up."},
    {"Compress", "p5", "Side chain", "On, the third input decides when to compress: a kick there ducks the rest."},
    {"Digitizer", "Bits", NULL, "How finely loudness is measured. Fewer is grainier and noisier; Off leaves it alone."},
    {"Digitizer", "Sample Rate", NULL, "How often the sound is sampled. Lower is duller, with harsh out-of-tune tones."},
    {"Digitizer", "Rate", NULL, "How far its input moves the sample rate."},
    {"FreqShift", "FreqShift", NULL, "How many hertz everything is moved by. A fraction of one is a slow swirl; more is clangorous."},
    {"FreqShift", "Mod", NULL, "How far its input moves the shift."},
    {"FreqShift", "p2", "Range", "The span of the shift dial, from fractions of a hertz with Sub to the widest with Hi."},
    {"Flanger|Phaser", "Rate", NULL, "How fast the sweep goes back and forth."},
    {"Flanger", "Range", NULL, "How far the sweep travels."},
    {"Flanger|Phaser", "Feedback|FB", NULL, "How much goes round again. More is sharper and more metallic."},
    {"Phaser", "p0", "Type", "Type I is gentler. Type II has more notches and sweeps deeper."},
    {"StChorus", "Detune", NULL, "How far the copies drift in pitch. More is thicker, and at the top seasick."},
    {"StChorus", "Amount", NULL, "How much of the chorus is mixed in."},
    {"PShift", "Semi", NULL, "How far the pitch moves, in quarter semitones."},
    {"PShift", "Fine", NULL, "Moves the pitch by up to half a semitone more, either way."},
    {"PShift", "Shift", NULL, "How far its input moves the pitch."},
    {"PShift|Scratch", "Delay", NULL, "The length of the pieces it works in. Short suits drums but roughens low notes; long is smoother but smears."},
    {"Scratch", "Ratio", NULL, "How fast the sound is played. The middle stands still and is silent; to the left it runs backwards."},
    {"Scratch", "Ratio M", NULL, "How far its input moves the speed: the hand on the record."},
    {"Reverb", "Time", NULL, "How long the room rings."},
    {"Reverb", "Brightness", NULL, "How much of the highs the room keeps. Low is soft furnishings, high is tiles."},
    {"Reverb", "DryWet", NULL, "The balance between the sound itself and the room."},

    // shapers
    {"Clip", "Level", NULL, "Where the tops are cut off."},
    {"Clip", "Level M", NULL, "How far its input moves the level."},
    {SHAPERS, "Amount", NULL, "How strongly the sound is bent. More is brighter and dirtier."},
    {SHAPERS, "Amount M", NULL, "How far its input moves the amount."},
    {"Saturate", "Curve", NULL, "The hardness of the rounding, from gentle at 1 to firm at 4."},
    {"ShpExp", "Curve", NULL, "The power used. Higher shrinks the quiet parts more and adds more harmonics."},
    {"Overdrive", "p3", "Type", "The kind of distortion, from soft to heavy."},
    {"Clip", "p2", "Symmetry", "Sym treats both halves of the wave alike. Asym treats them differently, which adds even harmonics and warmth."},
    {"Overdrive", "p4", "Symmetry", "Sym treats both halves of the wave alike. Asym treats them differently, which adds even harmonics and warmth."},
    {"ShpStatic", "p0", "Curve", "x2 and x3 shrink the quiet parts. The Inv ones raise them, which is fuller and louder."},
    {"Rect", "p0", "Type", "Half drops one side of the wave. Full folds it over onto the other, which doubles the pitch of a plain tone."},
    {"Compress|Digitizer|FreqShift|Flanger|StChorus|Phaser|PShift|Reverb|Scratch|ShpStatic|Rect|" SHAPERS, "Bypass", "On/Off", "Off lets the sound through as it came."},

    // mixers
    {"Mix*", "Linear|Curve", "Curve", "How the levels' travel is spread: Exp and dB are finer at low settings, Lin is even. dB shows decibels."},
    {"Mix*", "Pad", NULL, "Turns every input down by this much, for when several loud ones together would clip."},
    {"Mix1-1A|Mix1-1S", "p0", "Level", "How much of the input gets through."},
    {"Mix1-1A|Mix1-1S", "p1", "On/Off", "Off silences the input."},
    {"Mix2-1A", "p0", "Level 1", "How loud input 1 is in the mix."},
    {"Mix2-1A", "p1", "On/Off 1", "Off silences input 1."},
    {"Mix2-1A", "p2", "Level 2", "How loud input 2 is in the mix."},
    {"Mix2-1A", "p3", "On/Off 2", "Off silences input 2."},
    {"Mix2-1B", "p0", "Polarity 1", "Inv turns input 1 upside down, so it is taken away instead of added."},
    {"Mix2-1B", "p1", "Level 1", "How loud input 1 is in the mix."},
    {"Mix2-1B", "p2", "Polarity 2", "Inv turns input 2 upside down, so it is taken away instead of added."},
    {"Mix2-1B", "p3", "Level 2", "How loud input 2 is in the mix."},
    {"Mix4-1C|Mix4-1S", "p4|p5|p6|p7", "On/Off #", "Off silences this input."},
    {"MixFader", "p8|p9|p10|p11|p12|p13|p14|p15", "On/Off #", "Off silences this input."},
    {"MixStereo", "p12", "Master", "The level of the whole mix."},
    {"MixStereo", "p6|p7|p8|p9|p10|p11", "Pan #", "Places this input between left and right."},
    {"Mix*", "p#", "Level #", "How loud this input is in the mix."},
    {"Fade1-2", "Mix", NULL, "To the left the signal goes to output 1, to the right to output 2. In the middle it goes nowhere."},
    {"Fade2-1", "Mix", NULL, "To the left input 1 is heard, to the right input 2. In the middle, neither."},
    {"Fade1-2|Fade2-1", "Mix M", NULL, "How far its input moves Mix."},
    {"X-Fade", "X-Fade", NULL, "From input 1 at the left to input 2 at the right."},
    {"X-Fade", "Mod", NULL, "How far its input moves the crossfade."},
    {"Pan", "Pan", NULL, "Where the signal sits between left and right."},
    {"Pan", "Pan M", NULL, "How far its input moves it. An LFO there makes an auto-pan."},
    {"X-Fade|Pan", "p2", "Curve", "Log keeps the loudness even through the middle. Lin dips a little there with unlike sounds."},

    // logic and MIDI
    {"ClkDiv", "p0", "Divide by", "How many clock pulses go in for each that comes out."},
    {"CtrlSend|CtrlRcv|Automate", "Ctrl", NULL, "The MIDI controller number: 1 is the mod wheel, 7 volume, 64 the sustain pedal."},
    {"CtrlSend", "Value", NULL, "The value sent, added to what arrives at the input beside it."},
    {"Automate", "Val", NULL, "The controller's value. Moving it sends it, and a controller arriving moves it."},
    {"Automate", "Echo", NULL, "On, a controller that arrives is sent on again."},
    {"PCSend", "Program", NULL, "The program number sent, added to what arrives at the input beside it."},
    {"NoteSend", "Vel", NULL, "How hard the note is played, added to what arrives at the input beside it."},
    {"NoteSend", "Note", NULL, "Which note is sent, added to what arrives at the input beside it."},
    {"NoteRcv", "Note", NULL, "The note to watch for."},
    {"CtrlSend|PCSend|NoteSend", "Chan", NULL, "Where it goes: a MIDI channel, this slot's own channel, or straight to one of the slots A to D."},
    {"CtrlRcv|NoteRcv", "Chan", NULL, "Where it listens: a MIDI channel, this slot's own channel, or the keyboard."},
    {"Automate", "Ch", NULL, "The MIDI channel used, or this slot's own."},
    {"NoteZone", "RChan", NULL, "Where the notes are taken from: a MIDI channel, this slot's own channel, or the keyboard."},
    {"NoteZone", "SChan", NULL, "Where the notes are passed on to: a MIDI channel, this slot's own channel, or one of the slots."},
    {"NoteZone", "Min", NULL, "The lowest key passed on."},
    {"NoteZone", "Max", NULL, "The highest key passed on."},
    {"NoteZone", "Trans", NULL, "Moves the notes up or down by semitones on their way."},
    {"NoteZone", "Thru", NULL, "Whether wheels, pedals and other controllers go along with the notes."},

    // the sampler
    {"Sampler", "Level", NULL, "How loud the sample plays. Halfway leaves it as recorded."},
    {"Sampler", "p1", "On/Off", "Off silences the module."},
    {"Sampler", "Vel", NULL, "How much softer playing makes it quieter. At zero every note is as loud."},
    {"Sampler", "Rel", NULL, "How long it fades once the key is let go. Used only while nothing is patched to Amp."},
    {"Sampler", "Pitch", NULL, "How far its input moves the pitch."},
    {"Sampler", "Start", NULL, "Where in the sample it starts. Played backwards, it is counted from the end."},
    {"Sampler", "StrtM", NULL, "How far its input moves the start."},
    {"Sampler", "Delay", NULL, "How long it waits after the key before it sounds."},
    {"Sampler", "DlyM", NULL, "How far its input moves the delay."},
    {"Sampler", "Atk", NULL, "How long it takes to fade in."},
    {"Sampler", "Dcy", NULL, "How long it takes to fall from full to the Sus level."},
    {"Sampler", "Sus", NULL, "The level held while the key stays down."},
    {"Sampler", "Speed", NULL, "How fast it moves through the sample, with the pitch left alone. The middle stands still, and below it runs backwards."},
    {"Sampler", "SpdM", NULL, "How far its input moves the speed."},
    {"Sampler", "p14", "Keyboard", "On, the keys play the sample at different pitches. Off, every key plays it as middle C."},
    {"Sampler", "Grain", NULL, "The length of the pieces it is cut into. Short buzzes, long is smoother but smears."},
    {"Sampler", "GrnM", NULL, "How far its input moves the grain length."},
    {"Sampler", "Spray", NULL, "Scatters the pieces about the place being played. A little blurs it, a lot makes a cloud."},
    {"Sampler", "SpryM", NULL, "How far its input moves Spray."},
    {"Sampler", "Stretch", NULL, "How it is cut up to change speed and pitch apart. Pick the one that suits: drums, a solo line, chords, pads, or a cloud of grains."},
    {"Sampler", "Dens", NULL, "How many grains sound at once. Used by Cloud only."},
    {"Sampler", "Width", NULL, "How far the grains spread from left to right. Used by Cloud only."},
};

static const tModuleTip kModes[] = {
    {"OscShpB", "Wave", NULL, "The waveform: the basic tone, which Shape then bends."},
    {"OscPM", "Wave", NULL, "The waveform: a pure sine or a slightly brighter triangle."},
    {"OscC|OscD", "Wave", NULL, "The waveform: the basic tone. Sine is pure, triangle soft, saw bright and full, pulse hollow."},
    {"Driver", "Type", NULL, "What is modelled: a reed, a bow, lips or a mallet. Lips and mallet work as the reed does."},
    {"RndClkB", "Char", NULL, "Two different sources of random numbers, each with its own run of values."},
    {"RndPattern", "Wave", NULL, "Val gives a pattern of values. State gives a pattern of on and off, high with the clock."},
    {"FltLP|FltHP", "Slope", NULL, "How steeply it cuts. 6 dB is a gentle tilt, 36 dB a wall."},
    {"Delay", "Mode", NULL, "Pos delays only the rise, Neg only the fall, and Cycle the whole pulse."},
    {"Dly*|Delay*", "Range|Slope", "Range", "The longest time the dial reaches. Longer ranges use more of the instrument's memory."},
    {"LfoC", "Wave", NULL, "The shape of the movement: smooth, straight, falling, on and off, or random, stepped or gliding."},
    {"Reverb", "Type", NULL, "The size of the room."},
    {"Pulse", "Mode", NULL, "Plus answers the input going high, Minus the input going low."},
    {"Gate", "G1|G2", NULL, "AND: both on. OR: either. XOR: one but not both. The ones with an N give the opposite."},
    {"FlipFlop", "Type", NULL, "D-type takes what is at In with each clock pulse. RS-type changes over with each pulse, and In and Rst set and clear it."},
    {"ClkDiv", "Mode", NULL, "Gated gives one pulse in every so many. Toggled changes between high and low instead."},
};

// The same for the jacks: i0 the first input, o0 the first output
static const tModuleTip kJacks[] = {
    // in and out
    {"2-Out|4-Out", "i#", NULL, "What is sent out."},
    {"2-In|4-In|Fx-In", "o#", NULL, "What comes in."},
    {"Keyboard|MonoKey", "Pitch", NULL, "The pitch played, with glide, bend and vibrato in it. Zero at E4, one unit to a semitone."},
    {"Keyboard|MonoKey", "Gate", NULL, "High while the key is held. Opens envelopes."},
    {"Keyboard", "Lin", NULL, "How hard the key was struck, evenly spread."},
    {"Keyboard", "Exp", NULL, "How hard the key was struck, on a steeper curve: only hard notes reach high."},
    {"Keyboard", "Release", NULL, "How fast the key was let go."},
    {"Keyboard", "Note", NULL, "The plain key played, without glide, bend or vibrato."},
    {"MonoKey", "Vel", NULL, "How hard the key was struck."},
    {"Device", "Wheel", NULL, "The modulation wheel."},
    {"Device", "ATouch", NULL, "Aftertouch: pressure on keys already down."},
    {"Device", "CPedal", NULL, "The control pedal."},
    {"Device", "Sustain", NULL, "High while the sustain pedal is down."},
    {"Device", "Stick", NULL, "The pitch stick, both sides of zero."},
    {"Device", "GWh1", NULL, "Global wheel 1, which every slot shares."},
    {"Device", "GWh2", NULL, "Global wheel 2, which every slot shares."},
    {"Status", "Patch Active", NULL, "Changes when the patch becomes active, so that something can start with it."},
    {"Status", "Var. Active", NULL, "Dips for an instant when the variation changes."},
    {"Status", "Voice No.", NULL, "Which voice this is, 4 units for each. Into a Pan, it puts every voice in its own place."},
    {"NoteDet|NoteRcv", "Gate|Rcv", NULL, "High while the note is held."},
    {"NoteDet|NoteRcv", "Vel", NULL, "How hard the note was struck."},
    {"NoteDet|NoteRcv", "RVel", NULL, "How fast the note was let go."},

    // oscillators
    {"Osc*", "Sync", NULL, "Restarts the wave each time this signal rises through zero. Moving the pitch then changes the tone instead: hard and bright."},
    {"OscString", "i0", "Excite", "What sets the string ringing: a burst of noise is a pluck, steady noise a bow or breath."},
    {"OscPerc|DrumSynth", "Trig", NULL, "Strikes it each time this goes high."},
    {"DrumSynth", "Vel", NULL, "How hard it is struck: louder, with more bend, click and noise."},
    {"OscDual", "i4", "Saw phase mod", "Moves the saw's phase against the pulse, by as much as SawM says."},
    {"OscNoise", "i2", "Width mod", "Moves Width, by as much as WidthM says."},
    {"MetNoise", "i0|i1", "Modulation", "Moves the dial it is joined to."},
    {"OscPM", "FM & Phase", "Phase mod", "The sound that modulates this one. How strongly is set by PhM."},
    {"Osc*", "FM & Phase", "FM", "The sound that modulates this one. How strongly is set by FM."},
    {"Osc*", "PW & Shape", "Shape mod", "Moves the shape or the pulse width, by as much as its dial says."},
    {"Operator", "Freq", NULL, "Moves the frequency by the whole of what comes in."},
    {"Operator", "i1", "FM", "The sound of another operator, or the DX Router's output for this one. It modulates this one's tone."},
    {"Operator", "Gate", NULL, "Opens and closes the envelope."},
    {"Operator", "Note", NULL, "The key that sets the pitch and the key scaling: patch the Keyboard's Note here."},
    {"Operator", "i4", "AMod", "Moves the level, as strongly as AMod says."},
    {"Operator", "Vel", NULL, "How hard the note is struck. The Vel setting says how much it matters."},
    {"Operator", "Pitch", NULL, "Moves the pitch: bend, vibrato or an envelope."},
    {"DXRouter", "i#", "From operator #", "The output of the operator with this number."},
    {"DXRouter", "o6", "Main", "The finished sound: every operator the algorithm lets be heard."},
    {"DXRouter", "o#", "To operator #", "Goes to the FM input of the operator with this number."},
    {"Driver", "i0", "Excite", "The breath pressure or the speed of the bow."},
    {"Driver", "i1", "Return", "What comes back from the Resonator. It closes the loop that makes the instrument speak."},
    {"Driver", "o0", NULL, "Goes to the Resonator's input."},
    {"Resonator", "i0", "Excite", "What sets it ringing: a burst of noise, or a Driver."},
    {"Resonator", "i1", "Pitch", "Moves the pitch by the whole of what comes in: one unit is a semitone."},
    {"Resonator", "i2", "Pitch mod", "Moves the pitch by as much as the Pitch dial says."},
    {"Resonator", "o0", "Out 1", "The sound along the whole length. With the tubes, take it back to the Driver as well. String1 gives nothing here."},
    {"Resonator", "o1", "Out 2", "The sound as it enters the second part of the length. With String1, this is the one to use."},
    {"OscMaster", "o0", "Pitch", "The pitch for other oscillators: take it to their pitch inputs, and switch their own keyboard following off."},
    {"Osc*|DrumSynth", "Pitch Fixed", "Pitch", "Moves the pitch by the whole of what comes in: one unit is a semitone."},
    {"Osc*", "Pitch Variable", "Pitch mod", "Moves the pitch by as much as the Pitch dial says."},
    {"Osc*|DrumSynth|Operator|Noise|MetNoise", "o#", NULL, "The sound it makes."},

    // random, LFOs and clocks
    {"RndTrig", "Clk", NULL, "The pulses to be let through or dropped."},
    {RNDS, "Clk", NULL, "Each pulse draws a new value."},
    {RNDS, "Rst", NULL, "Going high starts the run again from its seed, so that it can repeat."},
    {"RndPattern", "i2", "Pattern", "Moves the pattern in large steps, along with PatA."},
    {"RndPattern", "i3", "Pattern fine", "Moves the pattern in fine steps, along with PatB."},
    {RNDS, "Seed", NULL, "Where the run starts from when it is reset. The same seed gives the same run."},
    {RNDS, "i3|i4", "Step mod", "Moves Step by as much as its dial says."},
    {"RndTrig", "o0", NULL, "The pulses that got through."},
    {"RandomA|RandomB|" RNDS, "o0", NULL, "The random signal."},
    {"RandomA|RandomB|Lfo*", "Pitch Fixed", "Rate", "Moves the speed by the whole of what comes in: twelve units double it."},
    {"RandomB|LfoA|LfoB|LfoShpA", "Pitch", "Rate mod", "Moves the speed by as much as its dial says."},
    {"LfoB|LfoShpA", "Rst", NULL, "Going high starts the cycle again, from the point Phase sets. A gate here makes every note move alike."},
    {"LfoB", "i3", "Phase mod", "Moves the phase by as much as its dial says."},
    {"LfoShpA", "i3|i4", "Modulation", "Moves the dial it is joined to."},
    {"LfoShpA", "Dir", NULL, "Scales the speed, and its sign the direction: below zero the wave runs backwards, and at zero it stands still."},
    {"LfoB|LfoShpA", "SyncOut", "Sync", "A square wave in step with the cycle, to clock or reset something else."},
    {"Lfo*", "o0", NULL, "The wave."},
    {"ClkGen", "Reset", NULL, "Starts the clock again from the beat."},
    {"ClkGen", "1/96", NULL, "Ninety-six pulses to a whole note: 24 to a beat."},
    {"ClkGen", "1/16", NULL, "A pulse on each sixteenth, with swing. This is the one for sequencers."},
    {"ClkGen", "ClkActive", NULL, "High while the clock runs."},
    {"ClkGen", "Sync", NULL, "A pulse every so many beats, as Sync every says. Take it to a sequencer's Reset."},

    // filters
    {"Vocoder", "Ctrl", NULL, "The sound whose tone is taken: most often a voice."},
    {"Vocoder", "i1", NULL, "The sound that is given that tone: something bright and full works best."},
    {"FltMulti", "LP", NULL, "What is left of the sound below the frequency."},
    {"FltMulti", "BP", NULL, "A band of the sound round the frequency."},
    {"FltMulti", "HP", NULL, "What is left of the sound above the frequency."},
    {"FltNord", "i3", "FM", "Moves the frequency at audio speed, by as much as Fm Lin says."},
    {"FltNord", "i4", "Res mod", "Moves the resonance, by as much as Res M says."},
    {"FltPhase", "i2", "Spread mod", "Moves Spread, by as much as its dial says."},
    {"FltPhase|FltComb", "Feedback Mod", "FB mod", "Moves the feedback, by as much as its dial says."},
    {"FltVoice", "i1", "Vowel mod", "Moves through the vowels, by as much as Vowel M says."},
    {"Flt*|WahWah", "Pitch Mod", "Freq mod", "Moves the frequency by as much as its dial says: an envelope or an LFO, for instance."},
    {"Flt*", "Pitch Mod Fix", "Pitch", "Moves the frequency by the whole of what comes in: one unit is a semitone."},
    {"Flt*|WahWah|Eq*", "Audio In", NULL, "The sound to be filtered."},
    {"Flt*|WahWah|Vocoder|Eq*", "Audio Out", NULL, "The filtered sound."},

    // delays
    {"DlyClock", "i0", NULL, "The value to hold back. It is taken in with each clock pulse."},
    {"DlyClock|DlyShiftReg", "Clk", NULL, "Each pulse moves the values on one place."},
    {"DlyClock", "o0", NULL, "The value taken in that many pulses ago."},
    {"DlyShiftReg", "i0", NULL, "The value taken in with each clock pulse."},
    {"DlyShiftReg", "o#", NULL, "One place along the row. Each pulse hands its value on to the next output."},
    {"DelayB", "i1", "FB mod", "Moves the feedback, by as much as FB Mod says."},
    {"DelayB", "i2", "Dry/Wet mod", "Moves the balance, by as much as Dry/Wet Mod says."},
    {"DelayQuad", "o0", "Main", "The sound after the whole of the range, whatever the dials say. Take it on to another delay for longer times."},
    {"DlySingleB|DelayDual|DelayQuad", "Delay Time Mod Inputs", "Time mod", "Moves the time, by as much as the dial beside it says."},
    {"DlyStereo", "o0", "Left", "The left side."},
    {"DlyStereo", "o1", "Right", "The right side."},
    {"DlyEight", "o#", NULL, "The sound after this many eighths of the time."},
    {"Dly*|DelayA|DelayB|DelayDual|DelayQuad", "i0", NULL, "The sound to be delayed."},
    {"Dly*|DelayA|DelayB|DelayDual|DelayQuad", "o#", NULL, "The delayed sound."},

    // levels
    {"Constant|ConstSwM|ConstSwT", "o0", NULL, "The value set."},
    {"CompLev|CompSig", "A", NULL, "The signal to be judged."},
    {"CompSig", "B", NULL, "The signal it is compared with."},
    {"CompLev", "o0", NULL, "High while A is at or above C."},
    {"CompSig", "o0", NULL, "High while A is at or above B."},
    {"LevAdd", "i0", NULL, "The signal to be shifted."},
    {"LevAmp|LevConv|LevMod|LevMult", "i0", NULL, "The signal to work on."},
    {"LevMod", "Mod", NULL, "The signal that does the modulating."},
    {"LevMod", "i2", "Type mod", "Moves Type, by as much as Depth says."},
    {"LevMult", "Mod", NULL, "What the input is multiplied by. An envelope makes an amplifier, a sound makes ring modulation."},
    {"LevAdd|LevAmp|LevConv|LevMod|LevMult", "o0", NULL, "The result."},
    {"MinMax", "A|B", NULL, "One of the two signals compared."},
    {"MinMax", "Min", NULL, "Whichever of the two is lower at the moment."},
    {"MinMax", "Max", NULL, "Whichever of the two is higher at the moment."},
    {"ModAmt", "i0", NULL, "The signal to be let through."},
    {"ModAmt", "i1", "Mod", "What opens it: the wheel, an envelope or aftertouch, for instance."},
    {"ModAmt", "o0", NULL, "The signal, as much of it as the modulation lets through."},
    {"NoiseGate", "i0", NULL, "The sound to be gated."},
    {"NoiseGate", "Env", NULL, "How far the gate is open, to control something else."},
    {"NoiseGate", "o0", NULL, "The gated sound."},
    {"EnvFollow", "i0", NULL, "The sound to follow."},
    {"EnvFollow", "o0", NULL, "How loud that sound is."},
    {"Red2Blue", "i0", NULL, "The audio signal to convert."},
    {"Red2Blue", "o0", NULL, "The same signal at control rate."},
    {"Blue2Red", "i0", NULL, "The control signal to convert."},
    {"Blue2Red", "o0", NULL, "The same signal at audio rate, smoothed."},

    // switches
    {"SwOnOffM|SwOnOffT", "i0", NULL, "The signal to be switched. With nothing here, switching on gives a steady full level."},
    {"SwOnOffM|SwOnOffT|Sw#*", "Outputs Ctrl", "Ctrl", "Which position the switch is in, 4 units a step. It can move a Mux along with it."},
    {"SwOnOffM|SwOnOffT", "o0", NULL, "The signal, while the switch is on."},
    {"ValSw2-1", "i0", "In", "What passes while Ctrl is anywhere but at the value."},
    {"ValSw2-1", "On", NULL, "What passes while Ctrl is at the value."},
    {"ValSw2-1|ValSw1-2", "Ctrl", NULL, "The signal that works the switch: it changes over when this is at the value set."},
    {"ValSw1-2", "o0", "Out on", "The signal, while Ctrl is at the value."},
    {"ValSw1-2", "o1", "Out off", "The signal, while Ctrl is anywhere else."},
    {"Mux8-1X", "Ctrl", NULL, "Moves through the inputs, 9 units from each to the next."},
    {"Mux*", "Ctrl", NULL, "Chooses the channel: a new one every 4 units from zero."},
    {"Sw1-*|Mux1-8|ValSw1-2", "i0", NULL, "The signal to be sent on."},
    {"Sw1-*|Mux1-8", "o#", NULL, "The signal, while this output is the one chosen."},
    {"Sw#-1*|Mux8-1*", "i#", NULL, "The signal heard when this input is the one chosen."},
    {"Sw#-1*|Mux8-1*|ValSw2-1", "o0", NULL, "The input chosen."},
    {"SandH", "i0", NULL, "The signal to take samples of. Noise here gives random steps."},
    {"SandH", "Ctrl", NULL, "Each time this goes high, a new sample is taken."},
    {"SandH", "o0", NULL, "The last sample, held."},
    {"T&H", "i0", NULL, "The signal to follow."},
    {"T&H", "Ctrl", NULL, "High, the output follows. Low, it stays where it was."},
    {"T&H", "o0", NULL, "The signal, followed or held."},
    {"WindSw", "i0", NULL, "The signal to be let through."},
    {"WindSw", "Ctrl", NULL, "Opens the switch while it lies between From and To."},
    {"WindSw", "o0", NULL, "The signal, while the switch is open."},
    {"WindSw", "o1", "Gate", "High while the switch is open."},

    // sequencers
    {SEQS, "Clock", NULL, "Each pulse moves on one step."},
    {SEQS, "Reset", NULL, "Going high sends it back to the first step at the next clock pulse."},
    {SEQS, "Loop", NULL, "Works as Reset does, for chaining: take another sequencer's Link here, or this one's own to go round again."},
    {SEQS, "Park", NULL, "Sends it to its last step, to wait there until it is started again."},
    {SEQS, "Link", NULL, "Goes high when the last step is reached. Take it to another sequencer's Loop, and that one plays next."},
    {"SeqNote", "RecVal", NULL, "The notes to record: patch the keyboard's pitch here."},
    {"SeqNote", "RecEnable", NULL, "While this is high the output follows RecVal, and each step takes the note down."},
    {"SeqCtr", "Ctrl", NULL, "Chooses the step: a new one every 4 units from zero. Outside the sixteen it rests."},
    {"SeqEvent", "i4", "Row 1 in", "Added to the first row, to chain sequencers together."},
    {"SeqEvent", "i5", "Row 2 in", "Added to the second row, to chain sequencers together."},
    {"SeqEvent", "o1", "Row 1", "The pulses or gates of the first row."},
    {"SeqEvent", "o2", "Row 2", "The pulses or gates of the second row."},
    {SEQS, "Chain1 Inputs", "Value in", "Added to the value that comes out, to chain sequencers or to transpose this one."},
    {SEQS, "Chain2 Inputs", "Event in", "Added to the events that come out, to chain sequencers together."},
    {"SeqNote", "o1", "Note", "The pitch of the current step. Take it to an oscillator's pitch."},
    {SEQS, "Chain1 Outputs", "Value", "The value of the current step."},
    {SEQS, "Chain2 Outputs", "Event", "The pulses or gates of the event row. Take them to an envelope."},

    // notes
    {"PitchTrack", "Input", NULL, "The sound to follow. One note at a time, as plain as possible, works best."},
    {"PitchTrack", "Period", NULL, "A square wave at the pitch heard."},
    {"PitchTrack", "Pitch", NULL, "The pitch heard, to play an oscillator with."},
    {"PitchTrack", "Gate", NULL, "High while there is a sound above the threshold."},
    {"ZeroCnt", "i0", NULL, "The sound to measure."},
    {"ZeroCnt", "o0", NULL, "The pitch measured."},
    {"Glide", "Glide on", NULL, "High switches the glide on, whatever the button says."},
    {"LevScaler", "Note", NULL, "The key that sets the level, added to the played one while Kbt is on."},
    {"LevScaler", "Level", NULL, "The scaling by itself, to control another level with."},
    {"LevScaler", "i1", NULL, "The sound to be scaled."},
    {"LevScaler", "o1", NULL, "The sound, scaled by key."},
    {"NoteQuant|KeyQuant|PartQuant", "i0", NULL, "The signal to be snapped to notes."},
    {"NoteQuant|KeyQuant|PartQuant", "o0", NULL, "The notes. Take them to an oscillator's pitch."},
    {"NoteScaler", "i0", NULL, "The signal to be scaled."},
    {"NoteScaler", "o0", NULL, "The scaled signal, for an oscillator's pitch."},
    {"Glide", "i0", NULL, "The signal to be smoothed: most often a pitch."},
    {"Glide", "o0", NULL, "The gliding signal."},

    // envelopes
    {"EnvADR", "End", NULL, "Goes high when the envelope is done. Take it to another one's trigger to follow on, or to its own to repeat."},
    {ENVS, "Trig & Gate Inputs", "Gate", "Starts the envelope when it goes high. Where there is a sustain, it holds until this goes low."},
    {ENVS, "Amp Inputs", "AM", "Scales the whole envelope. Velocity here makes hard notes louder."},
    {ENVS, "VCA Inputs", "Sound in", "A sound to be shaped. It comes out of the jack beside Env, as loud as the envelope is high."},
    {ENVS, "EnvOut", NULL, "The envelope itself, to open a filter or move anything else."},
    {ENVS, "VCAOut", "Sound out", "The sound from the input, shaped by the envelope."},
    {"ModAHD", "i2", "Hold mod", "Changes the hold time, by as much as its dial says."},
    {"ModADSR", "i3", "Sustain mod", "Changes the sustain level, by as much as its dial says."},
    {"ModADSR", "i4", "Release mod", "Changes the release time, by as much as its dial says."},
    {"ModAHD|ModADSR", "Attack Mod Inputs", "Attack mod", "Changes the attack time, by as much as its dial says."},
    {"ModAHD|ModADSR", "Decay Mod Inputs", "Decay mod", "Changes the decay time, by as much as its dial says."},

    // effects and shapers
    {"Compress", "i0", "Left in", "The left side of the sound."},
    {"Compress", "i1", "Right in", "The right side of the sound."},
    {"Compress", "i2", "Side chain", "What decides when to compress, while Side Chain is on: a kick drum, for instance."},
    {"Compress", "o0", "Right out", "The right side, compressed."},
    {"Compress", "o1", "Left out", "The left side, compressed."},
    {"FreqShift", "Down", NULL, "The sound with every frequency moved down."},
    {"FreqShift", "Up", NULL, "The sound with every frequency moved up."},
    {"Digitizer|FreqShift|PShift|Scratch", "i1", "Modulation", "Moves the dial it is joined to."},
    {"Clip", "i1", "Modulation", "Moves the level, by as much as Level M says."},
    {SHAPERS, "i1", "Modulation", "Moves the amount, by as much as its dial says. An envelope here makes the tone open and close."},
    {"Reverb", "i0", "Left in", "The left side of the sound."},
    {"Reverb", "i1", "Right in", "The right side of the sound."},
    {"Reverb|StChorus", "o0", "Left out", "The left side."},
    {"Reverb|StChorus", "o1", "Right out", "The right side."},
    {"Digitizer|FreqShift|Flanger|StChorus|Phaser|PShift|Scratch|ShpStatic|Rect|" SHAPERS, "i0", NULL, "The sound to work on."},
    {"Digitizer|Flanger|Phaser|PShift|Scratch|ShpStatic|Rect|" SHAPERS, "o0", NULL, "The sound, changed."},

    // mixers
    {"Mix*", "Inputs Chain", "Chain", "Another mixer's output, added at full level, to make a larger mixer of the two."},
    {"Mix1-1S|Mix4-1S|MixStereo|Pan", "L", NULL, "The left side."},
    {"Mix1-1S|Mix4-1S|MixStereo|Pan", "R", NULL, "The right side."},
    {"Mix4-1S", "o0", "L", "The left side of the mix."},
    {"Mix4-1S", "o1", "R", "The right side of the mix."},
    {"Mix*", "i#", "In #", "A signal to be mixed in. It can be sound or control."},
    {"Mix*", "o0", NULL, "The mix."},
    {"Fade1-2", "i0", NULL, "The signal to be sent one way or the other."},
    {"Fade1-2", "o0", "Out 1", "The signal, as Mix goes left of the middle."},
    {"Fade1-2", "o1", "Out 2", "The signal, as Mix goes right of the middle."},
    {"Fade2-1", "i0", "In 1", "Heard as Mix goes left of the middle."},
    {"Fade2-1", "i1", "In 2", "Heard as Mix goes right of the middle."},
    {"Fade1-2|Fade2-1|X-Fade|Pan", "ModInput", "Mod", "Moves the balance, by as much as its dial says."},
    {"X-Fade", "1", NULL, "Heard at the left of the crossfade."},
    {"X-Fade", "2", NULL, "Heard at the right of the crossfade."},
    {"Fade2-1|X-Fade", "o0", NULL, "The blend of the two."},
    {"Pan", "i0", NULL, "The signal to be placed."},

    // logic
    {"Invert", "i#", NULL, "The signal to be inverted."},
    {"Invert", "o#", NULL, "High while its input is low, and low while it is high."},
    {LOGIC_TIMED, "i1", "Time mod", "Moves the time, by as much as Time M says."},
    {"Pulse", "i0", NULL, "Its edge starts the pulse."},
    {"Pulse", "o0", NULL, "The pulse, as long as Time says. Another edge before it ends makes it longer."},
    {"Delay", "i0", NULL, "The gate or pulse to be held back."},
    {"Delay", "o0", NULL, "The same, later."},
    {"Gate", "i#", NULL, "One of the two signals that this gate combines."},
    {"Gate", "o#", NULL, "High when the two inputs are as the gate's type asks."},
    {"FlipFlop", "Clk", NULL, "Each pulse makes it take a new state or change over."},
    {"FlipFlop", "In", NULL, "With D-type, the state taken at the next pulse. With RS-type, sets it high at once."},
    {"FlipFlop", "Rst", NULL, "Makes Q low."},
    {"FlipFlop", "Q", NULL, "The state it remembers."},
    {"FlipFlop", "NotQ", NULL, "The opposite of Q."},
    {"ClkDiv", "Clock", NULL, "The clock to be divided."},
    {"ClkDiv|8Counter|BinCounter", "Reset|Rst", NULL, "Starts the count again."},
    {"ClkDiv", "o0", NULL, "The slower clock."},
    {"8Counter|BinCounter", "Clk", NULL, "Each pulse counts one on."},
    {"8Counter", "o#", NULL, "High for this one pulse in every eight."},
    {"BinCounter", "o#", NULL, "High while the count contains this number. Each output runs at half the speed of the one before."},
    {"ADConv", "Input", NULL, "The level to be turned into bits."},
    {"ADConv", "D7", NULL, "The sign: high while the level is below zero."},
    {"DAConv", "D7", NULL, "The sign: high makes the level fall below zero."},
    {"ADConv|DAConv", "D#", NULL, "One bit of the level. D0 is the smallest, half a unit, and each after it is worth twice as much."},
    {"DAConv", "Out", NULL, "The level the bits add up to."},

    // MIDI
    {"CtrlSend|PCSend", "Send", NULL, "Sends the value each time this goes high."},
    {"CtrlSend|PCSend", "o0", "Done", "A short pulse after sending, to set off the next sender."},
    {"CtrlSend", "i1", "Value", "Added to the Value dial."},
    {"PCSend", "i1", "Program", "Added to the Program dial."},
    {"NoteSend", "Gate", NULL, "Going high plays the note, and going low lets it go."},
    {"NoteSend", "i1", "Velocity", "Added to the Vel dial."},
    {"NoteSend", "i2", "Note", "Added to the Note dial."},
    {"CtrlRcv", "Rcv", NULL, "A short pulse each time the controller arrives."},
    {"CtrlRcv", "Val", NULL, "The controller's latest value."},
    {"Automate", "In", NULL, "Sends the value each time this goes high."},
    {"Automate", "Out", NULL, "A short pulse, to set off the next one."},

    // the sampler
    {"Sampler", "Amp", NULL, "How loud each note is: an envelope goes here. With nothing patched, the keyboard and Rel do it."},
    {"Sampler", "i1", "Pitch", "Moves the pitch by the whole of what comes in: one unit is a semitone."},
    {"Sampler", "i2", "Pitch mod", "Moves the pitch, by as much as the Pitch dial says."},
    {"Sampler", "i3", "Start mod", "Moves the start, by as much as StrtM says."},
    {"Sampler", "i4", "Delay mod", "Moves the delay, by as much as DlyM says."},
    {"Sampler", "i5", "Speed mod", "Moves the speed, by as much as SpdM says."},
    {"Sampler", "i6", "Grain mod", "Moves the grain length, by as much as GrnM says."},
    {"Sampler", "i7", "Spray mod", "Moves Spray, by as much as SpryM says."},
    {"Sampler", "L", NULL, "The left side."},
    {"Sampler", "R", NULL, "The right side."},
};

static const tModuleTip kLamps[] = {
    {ENVS "|DrumSynth|Operator", "*", "Gate", "Lit while it is gated or triggered."},
    {LFOS, "*", "Cycle", "Lit for the first half of each cycle, so it blinks at the speed it runs."},
    {"Mux*", "*", "Channel", "Lit beside the channel chosen at the moment."},
    {"*", "*", "State", "Lit while it is on: its gate, its pulse or its output is high."},
};
// *INDENT-ON*

#define COUNT_OF(a)    ((uint32_t)(sizeof(a) / sizeof((a)[0])))

static struct {
    tRectangle area;
    char       text[TIP_MAX];
}                          sCanvas; // notes §3: the last thing on the canvas that the pointer is over

static struct {
    bool   on;
    tCoord at;
}                          sHover;

static bool                sHere;
static double              sDueAt  = -1.0;
static const tG2Document * sDueDoc = NULL;   // whose frame is waited for: a host may have several editors open

// ── Finding the words ─────────────────────────────────────────────────────────────────────────

const char * tip_module_about(tModuleType type) {
    for (uint32_t i = 0; i < COUNT_OF(kAbout); i++) {
        if (strcmp(kAbout[i].module, gModuleProperties[type].name) == 0) {
            return kAbout[i].about;
        }
    }

    return NULL;
}

static bool row_fits(const tModuleTip * row, tModuleType type, tRoleKind kind, uint32_t index, const char * label) {
    static const char kLetter[] = {'i', 'o', 'p'};
    char              number[8] = {0};

    if (!synthlib_help_matches(row->module, gModuleProperties[type].name)) {
        return false;
    }
    snprintf(number, sizeof(number), "%c%u", kLetter[kind], index);

    if (synthlib_help_matches(row->key, number) || ((label != NULL) && (label[0] != '\0') && synthlib_help_matches(row->key, label))) {
        return true;
    }

    for (uint32_t i = 0; i < array_size_module_role_list(); i++) {
        const tModuleRole * role = &gModuleRoleList[i];

        if ((role->moduleType == type) && (role->kind == kind) && (role->index == index) && synthlib_help_matches(row->key, role->role)) {
            return true;
        }
    }

    return false;
}

static const tModuleTip * find_row(const tModuleTip * rows, uint32_t count, tModuleType type, tRoleKind kind, uint32_t index, const char * label) {
    for (uint32_t i = 0; i < count; i++) {
        if (row_fits(&rows[i], type, kind, index, label)) {
            return &rows[i];
        }
    }

    return NULL;
}

static const char * param_label(tModuleType type, uint32_t index) {
    uint32_t n = 0;

    for (uint32_t i = 0; i < array_size_param_location_list(); i++) {
        if ((paramLocationList[i].moduleType == type) && (n++ == index)) {
            return paramLocationList[i].label;
        }
    }

    return NULL;
}

// notes §2 - "Level #" becomes "Level 3": how many controls share the row, up to this one
static void name_numbered(char * name, size_t size, const char * pattern, uint32_t number) {
    const char * mark = strchr(pattern, '#');

    if (mark == NULL) {
        snprintf(name, size, "%s", pattern);
    } else {
        snprintf(name, size, "%.*s%u%s", (int)(mark - pattern), pattern, number, mark + 1);
    }
}

const char * tip_param_help(tModule * module, uint32_t paramRef, uint32_t paramIndex, char * name, size_t nameSize) {
    static const char * kKey[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    tModuleType         type   = module->type;
    const char *        label  = paramLocationList[paramRef].label;
    const tModuleTip *  row    = find_row(kParams, COUNT_OF(kParams), type, roleKindParam, paramIndex, label);

    if ((module->paramName[paramIndex][0][0] != '\0') && (paramLocationList[paramRef].type != paramTypeRadioEdit)) {
        snprintf(name, nameSize, "%s", module->paramName[paramIndex][0]);    // the user's own
    } else if ((type == moduleTypeKeyQuant) && (paramIndex >= 2u)) {
        snprintf(name, nameSize, "Key %s", kKey[(paramIndex + 2u) % 12u]);   // its first key is an E
    } else if ((row != NULL) && (row->name != NULL)) {
        uint32_t number = 1;

        for (uint32_t i = 0; (strchr(row->name, '#') != NULL) && (i < paramIndex); i++) {
            number += (find_row(kParams, COUNT_OF(kParams), type, roleKindParam, i, param_label(type, i)) == row) ? 1u : 0u;
        }

        name_numbered(name, nameSize, row->name, number);
    } else {
        snprintf(name, nameSize, "%s", (label != NULL) ? label : "");
    }
    return (row != NULL) ? row->help : NULL;
}

// What the face says it is set to. `shown`: a dial's own read-out
static void param_value(tModule * module, uint32_t paramRef, uint32_t paramIndex, const char * shown, char * text, size_t size) {
    const tParamLocation * at    = &paramLocationList[paramRef];
    uint32_t               value = module->param[gPatchDescr[module->key.slot].activeVariation][paramIndex].value;
    bool                   lamp  = (at->strMap != NULL) && (at->range == 2u) && (strcmp(at->strMap[0], at->strMap[1]) == 0);

    text[0] = '\0';

    if (at->type == paramTypePush) {
        return;
    }

    if ((at->type == paramTypeBypass) || (at->type == paramTypeEnable) || lamp) {
        snprintf(text, size, "%s", (value != 0u) ? "On" : "Off");
    } else if ((at->type == paramTypeRadioEdit) && (module->paramName[paramIndex][value % MAX_NUM_LABELS][0] != '\0')) {
        snprintf(text, size, "%s", module->paramName[paramIndex][value % MAX_NUM_LABELS]);
    } else if ((at->type == paramTypeToggle) || (at->type == paramTypeMenu) || (at->type == paramTypeCustomData) || (at->type == paramTypeRadioEdit)) {
        if ((at->strMap != NULL) && (value < array_size_str_map(at->strMap))) {
            snprintf(text, size, "%s", at->strMap[value]);
        } else {
            snprintf(text, size, "%u", value);
        }
    } else if ((module->type == moduleTypeSeqNote) && (at->type == paramTypeSlider)) {
        static const char * kNote[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

        snprintf(text, size, "%s%d", kNote[value % 12u], (int)(value / 12u) - 1);
    } else {
        snprintf(text, size, "%s", (shown != NULL) ? shown : "");
    }
}

// ── Saying them ───────────────────────────────────────────────────────────────────────────────

static void put_together(char * text, size_t size, const char * name, const char * value, const char * what) {
    snprintf(text, size, "%s%s%s\n%s", name, ((value != NULL) && (value[0] != '\0')) ? ": " : "", (value != NULL) ? value : "", what);
}

static bool canvas_wanted(tRectangle area) {
    tCoord at = {0};

    if (!tooltip_wanted(area)) {
        return false;
    }

    if (sHover.on) {
        at = sHover.at;
    } else {
        get_global_gui_scaled_mouse_coord(&at);
    }
    return within_rectangle(at, module_area());
}

static void canvas_keep(tRectangle area, const char * name, const char * value, const char * what) {
    sCanvas.area = area;
    put_together(sCanvas.text, sizeof(sCanvas.text), name, value, what);
}

void tip_canvas(tRectangle area, const char * name, const char * what) {
    if ((what != NULL) && canvas_wanted(area)) {
        canvas_keep(area, name, NULL, what);
    }
}

void tip_param(tModule * module, uint32_t paramRef, uint32_t paramIndex, const char * shown, tRectangle area, bool onCanvas) {
    char         own[TIP_NAME_MAX]  = {0};
    char         name[TIP_NAME_MAX] = {0};
    char         value[32]          = {0};
    const char * help               = NULL;

    if (!(onCanvas ? canvas_wanted(area) : tooltip_wanted(area))) {
        return;
    }
    help = tip_param_help(module, paramRef, paramIndex, own, sizeof(own));

    if (help == NULL) {
        return;
    }
    snprintf(name, sizeof(name), "%.24s / %.60s", module->name, own);
    param_value(module, paramRef, paramIndex, shown, value, sizeof(value));

    if (onCanvas) {
        canvas_keep(area, name, value, help);
    } else {
        tip_valued(area, name, value, help);
    }
}

void tip_mode(tModule * module, uint32_t modeRef, uint32_t modeIndex, tRectangle area) {
    const tModeLocation * at = &modeLocationList[modeRef];

    if (!canvas_wanted(area)) {
        return;
    }
    char                  key[8];

    snprintf(key, sizeof(key), "m%u", modeIndex);

    for (uint32_t i = 0; i < COUNT_OF(kModes); i++) {
        if (  synthlib_help_matches(kModes[i].module, gModuleProperties[module->type].name)
           && (synthlib_help_matches(kModes[i].key, key) || synthlib_help_matches(kModes[i].key, (at->label != NULL) ? at->label : ""))) {
            uint32_t value = module->mode[modeIndex].value;
            char     name[TIP_NAME_MAX];
            char     number[12];

            snprintf(name, sizeof(name), "%.24s / %s", module->name, (kModes[i].name != NULL) ? kModes[i].name : at->label);
            snprintf(number, sizeof(number), "%u", value);
            canvas_keep(area, name, ((at->strMap != NULL) && (value < array_size_str_map(at->strMap))) ? at->strMap[value] : number, kModes[i].help);
            return;
        }
    }
}

void tip_jack(tModule * module, uint32_t listIndex, tRectangle area) {
    static const char *        kSignal[] = {"audio", "control", "logic", "logic"};
    const tConnectorLocation * at        = &connectorLocationList[listIndex];
    bool                       isOut     = (at->direction == connectorDirOut);
    tConnectorType             type      = effective_connector_type(at->type, module->upRate);
    const char *               label     = at->label;
    uint32_t                   index     = 0;

    if (!canvas_wanted(area)) {
        return;
    }

    for (uint32_t i = 0; i < listIndex; i++) {
        index += ((connectorLocationList[i].moduleType == at->moduleType) && (connectorLocationList[i].direction == at->direction)) ? 1u : 0u;
    }

    if ((label != NULL) && ((strcmp(label, "-") == 0) || (strcmp(label, "--") == 0))) {
        label = NULL;    // joined to a dial, not named
    }
    const tModuleTip *         row       = find_row(kJacks, COUNT_OF(kJacks), module->type, isOut ? roleKindOutput : roleKindInput, index, label);
    char                       own[40]   = {0};
    char                       name[TIP_NAME_MAX];
    char                       kind[32];

    if (row == NULL) {
        return;
    }
    name_numbered(own, sizeof(own), (row->name != NULL) ? row->name : ((label != NULL) ? label : (isOut ? "Out" : "In")), index + 1u);
    snprintf(name, sizeof(name), "%.24s / %s", module->name, own);
    snprintf(kind, sizeof(kind), "%s %s", ((uint32_t)type < COUNT_OF(kSignal)) ? kSignal[type] : "", isOut ? "output" : "input");
    canvas_keep(area, name, kind, row->help);
}

void tip_lamp(tModule * module, tRectangle area) {
    if (!canvas_wanted(area)) {
        return;
    }

    for (uint32_t i = 0; i < COUNT_OF(kLamps); i++) {
        if (synthlib_help_matches(kLamps[i].module, gModuleProperties[module->type].name)) {
            char name[TIP_NAME_MAX];

            snprintf(name, sizeof(name), "%.24s / %s", module->name, kLamps[i].name);
            canvas_keep(area, name, NULL, kLamps[i].help);
            return;
        }
    }
}

void tip_meter(tModule * module, tVolumeType type, tRectangle area) {
    char name[TIP_NAME_MAX];

    if (!canvas_wanted(area)) {
        return;
    }

    switch (type) {
        case volumeTypeSequencer:
            snprintf(name, sizeof(name), "%.24s / Step", module->name);
            canvas_keep(area, name, NULL, "Shows which step is playing.");
            break;

        case volumeTypeCompress:
            snprintf(name, sizeof(name), "%.24s / Gain reduction", module->name);
            canvas_keep(area, name, NULL, "How many dB the sound is being turned down by at the moment.");
            break;

        default:
            snprintf(name, sizeof(name), "%.24s / Level", module->name);
            canvas_keep(area, name, NULL, "How loud the signal is here. Red means it is clipping, or about to.");
            break;
    }
}

void tip_valued(tRectangle area, const char * name, const char * value, const char * what) {
    if ((what != NULL) && tooltip_wanted(area)) {
        char text[TIP_MAX];

        put_together(text, sizeof(text), name, value, what);
        tooltip_at(area, text);
    }
}

void tip_at(tRectangle area, const char * name, const char * what) {
    tip_valued(area, name, NULL, what);
}

void tip_cover(tRectangle area) {
    if (tooltip_wanted(area)) {
        tooltip_cover();
    }
}

// ── The frame ─────────────────────────────────────────────────────────────────────────────────

void tips_hover(bool on, tCoord at) {
    sHover.on = on;
    sHover.at = at;
}

void tips_begin(bool here) {
    tCoord at = sHover.at;

    if (!sHover.on) {
        get_global_gui_scaled_mouse_coord(&at);
    }
    sHere           = here || sHover.on;
    sCanvas.text[0] = '\0';
    tooltip_begin(sHere, at, get_time_ms() / 1000.0);
}

void tips_canvas_done(void) {
    tooltip_cover();    // what SynthLib's buttons said for themselves
    tooltip_at(sCanvas.area, sCanvas.text);
}

static bool busy(void) {
    return gContextMenu.active || synthlib_popups_modal_active() || (gDeviceOpInProgress > 0) || palette_drag_active()
           || gSplitView.dragging || pane_scrollbar_dragging() || gModuleDrag.active || gCableDrag.active;
}

void tips_render(void) {
    if (!sHere) {
        sDueAt = (sDueDoc == gDoc) ? -1.0 : sDueAt;    // another window's wait is left alone
        return;
    }

    if (busy()) {
        tooltip_cover();
    }
    tooltip_draw(get_render_width() / gGlobalGuiScale, get_render_height() / gGlobalGuiScale, 0.0);

    double due = tooltip_due();

    sDueDoc = gDoc;
    sDueAt  = (due >= 0.0) ? ((get_time_ms() / 1000.0) + due) : -1.0;
}

double tips_wait(void) {
    return ((sDueAt < 0.0) || (sDueDoc != gDoc)) ? -1.0 : fmax(0.0, sDueAt - (get_time_ms() / 1000.0));
}

bool tips_typed(unsigned int typed) {
    if (ctrl_modifier_held() || cmd_modifier_held() || !tooltip_key(typed)) {
        return false;
    }
    save_tooltips(tooltip_on());
    synthlib_request_redraw();
    return true;
}

#ifdef __cplusplus
}
#endif
