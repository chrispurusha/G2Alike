# g2Plugin.c notes

The longer comments from `g2Plugin.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. file scope

EVERYTHING ABOUT "G2Alike" THAT A PLUG-IN FORMAT NEEDS TO KNOW, and nothing about any format.

This file is the whole of what used to be g2Vst3.cpp's G2-specific half - ten parameters, a patch
path, notes, and a canvas to draw. The VST3 plumbing that surrounded it, and the Audio Unit
plumbing that would have had to be written a second time beside it, are now in SynthLib's
plugin/ folder and are shared. `./do-plugin au` and `./do-plugin vst3` compile this identical file.

It is C, and so is SynthLib's descriptor, so nothing here needs C++ or Objective-C: the two
places that do - a VST3 vtable and a Cocoa view - are on the other side of the seam.

EVERY INSTANCE IS ITS OWN G2 (2026-09-11). Each one owns a DOCUMENT - the application's whole
state for one G2, four slots of patch included, since performance mode needs all four - and claims
an ENGINE of its own. Both are chosen per thread (globalVars.h, soundEngine.c), so every callback
below starts by selecting its instance: the host calls from its UI thread and from as many audio
threads as it likes, and two tracks of G2Alike can be rendering at the same moment.

Until then the engine and the database were plain globals, and two copies in one project fought
over them. The engine plays the SELECTED slot, as the application's does; playing a whole
performance is still to come (see sound_engine_bind_slot()).

## 2. `gProcessorUid`

THESE BYTES MAY NEVER CHANGE. A host remembers a plug-in by them, so a project saved against this
build must find the same numbers next time or it reopens with an empty slot.

They are the same two ids g2Vst3.cpp declared as FUIDs, written out as bytes. A VST3 FUID built
from four uint32s lays each one out big-endian on every platform except Windows, which is what
makes 0x7D14B03C the four bytes 7D 14 B0 3C - so this is the identical plug-in to a host that
already knows it, not a new one.

## 3. `G2_MORPH_AFTERTOUCH`

WHICH MORPH GROUP THE G2 WIRES EACH PHYSICAL CONTROL TO (midiInput.c's MORPH_GROUP_*), and
therefore which of parameters 0-7 a MIDI control should drive. The G2 hard-wires its wheels and
pedals to particular morph groups - morphStrMap in moduleResources.h names them - and those groups
are already parameters, so most of the table below maps a control onto a parameter that exists
rather than inventing one. Only pitch bend needs a parameter of its own, having no morph group.

The wiring is in the table's midiControl column; this one is named because the poly-pressure path
does not go through the table - see g2_poly_pressure().

## 4. `level_db()`

A MORPH DOES NOT REACH THE AUDIO THREAD BY ITSELF, and morphSnapshotDirty is how the plug-in copes.

sound_engine_set_morph() only records the position. Unlike pitch bend, which the audio thread
reads directly, a morph is folded into the parameter SNAPSHOT, and that snapshot is only rebuilt
by sound_engine_update_from_patch(). The standalone editor rebuilds it on every redraw, which is
why moving a morph there requires asking for one - and why its mod wheel response is capped at the
frame rate, since a full canvas repaint sits between the wheel and the sound.

A plug-in cannot borrow that arrangement: it has to work with the editor window closed. So the
rebuild is the plug-in's own to schedule - see §14 for where it happens now.

A FLAG RATHER THAN REBUILDING ON THE SPOT. A setter can be called from anywhere: a host's generic
panel is on its UI thread, automation is on the audio thread, and poly pressure is on the audio
thread. Rebuilding wherever the setter happens to land would put a database walk and a node build on
whichever of those it was. So every setter merely sets this, and one thread acts on it. Per instance,
since each has its own snapshot.

## 5-6. `default_patch_path()` and `load_patch()`, removed 2026-09-16

NOTHING LOADS A PATCH BY ITSELF ANY MORE (CT: "We shouldn't be loading the last loaded patch
file"). Both functions are gone, and with them the whole startup chain: the path the host had
restored with the project, `$G2_PLUGIN_PATCH` and the older `$G2_VST3_PATCH`, and the fixed
`~/Documents/G2Alike/plugin.pch2`. An instance comes up on the empty patch g2_create() makes, in
all four slots, and a patch arrives only through File > Open Patch File...

WHY, AND WHAT REPLACES IT. Storing a path made a project's sound depend on a file that could move,
change or vanish underneath it - and reopening a project silently reloaded whatever was at that
path now, which is not the same thing as restoring what was saved. The replacement is for the host
to store the patch DATA, which is the next piece of work; until it lands, a reopened project is
honestly empty rather than wrong. The numbers are left as a gap so the remaining markers resolve.

What was here, for the record: the chain above in priority order, and a note that the built-in
compiled-in patch it replaced had itself been a scaffold from before the plug-in had an editor.

## 7. in `g2_set_active()`

THE CHAIN IS RESOLVED HERE, not when the patch was read. sound_engine_update_from_patch()
returns immediately while the engine is inactive, so calling it at initialize() time -
which is the obvious place, and where this used to be - silently did nothing and the
plug-in rendered silence from a perfectly good patch.

## 8. in `g2_process()`

EACH NOTE AT ITS OWN SAMPLE. The block is rendered up to a note's offset, the note is started,
and the render carries on from there - so a note lands where the host put it rather than at the
start of the block, which at 512 frames and 44.1 kHz was up to 12 ms early. The engine takes
queued notes one per internal sample, so a chord still spreads over consecutive samples.

TWO OUTPUT BUSES (2026-10-07, CT): "Out 1/2" and "Out 3/4", the G2's two pairs of sockets, so a DAW can
route a patch's Out 3/4 (ChorusSaw's chorus, a drum voice) to its own track. The engine renders four
channels; the second bus is written only where the host gave it buffers. The VST3 has both; the Audio
Unit had Out 1/2 alone until SynthLib's AU wrapper rendered every output element (2026-12-20), and since then
offers every bus too, each as real buffers (not yet tried in a host).

EIGHT SINCE 2026-10-11 (CT: drum and percussion voices need their own DAW channels): Out 5/6 to Out 15/16
are destinations a 2-Out has only in the engine (sound-engine-notes §217), and each is a bus of its own,
on by default like Out 3/4. The engine renders sixteen channels here and runs its output stage only up to
the last pair a patch uses, so the unused buses cost a copy of silence.

A SIDE-CHAIN AS IN 1/2 (2026-10-08). "In 1/2" is an aux input bus, off by default - GenBridge's shape,
because an instrument with a MAIN input makes a host look for a source and refuse it when there is
none. Live fills it from another track's side-chain chooser (GenBridge findings 2026-09-09: an audio
track carrying the source; a MIDI track's chooser does not offer Ext. In). `render_span()` hands the
engine each chunk's slice of it with `sound_engine_set_input()`; a patch's 2-In or 4-In reads it
(sound-engine-reference §37). In 3/4 stays silent. The Audio Unit has the same input element, pulled
by SynthLib's AU wrapper as for an effect; `auval` passes with it.

## 9. `g2_note_on()`

THROUGH THE SHARED NOTE STACK, NOT STRAIGHT TO THE ENGINE. The engine is monophonic, so releasing
a note has to fall back to whatever is still held or legato playing breaks - hold D, play F, let F
go, and the D under your finger must come back rather than the sound stopping. noteStack.c is the
application's own logic, moved out of midiInput.c so both get it from one place.

OMNI, AND AT ITS OWN SAMPLE: the channel is ignored, and the note waits in the instance's queue
until g2_process() reaches its offset (2026-09-11; it used to land at the start of the block).

## 10. `G2_STATE_HEADER`

UPDATED 2026-09-14: the record also carries the editor's mouse mode - `dialmode=` (Rotary 0, Vertical 1,
Horizontal 2). Same header: an older build skips the new key.

UPDATED 2026-09-16: AND THE VOICE/FX SPLIT - `split=`, one barPosition per slot, comma separated. This
REVERSES the 09-14 decision that used to stand here ("the split is NOT in the record: it is the patch's
own"), on CT's call: the divider is patch data, so a project reopened in the host came back with the
divider where the FILE said rather than where it was left. It is applied LAST in g2_set_state() (§11). A
missing key, or a slot the list does not reach, is -1 and leaves the slot's own alone, so a project saved
before this change opens as it always did.

`split=` IS INTERIM, and knowing that should stop it growing roots (CT, 2026-09-16): barPosition is part
of the patch, so once the host stores the patch DATA the divider is restored with it and this key goes.
It exists because the patch data is not stored yet and the divider was being lost in the meantime.

UPDATED 2026-09-15, REMOVED 2026-10-04: the engine's drone mode was `drone=0|1` here; the engine now decides per
patch whether voice 0 runs at rest (sound-engine-notes §206), so the key is no longer written, and a record
that still carries it is read past like any other key this build does not know.

NO FILE NAMES AT ALL SINCE 2026-09-16 (CT). The record used to identify each slot's patch by PATH -
`perf=` in performance mode, otherwise `slot0=`..`slot3=` - and g2_set_state() reopened them, so a
project came back playing whatever was at those paths now. That is gone. The record carries editor
state only:

```
    G2Alike state 2
    perfmode=0|1
    selected=0..3
    dialmode=0|1|2
    split=<slot0>,<slot1>,<slot2>,<slot3>

