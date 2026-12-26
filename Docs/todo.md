G2Alike TODO

Things to do. ONE LINE PER ITEM - keep it that way.
Measurements, reasoning and completed-work narrative do NOT go here.
Built-but-unchecked work goes in to-test.md.

General (priority order)
- USB: an idle read whose cancel is not confirmed within 500 ms (USB_CANCEL_DRAIN_MS) is abandoned and counted as a disconnect, so the link drops once for about 5 s soon after most connections, and "leaking transfer" is logged at quit (usbComms notes §87, 2026-12-22) - try one standing read that is never cancelled, as the Windows build has (win_read())
- USB: the read abandoned there still points at usb_bulk_transfer_sync()'s stack and the caller's buffer, so a late reply writes over whatever is there by then - give the transfer its own memory (usbComms notes §87)
- Offline Edits dialog: the recovery file's path runs past the dialog's right edge, and the canvas and topbar behind it are blank (2026-12-22)
- Releases and check-ins to GitHub by script (CT 2026-12-22): needs `gh` installed and signed in, and a decision on which repos and whether on request or every time
- Tails (CT 2026-12-03): on a patch/performance change, let the old sound's voices release and its delays/reverbs ring out instead of cutting; one global on/off, on by default; drop the tail once silent. As the AllAlike synths do (e.g. TiAlike `tiPlugin.md` §19: a second engine copy rendering beside the new sound); here an engine per slot, so the old slot engine's state would need copying
- MPC plug-in (CT 2026-11-14): see AllAlike's todo - the G2Alike plug-in is the heaviest candidate (engines per slot, the canvas editor); consider it only after an Alike works there
- SOUND_ENGINE_MAX_ENGINES as a build setting (#ifndef), so G2AlikeMaths callers reserve fewer engines - ModAlike reserves 738 MB of zero-fill for 128 (owner: to-do, 2026-11-13)
- SynthLib move to same level as the various projects, under "GitHub" in my case. Installation instructions would need to follow. Used commonly by all siblings, so library build would need to work for all siblings. So many siblings now, it's difficult to handle. We might potentially go for Link Time Optimisation / dead code removal for all siblings. -dead\_strip and -flto options on MacOS? Would they work? Worth doing or not? In progress: Docs/synthlib-shared-checkout-plan.md
- Topbar prev/next patch buttons beside the displayed patch name, stepping through the patch browser's current order and selection (category, alpha/numeric, bank and position). Consider moving to similar presets model as per Pulse2Alike, but might not be as easy with G2Alike, due to size of data per patch. Investigate that?
- ClkGen wired straight to an Out with nothing in its Reset is silent through the library; sounds once Reset has a cable. Find out whether real patches can meet it
- CPU: patches that sound at rest run every assigned voice (sound-engine-notes §238, §239): 13 Dist Activity about 30% of a core at half rate; S4 pattern seq's voices are identical and could run as one
- CPU: skip the engine's per-frame rebuild when nothing it reads has changed - now about 20-75 us a frame (sound-engine-notes §234), so little is left to gain; it needs an edit counter bumped at about 65 direct writes, and a missed one plays stale audio silently
- Engine readouts answer for the selected slot only (low priority: the canvas shows only that slot; G2AlikeMaths has its own wrappers) (SE_LOCAL): sound_engine_module_meter/_led, voice_count, voices_sounding, meters_dirty - in a performance the other slots' meters, LEDs and voice counts cannot be read; G2AlikeMaths wraps each per slot in additions/ - give them a slot argument
- Front panel wheels and pitch stick in the plug-in: write their moves to the host's morph and bend parameters, so they can be recorded (frontPanel notes §15)
- Several G2s: one per running copy (Docs/multi-g2-design.md §0) - claim the first free G2 and follow its port path, a name cache per G2 (by Synth Name), a per-process backdoor path, File > New Window (open -n), the G2's name in the title
- Copy and paste between copies of G2Alike: put a copied selection on the system pasteboard too
- OscShpB Pulse at exactly +-1 (reference §6.7): try OscA-OscD's narrow-pulse law (§6.3b), which predicts the -41 dB measured on the G2
- Building blocks (Docs/building-blocks-design.md): offer a block's knob and MIDI CC assignments when it is inserted; rename, regroup and delete from the panel
- Remove any irrelevant items from topbar when running as a plug-in. Tempo can stay, displaying tempo from host.
- Plug-in GUI costs audio: BCHydro_DZLW (perf 1:2, G2 Backups on iCloud) broke up on CT's Intel Mac in Ableton with the editor open, fine once it was closed (2026-10-12); the editor also turned very sluggish earlier that day, possibly on toggling Half Rate, VST3 only - meter frames no longer rebuild the engine (g2Draw.c notes §17, 2026-10-16); if it still breaks up, measure with G2_PLUGIN_FRAME_STATS, then the remaining candidates: meter gate (off on purpose, g2View.m notes §17), render caching
- Validate the last three Modelled modules (163 of 166 sounding modules Confirmed, 2026-10-26): CtrlRcv and NoteRcv need MIDI into the G2 (neither USB MIDI Device port reaches it; the Elektron TM-1 route was disconnected), Device needs the wheel and pedals moved on both
- The one-session Bypass/On-Off sweep over every module type, and the open aspects engine-module-status.md lists (envelope KB/Reset, LFO A RndSt/Rnd and Mono, LfoShpA Rst, Random Edge glides, RndTrig Prob, SeqCtr Trig, DlyStereo LP/HP)
- Module aspect audit: one state per aspect in engine-module-status.md - Docs/module-aspect-audit-design.md; step 1 built, step 2 done for oscillators, filters, envelopes, LFOs, mixers (379 of 773 aspects, 2026-10-11); next the remaining groups, then step 3. The generator skips the Special group (the Sampler) and warns about its kEvidence row - include it
- VST3 plug-in went silent after a patch change until the DAW restarted (CT) - two causes fixed 2026-10-11 (a NaN surviving in the output stage or a module's state, now repaired: sound-engine-notes §218; the plug-in building the engine without the database lock: g2Plugin notes §16). If it happens again: `touch /tmp/g2alike-log` and read /tmp/g2alike.log
- Audio input in the application: an input device in Settings > Audio feeding sound_engine_set_input() (the engine and the plug-in's side-chain have it since 2026-10-08, reference §37)
- Effects version of the plugin, for audio processing: a second descriptor (aufx, its own VST3 UIDs, MIDI in kept) whose main input is In 1/2 - GenBridge's two-variant pattern
- Control rate (notes §203): EnvFollow, PitchTrack and ZeroCnt not up-rated run at 24 kHz on the instrument with their 96 kHz words (times fourfold) - measure one on the G2 (EnvFollow fed by an LFO, release time un-up-rated vs up-rated) before following it; no stage patch uses them
- Any place-holder engine guesses we made, to be swept up by usual methods e.g. capturing audio etc.
- CPU bandwidth optimisations and/or multi-core threading as below.
- CPU: a silent patch still costs most of a sounding one (2026-12-14, G2AlikeMaths at 48 kHz: one-oscillator patch 32 us a block silent against 52 with a note; with an FX-area Reverb 59 against 72; sound-engine-notes §229). Sleep the plug-in after 3 s of silent output, as AllAlike's synths (Sn2Alike sn2Plugin notes §22) - proposed rule, owner to confirm: only while, in every slot, no key is held, no voice sounds, no drone voice runs (gVoice0Free), and the FX area holds nothing that can start a sound by itself (LFOs and ClkGen, Random, sequencers, logic Delay/Pulse/counters, 2-In/4-In/FX-In); voice-area generators do not count, since the engine already stops rendering finished voices (notes §174, §175). Wake on any note, parameter, patch or snapshot change and on the host transport starting; keep master_clock_advance() running while asleep
- DEFERRED (owner, 2026-10-04) - voices across several threads: a self-playing patch keeps all its voices sounding (18 Unreal Dreams, 32 voices, ~130% of one core in the Debug app at 48 kHz/256) and today every voice runs on ONE worker. Shape: two or three voice workers each rendering a share of the voices, synchronised every sub-block (~32 samples, 0.33 ms at 96 kHz) with note events and allocation applied on those boundaries (the G2 itself quantises keys to its 24 kHz tick), partial sums added by the FX pass (sound-engine-notes §202, §207)
- Performance Hold switch in the engine: read from the performance since 2026-10-11 (protocol notes §26, gPerfSettings.slot[].holdEnabled) but nothing uses it - a slot with Hold on keeps its notes sounding after key-up, as a sustain pedal held for that slot alone
- Byte-identical saves (low priority - content already survives, 2026-10-11): the G2 clears the module record's six `unknown1` bits when it stores an older-format patch; the editor keeps them as read - decide whether to clear them on save as the G2 does
- Byte-identical saves: the G2 returns cables and controller assignments in its own order (same sets); work out its ordering rule and write them that way
- DevineMix pushed with slot D selected came back from the G2 with slot A selected - check whether the performance push should select the file's slot
- Performances still silent in the engine: G203 Dabei 1.2 (slot A: "Chain too long, or it loops back on itself") - find what it lacks (Laika and BeatBox fixed 2026-10-12, sound-engine-notes §222-225, protocol notes §29)
- NoteSend to a NoteRcv on This reaches it a block late rather than on the sample (sound-engine-notes §225) - carry it in the note queue's timing if a sequenced patch is heard to drag
- Buses between slots (sound-engine-notes §222, §223): whether the G2 delays the bus between slots; slots on different graph rates; a 4-Out to Bus feeding a 4-In from Bus in its own slot
- Performance renders are not repeatable between loads (offline RENDERWAV of the same .prf2 differs run to run), and a slot's graph may survive into the next performance (Laika rendered in a batch after others while a fresh load was silent) - find what starts unseeded and what lingers, so performances can be regression-tested
- Four slots, NEXT - CT chose this as the starting point for threading (2026-10-11) (sound-engine-notes §204, §202): render the slots concurrently, one thread per slot - today they run one after another on the audio thread, each with its own voice thread; the worker and ring are per engine already
- Engine threads on separate CORES, not just threads (CT 2026-10-11): macOS has no core pinning (the affinity tag is ignored on Apple silicon) - the audio workgroup is how the scheduler is told to run them in parallel on performance cores: the app joins its device's, the AU the host's, the VST3 its own AudioWorkIntervalCreate interval (measure in Live); Windows port: MMCSS "Pro Audio" for the workers, not affinity masks
- Sleep a slot whose output has been silent for some seconds with no notes, waking on a note, MIDI or edit - a loaded slot costs its whole patch when idle (CS80 19%); careful with patches that sound by themselves
- Plug-in Audio Unit: offer Out 3/4 .. Out 15/16 as further output elements, as the VST3 does since 2026-10-07/10-11 (SynthLib AU wrapper renders one element; it needs the block rendered at the first element and held for the others)
- Bypass, the rest: a module switched off still has its INPUTS evaluated (an LFO into a switched-off oscillator keeps running) - prune the chain behind an Off module whose output is silence or a plain pass-through. Each module itself now skips its work when off (2026-10-03)
- Sampler (engine-only, type 209, notes §213): .nsmp, .nsmp4 and E-mu .exb banks, stereo, key maps and levels, exact loops and pitch, Amp/Vel/Rel, the file's name on the face (2026-10-10). Next: wavetables; the parameter ideas below. Optional: a Nord Wave's own per-key pitch offset (2026-10-10)
- Sampler, the file: velocity layers are chosen by the .nsmp4 map's velocity range but untested - needs a layered .nsmp/.nsmp4; the .nsmp4 zone header's second float (0x3e, a decay?) unused - nordSample.c notes §10. PARKED (CT 10-10): the .npno piano format - its own codec, no decoder available; sample formats first
- Sampler, E-mu banks: choose a preset (only the first plays); voices that layer on one key (one zone per note today); the level a full-scale sample comes out at; the voice's envelopes and filter (not wanted yet, CT) - nordSample.c notes §11
- Sampler parameters, the rest (CT 2026-10-10; Pitch/PitchVar, KB, Start, Delay, ADSR, Speed/reverse and Grain built 2026-10-11, notes §213a-e): coarse/fine tune, FM input (probably the oscillators' linear FM law), a Speed range button, scrubbing a playing note; KB off is fixed at middle C - a dial if wanted
- Sampler Stretch (notes §213g): voices struck together do their frames together - spread them, for small buffers and many voices
- At a 176.4/192 kHz device the engine's noise is ~3 dB low (white drawn per graph sample, not per 96 kHz one) and DrumSynth's noise filter goes 3-20 dB dark (its Chamberlin retuned off 96 kHz) - 2026-09-27
- Captures: subtract or reproduce the G2's own note-gated hiss before comparing quiet or dark sounds (DrumSynth above all) - Pulse2Alike found its "instrument brighter" was hiss, code-notes/p2Plugin §38 there
- Fireface loopback at 192 kHz (an output cabled to an input, sine sweep to 48 kHz) to confirm the G2 output droop is not partly the interface's (sound-engine-notes §199)
- Front panel mode, next: decide what follows the first version (front-panel-mode-design.md, Order of work) - Variation/Morph buttons, System Functions
- Front panel: hold a slot button to layer its keyboard in a performance, and KB Hold and KB Split buttons
- Front panel: the Shift functions - copy a variation, Octave Shift for the whole instrument, panic (frontPanel notes §17)
- Front panel: the LED ring round each knob (manual: the coarse value; in morph mode the first and last LED of the range), and what the two small LEDs under each knob show - to be watched on the G2
- Iteratively improve modules using the recent methods, especially those where we need graphical representation of wave/filter.
- Zoom to Fit from a right click on module area, fitting the area under the cursor. Zoom to fit on main menu takes largest of VA/VX.
- Separate zoom for VA and FX. Possibly scaling/zooming for top-bar too.
- Module graphs still to draw (LevScaler BUILT 2026-12-12, notes §101): Mux8-1X (its crossfade, reference §70.11), RndTrig, SeqA and SeqNote (two) - decide what each should show
- CPU: three quarters of it is `eval_node`'s per-node switch, run once per node per voice per oversampled sample (profiled 2026-09-19). The cheap wins are taken; skipping a node whose inputs are constant needs the sub-block restructure above to be worth the test that decides it
- CPU, Sampler (notes §213b-f): per voice per sample it calls exp2 (read rate), pow (Grain's and Spray's laws), cos twice (the grain windows) and pow (Decay) - cache the laws on their input, run Decay as a multiplier, the windows from a recursive oscillator
- Drop the engine's fixed per-patch pools (every MAX_*_LINES in soundEngine.c: StChorus 2, FreqShift 2, Seq 8, ClkGen/MetNoise/FltPhase/DlyClock 4, delay lines, FX buffers, OscString, Vocoder - past the limit a module plays silent or bypassed): a laptop has the room, so play every instance; mind the plug-in's per-instance banks
- Estimate whether a patch fits the G2's DSP/memory budget and WARN when it is over - never limit the emulation to match; resource model worked out, per-module record and voice placer open (g2-budget-estimate-design.md)
- Render poly voices across cores (engine-multicore-design.md) - the long-term answer to patches whose voices never finish: 18 Unreal Dreams at 32 voices needs 120% of one core, and the engine manages ~9 (CT 2026-09-28); check first that VST3/AUv2 hosts let a plug-in join the audio workgroup
- Engine voice count should follow the G2's own assignment, not the patch's request: 18 asks for 32 and the G2 gives 15 - use the G2's reported count when connected, the budget estimate's voice placer offline (g2-budget-estimate-design.md)
- 18 Unreal Dreams: the level matches (both channels' power -26.9 G2, -27.0 engine) but the G2 leans RIGHT by 8 dB where the engine is within 1.5 dB of centre - capture G2Bugs/UnrealDreams-18-layer1/2.pch2 (each voice layer alone, 20 s, 120 BPM, Outs 1/2) to see which Pan layer leans (2026-10-09)
- Measurement rig: the G2-capture offset moved from 5.5 dB to -0.5 dB between 10-09 and 10-11 - find what changed (G2 master volume? Fireface gain?) and calibrate with a bare OscB > 2-Out at the start of every session
- 04 Chris Pad brightness: re-listen after the exact Vel/Keyb morphs (§26.2); the captures matched to 12 kHz once the G2's filter was confirmed on, and the first capture had its FltClassic switched off - find out what switched it (2026-09-28 late)
- Diavolo Sync patch is brighter on the G2 than in the engine (CT 2026-09-28) - capture both; G2 outputs 1/2 are on the Fireface again
- OscShpB Pulse at Shape +-1: the residual one-sample click is -33 dB (+1) / -43 dB (-1) per harmonic in the engine, -41 dB at both on the G2 (§6.7)
- `DELAY_LINE_SAMPLES` is sized 2.8 s at a 96 kHz graph, so at a 192 kHz device the longest Time is truncated to 1.4 s - pre-existing, and worse before the rate cap
- PShift/Scratch at a 176.4/192 kHz engine: the 100 ms Delay window (19,300 samples) overruns FXBUF_SAMPLES (16384) and is clamped to ~85 ms
- ZeroCnt's counter may run every 96 kHz sample, as the Pitch Tracker's does, rather than on the 24 kHz tick (§70.7a): check which rate matches the G2's stepped readings
- Possible (not definite) inconsistency in the drum synth noise filter sweep on our engine. Although - I think the hardware is also inconsistent for noise filter sweep. May be deliberate. Check against references.
- Move `undo.c`'s history onto SynthLib's shared undo when that is built (SynthLib `TODO.md`), and check the plug-in's undo agrees with the host's for parameter edits

USER REQUESTS (reported 2026-08-22; none blocking)
- Add a top-level Edit menu (Undo, Redo, Cut, Copy, Paste, Delete, Paste Params, Select All)
- Yellow module-selection border is not obvious enough; try twice the line width and/or more prominent yellow
- Open Recent for patches loaded from a bank
- Move Delete Unused Cables out of the cable popup to a top-level menu
- Local mode button: draw a wave across sequencer columns, ultimately as a wave-representation mode. Allow wavetable (wav file) loading.
- Add performance keyboard split/layer/zone UI (manual: "Layering Patches")
- Add a dedicated master-clock/tempo panel
- Virtual keyboard velocity: two computer-keyboard keys to step it down/up, and matching -/+ buttons in the Virtual Keyboard panel (CT 2026-09-28). Engine only - the G2 plays the editor's notes at 127 whatever is sent (code-notes/virtualKeyboard.c.md §11), so show that when a G2 is connected
- Module palette sorted A-Z (user request 2026-11-16): module categories and the modules within each in alphabetical order, as a Settings option beside Half Rate (economy), off by default so the G2's own order stays the default


MODULES AND GRAPHICS
- The new look (owner 2026-12-11; shared items in AllAlike's todo, drawn in SynthLib): module surrounds, sockets, On/Off buttons, the topbar, cables, LEDs, sliders and graph screens BUILT 2026-12-12 (moduleGraphics notes §95-99, topbarRender notes §8); the selection and Mutator frames are still square - round them to match
- New look: wave graphs for the oscillators still without one - OscD and LfoC need room on their two-row faces (OscC and LfoA BUILT 2026-12-12, moduleGraphics notes §100)
- Connector positions that differ from the original faces (2026-10-25, a position check of every face; EnvMulti fixed the same day - its In and AM jacks were swapped on our face): Keyboard and Sw1-8 outputs; Driver, Resonator and RndClkB inputs (fixed the same day, their meaning wrong too: FreqShift and PShift inputs, Sw1-2, Sw1-2M and ValSw1-2 outputs); PitchTrack outputs - the jack for each connector number sits elsewhere on our face. Driver and Resonator behave right by number on the G2, so only their faces move; the others need their meaning checked too (FlipFlop's was wrong, reference §38.3)
- Mix4-1S: the G2 sends 8 parameters where the module tables hold 9 (logged loading the patch library, 2026-09-25)
- Re-lay out the remaining families by rule (module-layout-rules.md "common face", tools/relayout.py) - Level group done 2026-09-13; next the delays and the pitch/FX group still on port coordinates
- A drag-and-drop layout mode in the editor that snaps to the grid and writes the rows back - for what the rules cannot settle
- RndPattern's Loop dial reads "11.7" - the percent dial on a 16-step value; it should be a loop count, Loop + 1 clocks (reference §70.9)
- Faces touching (not overlapping) a 16-W name at 0.59 (face-shots --name-band) - CT's call, most are his: Automate Ctrl, the sequencers' Cycle/Length, Mix2-1B Chain/Exp, the tall mixers' Curve/Exp, DlyEight Range, RndClkB Char, RndPattern Wave, PitchTrack Threshold, OscShpA Wave
- Operator: read Coarse's text off the G2 panel in Ratio and Fixed, and L/R Depth's range - the module table holds 8 values, but the instrument shows them as plain numbers and scales them v x 0xffff (reference §14.4), so 0-99 is likely; L1 and Level are 0-127, confirmed 2026-08-10
- Sequencer row-chain inputs: try a "Chain" label (value row and trigger row) and keep it only if it fits at zoom 0.59
- Delay: decide whether it wants a bypass button - the instrument stores only 3 params for it
- Graphs on EVERY module with a wave or shape where the face has room (CT 2026-09-13) - survey next
- Filter graphs editable by dragging, as the envelope graphs' points are (CT 2026-12-12): a point at the cutoff moving Freq left-right and Res up-down, for FltClassic, FltLP/HP, FltMulti, FltNord, FltVoice, FltPhase, FltComb, the EQs and their kin
- Re-lay out EnvADR, EnvAHD, ModADSR, ModAHD, EnvADDSR and EnvMulti on EnvADSR's pattern, then give their graphLocationList rows EnvADSR's box
- Draw the waveform graphics from captured samples rather than by hand
- Gate's type selector should be a SYMBOL picker, not two text dropdowns (six 90x26 line drawings)
- Verify the remaining 117 unverified module types against the hardware
- Delay Time dial range in Time mode: owner reports highest raw = 1 s, lowest = 0.01 ms
- Fill the 39 Unknown slots in gModuleProperties (of 209) by sweeping factory banks for type numbers
- Bottom of the module grid is not a hard wall: a module created (or grown by a replace) near row 127 extends past MAX_ROWS instead of being raised or refused - shift_fit_row() guards collisions with other modules but not the grid edge. Pre-existing, affects plain Add Module identically, and needs a decision on whether the last row should be a wall at all

FILTERS
- EqPeak/Eq3band deep wide cuts above ~1 kHz: the instrument's Chamberlin form is unstable there - measure what it actually does (§11.5)
- FltMulti with GComp OFF is unmeasured (the engine takes the drive as unity), as are its Freq and Pitch inputs - NOT in the tables (the module computes the drive; its starting X frame is all zeros but for a 0.9 at X4, as FltStatic's X3), so this needs the reference model run
- FltComb: only two per patch sound in the engine (MAX_COMB_LINES), and at a 192 kHz engine rate the lowest octave of Freq is clamped (COMB_LINE_SAMPLES); FB Mod depth unmeasured
- FltPhase: capture a Freq sweep, a Spread sweep and each Type at FB 96/112/127 - the graph's model is fitted at one Freq and its Spread law is a placeholder (paramCurves.c notes §40)
- Audit for the other half of the FltStatic crash: a -1 "not present" index that some reader does not check
- Fold the engine's node-kind switch into filter_param_map so one list, not two, decides coverage
- FltClassic Res 120 and 127 cannot be fitted as a filter response - it self-oscillates
- FltNord at 12dB: BP self-oscillates and HP is contaminated at Res 127 even with GC on - engine model?
- FltNord Res 127 peak reads +70 dB with GC on: not credible, needs a better Q estimator before use
- Q estimator cannot resolve above ~20: log binning is 36/decade, ~65 Hz at 1 kHz
- Re-check FltComb FB 127 and FltPhase FB 127 with the level-tracking test, as FltClassic/FltNord were
- IDEA (owner 2026-12-21): an engine-only module (as the Sampler, type 209), the Minimoog Voyager's ladder filters by circuit emulation: both filters, dual low-pass with Spacing and high-pass/low-pass, one module with a mode; a dedicated ladder model (Newton on the four differential pairs, cheap enough for poly), checked against SynthLib's circuitSolver on the full netlist and against VoyAlike's Voyager captures; one file in G2AlikeMaths' engine, shared with VoyAlike

SOUND ENGINE
- DrumSynth noise more prominent on the engine than on the G2 (CT 2026-10-25): check its noise path for a feedback or filter stage the engine lacks - FltStatic's HP turned out to have one (reference §10.4a)
- Engine headroom: no attenuation anywhere for polyphony, so a pad at full voices sits on the rail at the default 0 dB. Decide whether the Out module, the output stage or nothing should scale with voice count - the G2 itself does not clip here
- Voice count: the engine gives a Poly patch voiceCount+1 voices capped at MAX_VOICES (32) - CONFIRMED right (02 Big Pad asks for and gets 14, 2026-09-19) - but the G2 assigns by DSP load and reports what it actually got ("15 (16)", 2026-08-29), so the topbar should show a requested/assigned pair
- Only the FIRST node a patch morphs on both axes gets a pair table (MAX_PAIR_NODES 1, reference §26.2.3) - raise it if a patch ever needs two
- MonoKey in a POLY patch: all three priorities read the voice being evaluated, which is a guess - it is a monophonic module and the case may not arise (reference §35.1)
- ShpStatic Inv x3/Inv x2: the engine plays exponents 1/3 and 1/2, the 2026-08-24 capture measured 0.49 and 0.65 (the picker icon draws those) - reconcile
- Audit the other positionally-initialised tables for the tFilterParams trap
- Run the engine-vs-hardware diff: both sides can produce the file, the comparison has not been run
- OscD's face draws a "Pitch" dial at parameter 3, where the module tables have Tune Md (a Semi/Freq/Factor/Partial drop-down) - check against the instrument and fix the face
- Free-run RENDER is gated on the patch having no per-voice envelope; the exact test is "does a node reach an Out without passing a gated envelope" - phase already advances for every patch
- Option to reset oscillator phase on note-on, for predictable bass; hardware free-runs, so not default
- Let oscillators free-run rather than only while a note sounds - some patches depend on it; make it configurable
- OscNoise computes sin, exp and sqrt every sample for every voice (engine load 13% for a two-module patch against 6-8% for Noise) - with nothing patched into Pitch or Width the coefficients are constant and could be computed once per block
- The engine costs ~2% of a core while SILENT (SimpleLead, no notes: 0.62 s CPU per 30 s, output all zero; a 4-voice chord is 2.2 s) - every instance on an idle track pays it. The time is the whole graph running: per-sample parameter smoothing of every node's 12 values, the voice loop, the reverb. A 'sleep when silent' mode (no voice sounding and the post-mix output below a floor for a second) would recover it, but must keep LFO and oscillator phase advancing and let effect tails finish - not a quick change. (Hoisting the per-sample exp() coefficients was tried 2026-09-11 and gained nothing: the compiler already does it)
- ModADSR/ModAHD: the ATTACK and SUSTAIN mod jacks, and all of ModAHD's, are implemented but unmeasured (reference §17.10) - only the decay is checked against the G2
- DRONES: only ONE voice drones at rest where the hardware runs every voice (notes §179)
- OscDual (§12.5): compare the new code sample for sample with the reference model (note its increment is HALF the output pitch), mix levels, Soft, PW/phase inputs and over-range PW wrap; then remove the now-unused oversampling path in oscillator_step() and the decimator if nothing else needs them
- OscShpB TriSaw: the two samples beside the peak (harness sign unsettled, §27.5); a hardware capture at a high pitch would settle it
- The editor forwards incoming MIDI notes to the G2 (midiInput.c): a note that also reaches the G2 directly plays twice on a poly patch - decide whether to forward only when the G2 has no MIDI of its own, or make it a setting
- OscShpA TriSaw at Shape 0 has 15 dB more 2nd harmonic than the G2's (captured 2026-10-04)
- CPU profile per module: sampled cycle counts per node (one block in N), per voice, slot and FX area; a backdoor CPUDUMP table and a file-gated log for the plug-in - first input to multi-threading the 4 slots and FX (engine-multicore-design.md)
- 14 CS80project72: the G2's strongest partial, 527 Hz, is missing from the engine (1061/2112/3161 match; Fireface capture 09-27)
- Voice-area delays and Reverb per voice (2026-09-27): allocate each voice's line at build time, sized by Range (the instrument's 513 .. 259212 samples); fit polyphony to a memory budget as the voice placer does
- ValSw2-1 / ValSw1-2 (§68.2): equality within 1/2 unit (the parts) or threshold (the manual)? One G2 check (to-test), then change both or neither
- Logic-only chains (ClkGen -> 8Counter -> Out) count as "Nothing is patched": node_is_generator lists only audio sources. Decide whether a clock or constant into an Out should play
- Edit in one slot of a playing performance: on the G2 every link restarts the master clock's count (engine notes §216); hear whether the OTHER slots' sequences restart too (add a cable in slot B of BCHydro_DZLW), then match it in the engine
- 03 Chris' Lead coverage left: OscShpB waves (above), reference-model check of Mix4-1C/Mix4-1S
- Memory: a G2Alike instance costs ~210 MB resident with no patch - skip the engine clear at attach for an engine never used before (its pages are already zero) and release a used one's big buffers rather than memset them (sound-engine-notes §204a)
- CPU: run nodes over short blocks (16-32 samples) where no loop or per-sample event forbids it, to amortise the dispatch and let it vectorise - the same restructure per-voice threading needs
- Delays in the voice area run once on the summed voices, with everything after them; the G2 has one per voice (sound-engine-notes §238)
- A/B open items (patch-ab-log.md 2026-10-16): after release the G2 rings on at -30 to -60 dB for most of a second on Basslines FM4 and basic sequence (var 3) where the engine stops dead - not the envelope, chorus, delay or reverb (test patches); BigSweepPad1 (var 2) tail 1-5 dB higher on the engine
- Fixed point (engine-module-status.md, Fixed point column): loops that ring down in doubles - add 24-bit rounding to Comb Filter, Osc String, Resonator and OverDrive's feedback, so tails end as on the G2; the Phaser, Chorus and Flanger have it as an option since 2026-11-13 (sound-engine-notes §227) - decide whether it becomes the default, and offer it in the app/plug-in menus
- Fixed point: the main filters (Nord, Classic, LP, HP, Multi, Static) in 24-bit words, for low-level behaviour - self-oscillation onset and decay, the noise floor near silence
- Fixed point: Delay Single A/B, Dual, Quad, Eight read their line by interpolation in doubles - find how the G2 reads it (Delay A/B are already in words, the pattern to follow)
- Fixed point: oscillator phase in the instrument's phase word (exact pitch steps and wrap) - matters for Osc Phase Mod, FM and Sync; only if a capture shows a difference

MEASUREMENT PROGRAMME
- Finish the EnvADSR oracle (kept outside the repo): it compiles and runs but outputs zero until the state-block layout and the time tables contents are worked out
- Measure the rest of the instrument the way the reverb was: EQs, the remaining envelopes
- Shaper group is IMPLEMENTED but only Rect and ShpStatic are known; capture a transfer curve for Clip, Overdrive, Saturate, ShpExp and WaveWrap - one slow full-scale ramp (or a low sine) per mode gives the ENTIRE curve, since all seven are memoryless
- Confirm the shaper parameter and connector ORDER on the instrument: it was read off the layout tables, and WaveWrap's mod dial and Mod jack both come before its signal ones
- OscA's harmonic ROLL-OFF is unverified - the osca/ captures look filtered (saw reads -16 dB at h2 against an ideal -6), so a capture with a known patch is needed; waveform identities and pulse duties ARE confirmed
- (needs the G2) Compare the lamps the engine drives for Operator, NoiseGate, PitchTrack, FlipFlop and Mux8-1X with the G2's own, through LEDDUMP (sound-engine-notes §194)
- Lamps, meters and signal rings of a module whose output reaches no Out: the engine does not play it, the G2 does (sound-engine-notes §194)
- Compressor level probe BUILT and validated; now use it for the unmeasured absolute levels: mixer level-dial law, mixer -6/-12 Pad, 4-Out Pad, FxtoIn/2-Out absolute references
- Compressor DETECTOR: test the PEAK-ON-MAX(|L|,|R|) hypothesis - two experiments that need no absolute calibration. Feeding both channels vs one must NOT move the trigger point if it is a max; a narrow pulse against a sine at equal internal amplitude separates peak from RMS
- Compressor detector: re-run the sine/saw/square comparison driving the sidechain from Constant through LevAmp rather than from an oscillator - the oscillator's own waveform amplitudes are unknown, which is the free parameter that made the first result look impossible
- pch2csd (MIT) is an independent cross-check for parameter maps - worth diffing against ours

PROTOCOL AND SECOND OPINIONS (each is a code comment needing hardware or a manual, not a code guess)
- usbComms.c:360 - perf-mode ownership, "synth" or "perf"? ambiguous in the protocol
- usbComms.c:3526 - "send data from the editor" for read-only items; a write-support idea
- usbComms.c:3650-3651, 3834, 3980, 4047 - open questions in comments
- protocol.c:1759, mouseHandle.c:164 and :929, moduleGraphics.c:744/751/758, globalVars.c:87
- moduleGraphics.c:685 - can Mode be morphed?
- send_deassign_midi_cc(): deassign (0x23) may carry a 1-bit field we do not set
- send_perf_mode_change() takes ~3 sends (500 ms retries) before the 0x1f response arrives
- SUB_RESPONSE_PARAM_LIST (0x4d): confirm the fix in parse_command_response() is right
- The G2 and the editor DIVERGE on cable deletes (2026-09-12): after ~80 scripted cable edits in one patch, DELCABLE of X-Fade Out -> 2-Out L and R updated the editor but not the G2 - the patch read back from the G2 held both deleted cables plus the new ones into the same inputs, and the G2 went silent while the engine played; cause not isolated (edit count, deleting a fanned-out output's cables, or both)
- (needs the G2) A single LIBUSB_ERROR_IO/PIPE read counts as a disconnect (is_disconnect_error(), usbComms.c) and reconnects; reported elsewhere that reconnecting on one such error wedges the G2 mid-traffic and that only ~50 of them over 1 s with no good read between mean a real drop - try it on the G2 before changing (2026-12-08)
- (needs the G2) Morph limits: reportedly at most 25 distinct parameters morphed per variation (one in several groups counts once), and some parameters (mode switches, MIDI channels, Vocoder bands) not morphable at all - G2Alike assigns past both; find what the G2 does, then block (2026-12-08)
- (needs the G2) Morph-range writes made by a structural edit go one by one, unacked (COMMAND_WRITE_NO_RESP); send them inside the edit's own acked frame instead, as with the Mutator's variation dump (2026-12-08)
- (needs the G2) SET_PARAM_MODE 0x3E's second byte is reportedly the SHIFT state: 1 makes patch->perf build a new performance from the slot patches, perf->patch keep its patches - check what send_perf_mode_change() sends and offer both (2026-12-08)
- Fx-In (type 127) may belong in the FX area only: check the per-type area mask before restricting the palette (no hardware needed; 2026-12-08)

PLUG-IN (VST3 AND AU)
- MIDI out from NoteSend, CtrlSend, PCSend, NoteZone and Automate (the last three silent without it) on This and channels 1-16; CtrlRcv gets no CCs in the plug-in (reference §62.2): they leave the G2 by MIDI; the VST3 has a MIDI Out bus for it (SynthLib wantsMidiOut), the app a CoreMIDI output
- One plug-in instance talks to the G2 (CT 2026-10-25): exactly one instance on the machine, across hosts as well as within one, owns the USB connection - an exclusive flock() on a lock file beside prefs.txt, which the system releases on quit or crash; the others stay offline, say the G2 is in use elsewhere, and take over once it is free
- ./do-uncrustify does not cover plugin/ or SynthLib/plugin/, so the plug-in sources and both format wrappers are unformatted
- G2Alike instances share EDITOR state: each has its own document (four slots) and engine since 2026-09-11, but two open editors still share palette.c, menus.c, splitView.c, mutatorUI.c, paramOverlay.c and SynthLib's click regions and popups, plus the panels and drag flags kept out of the document because static tables point at them (gTopbarControls, gPatchSettingsEdit, gPerfSettingsEdit, gPatchParamsEdit, gPatchNotesEdit, gPatchParamRects) - scroll, zoom and an open panel follow you between editors
- The plug-in build's engine is ~5% slower than the application's (2.24 s vs 2.14 s CPU for 30 s of a 4-voice chord; it was 13% before SE_LOCAL, 2026-09-11). The thread-local read is now ~1% in a profile; the rest is indexing each banked access by a variable instead of the constant 0 - only a per-engine state struct reached through one pointer would recover it
- At most 16 G2Alike instances per process (SOUND_ENGINE_MAX_ENGINES 64, four engines per instance since 2026-10-04); the 17th fails to load. Raise it if anyone hits it - unused banks are zero-fill
- g2Menu.c's loaded-patch name is still one per process, so two editors show whichever file was opened last
- Plug-in editors in tools/vst3host own ~350 MB of GPU memory that is NOT this code's (49 x 8 MB 'owned unmapped (graphics)' regions; the backend allocates one 1120x1660 target, its 4x MSAA copy and six small atlases, ~37 MB), and it barely changes with editor size (431 MB at a quarter of the area). The apps show nothing like it (EmuUtility 128 MB total). Check Live's own footprint per editor before chasing - it may be the harness. In G2Alike it belongs to the FIRST editor: after closing and re-creating the editor 40 times (vst3host --reopen) the process sat at 196 MB, drawing correctly; GenBridge and MidiSyncTool stayed at ~470 MB either way
- tools/vst3host crashed once on EXIT (2026-09-09, CT saw it too): EXC_BAD_ACCESS in objc_release, from objc_autoreleasePoolPop in main - an over-release of something the harness holds, at teardown only. Three clean runs since, so intermittent; the plug-in had already returned from every teardown call by then, but rule out the editor view before blaming the harness
- The Audio Unit's version number is in two places that must agree: G2_AU_VERSION in plugin/g2Plugin.c and AU_VERSION in do-plugin
- The AU plug-in joining its HOST's audio workgroup (macOS 12 kAudioUnitProperty_RenderContextObserver hands the AU the workgroup; needs a SynthLib AU-wrapper change and a descriptor callback, so all three projects; a VST3 host offers none; notes §208 - the app joins its device's since 2026-10-04); report the 32-sample lag to plug-in hosts

ARCHITECTURE AND SHARED CODE
- Adopt GenBridge's audio/MIDI selector in place of the Audio Device and MIDI Input flyouts (appMenuBar.c:902/1035) - per-device remembered settings, real channel limits, a None entry; see GenBridge findings 2026-09-02
- ***PRIORITY*** Migrate gParamRectangle[slot][location][index][param] onto the click-region registry
- Popup lifecycle coordinator: two deliberate exclusions remain
- Generalize mousePanels.c / mouseTopbar.c / selection.c into shared SynthLib components
- Page-selection tabs: SynthPatchLibEdit built its own; unify with G2Alike's
- Design one shared control-descriptor schema (type, rect+anchor, range/default, string/colour maps)
- Anchor-based layout resolver alongside the hit registry - depends on the schema above
- Evaluate generalizing msgQueue.c + usbComms.c into a transport-agnostic SynthLib comms layer
- Move any remaining TODOs out of the code and into this file
- Variables should be lowerCamelCase, not underscore_separated - too many underscores were generated
- SynthLib file-naming consistency - deferred, cross-repo, coordinate carefully
- write_perf_to_file() does not round-trip a .prf2: ArpTrance.prf2 (Version=22, 8456 bytes) saved by it (Version=23, 8108 bytes) reloads with Morph 8's source label "Group 8" shown as "Knob" and the yellow cable-filter button changed - shared by the app and G2Alike; diff the two files section by section (morph labels, cable visibility) to find what is dropped

BUILD
- Windows on x64: talk to the G2 through Clavia's own USB driver instead of WinUSB, so nothing is replaced and Clavia's software keeps working; ARM64 stays on WinUSB (CT 2026-12-22; windows-port-plan.md, "Later options")
- Linux build - app and VST3 build and run natively since 2026-12-22 (SynthLib Docs/linux-port-plan.md); the G2 reads and takes a knob edit over USB (notes §88); `./do-release` makes its `.tar.gz` (`do-release-linux`); left: realtime audio threads, a run on x86_64, sound from a patch in the plug-in

DO NOT RE-TRY (conclusions from completed work — the reasoning is gone from this file, the constraint is not)

- Do NOT change OscA/OscC/OscD's pulse offsets from 0, 0.5 and 0.875 (reference §6.2). The third
  gives a 1/16 duty, not the 10% the manual's "Sqr10" label promises, and the arithmetic looks like
  an off-by-a-bit begging to be 0.8. It is not: a hardware measurement (2026-08-24) and the
  three constants (2026-09-20) independently give 0.875.
- Measure performance on the ARTEFACT the owner is running, not on an offline harness. Every
  engine measurement here is built by hand at -O2, as the plug-in is, so they all agreed with the
  plug-in and all disagreed with the standalone the owner could hear breaking up - for a week of
  hypotheses (buffer size, the USB thread, App Nap, efficiency cores, headroom) before anyone ran
  the Debug build and read its own load figure. -O0 is roughly three times slower here. If a
  measurement and a person's ears disagree, reproduce on their build first (2026-09-19).
- The engine's three per-node output-leg loops (the clear at the top of `eval_node()`, the voice sum,
  the mono fan-out) must keep iterating the CONSTANT `NODE_OUTPUTS`. Replacing it with the node's
  real leg count - 2 for almost every kind against the constant 6 - looks like a three-fold cut in
  the hottest stores in the engine and measured **26% SLOWER**, reproducibly (2026-09-19, 02 Big Pad
  at 16 voices: 26.2% of a core to 32.9%). A fixed trip count of 6 lets the compiler unroll and
  vectorise those loops into straight-line SIMD; a variable bound forces a real loop with a branch
  per iteration, and the branch costs more than the stores saved. Do not re-try without reading the
  generated code first.
- Two other "unchanged input" optimisations were measured the same day and are NOT worth their
  state, though neither is wrong: skipping a node's parameter smoothing once its dials have reached
  their targets is +0.6%, and caching `osc_frequency_hz()`'s exp2 per voice and node is +1.1% for
  2 MB of banked arrays. The profile is why - `eval_node`'s per-node switch is 77% of the engine,
  and no constant-factor trim touches it.
- Two more measured at 0 on 2026-12-16 (sound-engine-notes §231): listing the Voice Area's nodes once a sample in
  `stage_voices()` instead of testing `postMix` per voice, and making `signal_in()` inline.
- The "sudden/random horizontal VA scroll" was the SIDE WHEEL on the owner's new mouse (CT,
  2026-09-19), not a trackpad momentum tail. Do not re-derive the trackpad theory from that symptom.
  The minor-axis filter written for it (SCROLL_AXIS_DOMINANCE, dropping whichever scroll axis was
  under half the other) has been REVERTED: a nudge of a side wheel is a pure-x event, which that
  filter passes straight through, so it never addressed the cause - and it would have cost a real
  diagonal trackpad gesture its minor axis. If horizontal drift is ever seen again on a machine with
  no horizontal scroll device, that is the point at which the trackpad theory becomes worth testing.
- FT_LOAD_FORCE_AUTOHINT in the glyph rasteriser: tried and REJECTED. Crisper, but it changes glyph
  advances, and with canonical-advance positioning it renders "R andomA 1" / "554.4H z". Do not re-try
  without also making get_text_width() use the same hinted advances — which it cannot, as it never sees
  the device size (gZoomFactor). FT_LOAD_TARGET_LIGHT is the deliberate choice: snaps stems vertically
  while leaving horizontal metrics linear.
- Text layout is deliberately NOT driven by the per-size atlases. get_text_width() and everything built
  on it stay on ONE canonical metrics set (gCanonInfo, measured once at GLYPH_REFERENCE_PX) so widths
  stay continuous and boxes fit. The pen advances by the canonical advance; only each glyph's final
  position is rounded. That costs sub-pixel letter spacing and buys pixel alignment — the right trade
  at 6px.
- gMaxAscent/gMaxDescent must stay canonical, and the baseline must be derived from that canonical
  ascent (round(coord.y + gMaxAscent * scaleFactor), rounded ONCE). An earlier version used each
  atlas's OWN rounded ascent, which rounds a second time against a rasterization whose em height only
  approximates the requested one — that is what caused the intermittent "text renders slightly low"
  drop, since the ascent-to-em ratio is not constant across rasterization sizes.
- Rasterizing 1:1 was tried as a fix for small-text mush and made it WORSE. The root cause was the draw
  path resampling every glyph at an arbitrary sub-pixel phase, not the atlas size.
- The 640x360 minimum window size limits INTERACTIVE resizing only, and that is accepted (owner call:
  do not over-complicate). On macOS, Cocoa applies setContentMinSize:/setContentAspectRatio: to user
  drags but not to programmatic setFrame:, so glfwSetWindowSize() bypasses it and a windowWidth pref
  saved below 640 is restored at its saved size. Self-heals as soon as the window is resized by hand.
- EmuUtility's TARGET_FRAME_BUFF_HEIGHT was changed to 1440 (from 1200) to match the other two at 16:9.
  Safe because nothing lays out against that constant — it only drives window creation size, the size
  limit, the aspect lock and the saved-height derivation, while UI scale comes from
  synthlib_scale_init(TARGET_FRAME_BUFF_WIDTH), i.e. WIDTH only. EmuUtility's content is all
  top-anchored, so 16:9 just leaves more empty grey below it.
- Never measure an envelope or any other time constant THROUGH a resonant filter. Tracking a
  cutoff sweep with an 80 ms window on a filter at high Res said our ModADSR attack was 4x slow
  (40 ms against 160); measured directly through the module's own VCA on a sine the two agreed
  within 4 ms. The window cannot resolve the attack and the ring smears the edge. Put the envelope
  on a VCA and read the amplitude.
- The Seq park LED's exclusion from the LED stream is CORRECT and must STAY — it is what keeps the
  module's other real stream LEDs aligned.
- render_volume_meter stays G2-local in moduleGraphics.c. Moving it to SynthLib alongside
  utilsGraphics.c was considered and DROPPED: it is pure G2 domain (tVolumeType /
  tVolumeMeterConfig / volumeMeterStyle* enum + G2 value-bit decode) built entirely on primitives that
  are ALREADY shared. Moving it would couple SynthLib to G2 module semantics — the opposite of the
  commonalise goal.
- mouseHandle.c:1585 — mouse-move calls synthlib_request_redraw() unconditionally on every move. A
  "only redraw if hover state actually changed" guard (noAction) used to exist and was disabled,
  commented out rather than deleted. Re-adding it risks reintroducing whatever bug caused it to be
  pulled (no record of why) for a performance win that is likely marginal on modern hardware. Leave
  alone unless it is actually observed as a real cost.
- The reverse-queue design deliberately keeps coalescing dirty-bits as flags, not messages
  (gotPatchChangeIndication[], gotPerfSettingsChangeIndication, gReDraw, EmuUtility's gNeedLcdFull/
  gNeedLcdDelta/gLcd.refresh/gLeds, SynthPatchLibEdit's gRescanNeeded/gReconnectRequested, and
  gStateDumpDebounceTicks which is a debounce counter). gRescanNeeded is additionally a wait-break
  condition inside the connect loops' 100ms slices — a flag's job, not a message's.
- EmuUtility's and SynthPatchLibEdit's MIDI threads poll-drain with eRcvPoll and do NOT block on eRcvWait like
  G2Alike's USB thread. They are CFRunLoop-driven (CoreMIDI's notify callback is tied to that run loop)
  and have their own time-based cadences; blocking in msg_receive would stall both. Neither app has a
  gToGuiThread (MIDI->UI) — everything they report upward today is a coalescing dirty-bit, so an empty
  reverse queue would be speculative.
- gLcd uses a mutex, not a double-buffer, because deltas mutate the accumulated frame in place so there
  is no clean front/back to swap. The lock is never held over a GL call.
- eMsgCmdScanDevices is COALESCED in EmuUtility's drain (a local bool; the scan runs once after the
  batch) because a rescan is a wanted-state, not an event: one hub plug can fire several
  kMIDIMsgSetupChanged notifications and each scan walks every destination at 15ms stagger.
- module->connector[i].type deliberately stores only the raw base type, never the upRate promotion —
  protocol.c's own upRate-propagation walk depends on it being the permanent declared type. Use
  effective_connector_type(baseType, upRate) at the point of use instead.
- menus.c is NOT a commonalise candidate. The underlying mechanism (tMenuItem, open_context_menu,
  contextMenu.c) is already fully shared via SynthLib. G2Alike's menus.c is still 2125 lines
  (EmuUtility/SynthPatchLibEdit's are 26/95), but what remains is legitimately G2-specific domain action logic
  operating on tModule/tParam/tCable, which do not exist in the other two apps.