```
The header stays at 2. A record written before the change still carries `perf=`/`slot0..3=`, and
parse_state_line() simply does not know those keys any more, so they are skipped exactly as a
future key would be by an older build - which is precisely the wanted behaviour: an old project
opens empty rather than reloading its file.

EDITS NOT SAVED TO A FILE ARE STILL NOT STORED, and now neither is anything else about the patch.
Storing the patch DATA is the next piece of work; the point of doing the removal first is that a
reopened project is honestly empty instead of confidently wrong.

THE PATCHES ARE IN THE RECORD SINCE 2026-09-17 (CT). After the settings lines come `perfname=` (the
performance's name, which its image lacks) and a last line `data=<n>`, followed by exactly n bytes: the
whole instance as a .prf2 image (write_perf_to_memory()) - all four slots with their dividers, the
performance settings and global knobs. So a reopened project sounds as it was left, edits included, and
`split=` is no longer written (it is still read, and applied only to a record with no data). The record
is built when a host asks its size and the same bytes are handed over by the write that follows
(`stateRecord`), so the performance is serialised once per save. Header still 2: an older build reads the
settings lines and stops at `data=`, which it does not know, and its strtok simply meets binary it
ignores - it opens the project empty, as it did before.

THE OLD BARE-PATH FORMAT IS READ AND IGNORED: a blob without the header held nothing but a path, so
there is nothing left in it to restore. NO TERMINATOR IS WRITTEN: the blob's length is its length.

## 11. in `g2_set_state()`

THE RECORD REPLACES WHAT THE INSTANCE HOLDS. A host restores state into a fresh instance, but
also into a live one when a preset is recalled, so what was there before must not survive: every
slot goes back to the application's new empty patch before anything in the record is applied.

THE REMEMBERED PATHS ARE CLEARED WITH THEM (2026-09-16). gSavedPatchPath/gSavedPerfPath are what
File > Save writes back to, so leaving a restored path in place while loading nothing would aim
Save at a file whose contents were never read - one keystroke from overwriting a real patch with
an empty one.

THEN THE SAVED PATCHES (2026-09-17): the record's .prf2 image is parsed into all four slots
(g2_plugin_parse_perf_image()), and `perfname=` restores the name. perfmode/selected are applied after
it, since parsing a performance sets performance mode.

ORDER STILL MATTERS, for a different reason than it used to. init_patch() sets barPosition to
SPLIT_POS_MAX, so `split=` has to be applied after the slots are made or the empty patch overwrites
it a moment later. It is no longer a race against the .pch2, because no .pch2 is opened here.

## 12. `g2_create_view()`

THE EDITOR IS THE APPLICATION'S OWN CANVAS, not a second renderer. g2View.m is the NSView, g2Draw.c
draws the frame by calling render_modules() / render_cables(), and the menu bar is the
application's too - so the editor has File, Settings, Controls, Tools, View and Help.

What made that possible was moving the drawing behind a render backend: the application reaches
its window through GLFW, which creates and owns one, while a plug-in is handed an NSView the HOST
owns and GLFW has no "adopt this existing NSView". gfx_attach_window() takes the host's view,
SynthLib's utilsGraphics.c is the only thing that draws, and the same canvas code serves both.

## 13. in `g2_editor_width_save()`

900 points wide, and the height follows the ratio the application locks its own window to
(TARGET_FRAME_BUFF_WIDTH : TARGET_FRAME_BUFF_HEIGHT, 2560:1440).

THE LOCK IS WHAT COMPLETES THE SCALING. gGlobalGuiScale is derived from WIDTH alone, so on its
own a taller window would simply uncover more rows rather than drawing the patch larger. The
application never shows that because its window cannot be made taller without also becoming
wider. Below 640 the module text stops being legible; there is no maximum, since everything
scales.

## 14. `rebuild_worker()`

THE REBUILD IS NOT THE AUDIO THREAD'S WORK. It was, until 2026-09-18: render() folded any moved morph
into the snapshot at the top of the block. Two things are wrong with that. The build walks the patch
database and builds nodes - and since the per-voice Vel and Keyb tables arrived (reference §26.2) it
builds up to 96 of them per moved node, about 3.6 ms in a Debug build, against a block budget that is
often nearer 1 ms. And it takes gParamsWriteMutex, which the editor's thread also takes on every
frame, so the audio thread could be made to wait on a repaint.

So a thread per instance does it instead. It selects the instance's document exactly as every host
entry point does (enter()), and the audio thread is left with what it had before: a seqlock read of
whatever snapshot is current.

IT POLLS RATHER THAN BEING SIGNALLED, at G2_REBUILD_POLL_US. Signalling would mean a condition
variable, and the threads that set the flag include the audio thread - automation and poly pressure
both land there - so signalling would put a lock back on the path this change exists to clear. A
morph therefore reaches the sound within one poll, which at 4 ms is already quicker than the
standalone editor's own route to it (a full canvas repaint, so one frame).

STARTED AND STOPPED WITH THE AUDIO, and joined rather than detached: the worker holds this instance's
document and engine, and g2_destroy() frees both. terminate() and destroy() stop it too, in case a
host never called setActive(false).

OFFLINE THE BLOCK DOES IT ITSELF (2026-12-30): `render_span()` calls `carry_changes()` first. A bounce runs many times faster than
real time, so 4 ms of the worker's was a fifth of a second of music, and no two bounces were alike. `changeLock` keeps the two apart.

## 15. The Samplers in a project (`build_state_record()`)

A project keeps the whole instance as a performance image, and asks for the one with what only the engine
has (patchWrite.c notes §3): engine-only modules, a 2-Out on Out 5/6 and above, and each Sampler's file as a
`Sample=` line in the image's own header - so a project's image and a .prfx file are the same bytes, read
back by the same `perf_engine_only_header_apply()`. CT: "We could use the new pchx".

## 16. The database lock, and the log (2026-10-11)

THE ENGINE'S BUILD READS THE PATCH DATABASE and must hold its read lock while it does (soundEngine.c says
so where it builds). The application builds inside its frame, which holds it. The plug-in did not, anywhere:
the rebuild worker (notes §14) built from its own thread while the editor's File > Open, or the host's
set_state() on its thread, cleared and refilled the same slots. Now every build here goes through
`update_from_patch_locked()` (or takes the lock around the call in g2Draw.c), and the writers take the write
lock around what they clear and fill - but not around parse_patch(), which takes it itself (the lock is not
recursive), while parse_perf() does not and so is called inside it.

THE LOG is SynthLib's file-gated one: `touch /tmp/g2alike-log` (Windows: %TEMP%\g2alike-log), and lines go to
/tmp/g2alike.log, on and off within a second with no reload. It records every NaN repair the engine makes
(sound-engine-notes §218) with the module that caused it - the trace to ask for when an instance goes silent.

## 17. Both modes' slots in a project (2026-10-11)

The G2 keeps a set of four slots for Patch mode and another for performance mode and swaps them when the mode
changes (slotSets.c notes §1), and so does an instance now. A project keeps the set in use as before (`data=`)
and the other set's image straight after it, its length in an `other=` line and its performance's name in
`othername=`, both before data=. A build from before this reads data= and stops at its length, so it still
opens such a project - with the other set left out. A record without them leaves the other mode empty.


## 18. The host's tempo and transport drive the master clock (2026-11-16, a Logic user's report)
The plug-in used to ignore the transport, so a Clock Generator on Master, and every Clk-synced module, ran at the
patch's own master clock whatever the DAW did - in every host, not only Logic. Receiving MIDI clock does not help: a
host sends a plug-in no clock bytes. Now the descriptor asks for the transport (`wantsTransport`), and each block
hands the engine the host's tempo, play/stop and song position for the instance's own document
(`sound_engine_set_host_clock()`, sound-engine-notes §228): the master clock runs at the host's tempo, exactly (not
rounded to whole BPM as the G2's own clock is), stops and goes back to the top when the host stops, and while it plays
is locked to the song position, so it stays on the DAW's grid through loops and jumps. A host that says nothing
leaves the patch's own master clock in charge, as before.

## 19. The editor resizes freely (2026-11-16, a Logic user's report)
In an Audio Unit host the editor could not be resized at all - SynthLib's AU view never told the host it was
resizable (its notes §3) - so its text was small with no way to enlarge it short of zooming the module area, which
leaves the menu and top bar as they are. Now it resizes in every host, and `editorFreeAspect` frees its shape: the
width scales everything (menu, top bar, modules), the height shows more or less of the patch.

## 20. Pitch bend at its own frame (2026-11-16)
Each pitch-bend value a block brings is played at its own frame (paramPoints, SynthLib synthlibCtlPoints.h): the
render stops at each point, the bend is set, and the render goes on. Without it a host hands over only a block's last
value, so a fast bend moved once a block - 3 to 10 ms apart in Live - as in the AllAlike plug-ins until the same day.
The morphs are not taken per frame: a morph reaches the sound through a snapshot rebuild on another thread (§14),
milliseconds long and behind a lock the editor shares, so no frame could time it; more points would only queue more
rebuilds. Every other parameter settles at a block's last value, as before.

## 21. The output levels (2026-12-12)

Out 1/2, as handed to the host at the end of each block, go into the instance's SynthLib tap, which its editor's top
bar draws as an oscilloscope and two meters (g2Draw notes §18, topbarRender notes §7).

## 22. Program changes (2026-12-29)

Program is a parameter flagged SYNTHLIB_PARAM_PROGRAM, which is how each wrapper hands over a MIDI program change; Bank is on
controller 32, the G2's own bank select. The audio thread only asks, at the change's own frame; `rebuild_worker()` loads
(programBanks.c finds the file, `g2_plugin_change_to_file()` changes to it), about 15 ms. Notes from the change's frame on are
held until then and go to the new sound. Rendering offline the audio thread waits instead, so a bounce has them in place.

**A host sends parameter values again whenever it likes**, and one of those must never put a bank's patch over a project's own:
- a program equal to the last one asked for does nothing, edits and all, as in AllAlike's plug-ins. The last one is in the project
  (`bank=`, `program=`);
- until a program change comes, both parameters stand at G2_NO_PROGRAM, between two programs. No MIDI value can be that, so it is
  ignored whenever a host sends it back.

`tails=` is the instance's Patch Change Tails; the preference is what a new instance starts with.

## 23. Every controller reaches the patch (2026-12-30)

A VST3 host gives a plug-in no controllers, only parameters mapped to them, so there is one hidden parameter for each of 0-119 (SynthLib's
synthlibCcIn.h), beside the wheel, pedals and bend that have their own. The Audio Unit goes the same way. `controller_moved()` takes each:
- a CtrlRcv hears it, on This, Keyb and channel 1. **The host does not say which channel a controller came on**, so a CtrlRcv set to another channel hears nothing;
- a dial the patch assigns it to moves, in each slot the keyboard plays: value x count / 128, in the active variation, as on the instrument. The worker does it (`controllers_to_dials()`), since it takes the database lock. The dial counts as
  edited, and goes into the project;
- 70 chooses the variation, value / 16;
- 96 and 97 are the global wheels. 1, 11, 18, 19, 64, 70, 96 and 97 are the G2's own (`cc_is_reserved()`): an assignment to one is not heard;
- MIDI Learn takes the last one, as in the application.

**A host sends parameter values again whenever it likes**, so one with the value it had is not a message, they reach the patch only through
the audio side (SYNTHLIB_PARAM_EVENT), and each rests between two values
(SYNTHLIB_CC_IN_REST), which no controller can send. Each value in a block is taken at its frame, so a button pressed and released within one is heard. A CtrlRcv therefore does not see a controller repeated at the same value.

In the first 0.3 s of a patch, while the engine settles, a controller is lost to a CtrlRcv.

## 24. Resting while silent (2026-12-30)

After G2_REST_SECONDS with nothing going in and nothing coming out, `render_span()` asks the engine to rest in place of a render (soundEngine notes §246).
The engine refuses for any patch that can sound by itself. A note, a controller, sound at an input, or an edit wakes it in the same block.

## 25. Bypass and Keep Wheel (2026-12-30)

`wantsBypass` is SynthLib's own switch: the effect passes its input, the instrument is silent. Keep Wheel (off) says whether a project opens with the mod wheel where it was saved or at rest, as in
AllAlike's plug-ins; pedals and sustain always open at rest.

## 26. G2Alike Effect (2026-12-30)

A second plug-in in the same binaries (`aufx G2fx CPur`, its own VST3 ids) whose main input is In 1/2. All else is the same, notes included. It opens on a
2-In wired to a 2-Out in the FX area, where a patch plays with no key (`effect_start_patch()`), with the patch Volume at full. That pair plays 0.6 of what goes in (reference §37), so the
effect's output is raised by 1 / 0.6 and an empty patch passes sound as it came: -15.0 dB in, -15.0 dB out.

`aufx` and not `aumf`, which auval suggests for one that takes MIDI: Logic puts an `aumf` in an instrument slot, not on a track.

## 27. A program change and the project (2026-12-30)

A program change is loaded by the worker. A host may save, or load a project, in between. The worker, `g2_get_state()` and `g2_set_state()` take `changeLock`: a save applies the
waiting change first, and a load cancels it.

## 28. Two editors, one menu (2026-12-30)

SynthLib has one menu, shared by every editor in the host process. `g2Input.c` keeps which document opened it: a click in another editor closes it, and only its own editor draws it or acts on it.

## 29. What the patch sends by MIDI (2026-12-30)

The engine keeps what NoteSend, CtrlSend, PCSend, Automate and NoteZone send (sound-engine-notes §251) in a list. `send_midi()` hands it to the host through SynthLib after each stretch of rendering, after
each note, and at the start of a block for what a turned dial sent in between. Each message keeps its frame. The VST3 sends it on its "MIDI Out" bus, a program change as the SDK's program change event, and
the Audio Unit through the host's MIDI output callback. `tools/vst3host --midi-test` and `tools/auhost --midi-test` print it.

## 30. Opening patch

A new instrument instance opens A001 from the configured local patch bank if available. A missing or unreadable patch leaves the new patch in place. The effect keeps its input-to-output routing, and host project state replaces the opening patch on recall.
