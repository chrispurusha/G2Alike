# topbarRender.c notes

The longer comments from `topbarRender.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. file scope

The top bar, moved out of graphics.c so the VST3 plug-in draws the SAME ONE.

It was never platform-bound — every call in it is drawing or state — it simply lived in the file
that owns the window. The plug-in first got a hand-written bar carrying a subset of the controls;
that was a mistake. The point is for the plug-in to look like the editor, and a second
implementation of the same bar can only ever drift away from it.

The controls that describe hardware still draw here, and should: "Offline" is the truthful state
for a plug-in, the TX/RX indicators stay dark because gUsbTxTime/gUsbRxTime are never set, and the
slot buttons show which slot the patch occupies. Nothing has to be hidden to be honest.

## 2. in `render_top_bar()`

A variation button carries two states that vary independently — SELECTED (exactly one, and
already in gTopbarControls[].colour via set_exclusive_button_highlight) and LINKED (any
number of them, see variation_is_linked() in globalVars.h). One fill colour cannot say
both, so a button that is both is split across the middle: green above for where you are,
orange below for what the edit will also reach. Linked-but-not-selected is plain orange,
and the press highlight still wins over either, being momentary feedback for this click.
The palette toggle shows its own state rather than only reacting to the click, the way
the slot and variation buttons do - it is the only way to tell from the topbar whether
the band below is open, and the band itself disappears when it is not.

## 3. in `render_top_bar()`

NO WAKE HERE. This used to call wake_glfw() on every frame either lamp was lit — and since
the G2's interrupt stream never pauses for as long as the lamp's 100ms window, "lit" means
"for the rest of the session". The application therefore ran at 60 fps for as long as a G2
was attached, measured against 1 fps with no device, and it was doing so during the initial
pull, competing with the USB thread for the very seconds being waited on.

It is not needed to light a lamp: the USB thread already wakes the render loop when data
arrives, in two dozen places. It was only ever needed to put one OUT once traffic stops, and
do_graphics_loop() now waits with a timeout for that instead — see comms_lamps_lit().
Cable colour visibility toggles — 6 small squares
uint32_t hiddenMask = gHiddenCableMask;

## 4. `comms_lamp_state()`

Which activity lamps are lit right now, as bit 0 = Tx, bit 1 = Rx. The Tx/Rx lamps are the only
thing on screen that changes with no event behind it — a lamp goes out because time passed, not
because anything happened — so do_graphics_loop() compares this against what it last drew and
asks for a frame when it differs. Per lamp rather than "either", so Tx going out while Rx stays
lit is still a change.

## 5. The variation buttons follow the slot's variation

Variations 1-8 and Init are lit from `gPatchDescr[slot].activeVariation` at every draw, not from the colour
`set_exclusive_button_highlight()` last stored. That colour was set only where something remembered to
call it - a click, a slot switch, a report from the G2 - so a variation the sound engine selected itself
(a CtrlSend in another slot, soundEngine notes §214) showed only after switching slots and back (CT,
2026-10-10). The engine applies its switch in `sound_engine_update_from_patch()`, at the start of the
same frame, so the button lights with it. The slot buttons are lit the same way, from the slot shown (2026-12-22).

## 6. The "Not G2" warning

CT (2026-10-11): once a patch holds anything the G2 cannot play - an engine-only module such as the Sampler,
or a 2-Out sent to Out 5/6 and above (moduleResourcesAccess.c notes §7) - the top bar says so in red, on
the second group's top row, and the warning goes when they do. It is the test that decides
.pchx/.prfx (patchWrite.c notes §2, §3), over all four slots, made every frame: what the G2 is sent leaves
those things out, so the G2 is not playing the whole patch.

## 7. The output levels (2026-12-12)

An oscilloscope of one cycle and the left and right output meters, on the first group's top row, right of
Online/Offline and the Tx/Rx lamps, drawn only while the sound engine runs, from whatever `top_bar_set_levels()` was last
given: the application's device output (audioOutput notes §8) or a plug-in instance's Out 1/2 (g2Draw notes §18).
The drawing is SynthLib's meterView.c. With no note to go by, the scope finds the cycle by itself (meterView notes
§3), since a patch need not follow the keys.

## 8. The bar (2026-12-12)
The topbar is SynthLib's `render_bar_shaded()` (utilsGraphics.c notes §42): the module
faces' lit edge and shaded face (moduleGraphics notes §95), square at both ends, in place of the black and white
border.

The bar is `RGB_TOPBAR_GREY` (0.5) in both looks, and the module bar's band matches it. CT asked twice for it darker (2026-12-12) because the plug-in showed no grey at all - a fill bug (utilsGraphics notes §49), not the shade; once that was found it went back to 0.5.

## 9. The bar's grid (2026-12-22)

CT: the bar "looks disjointed", its controls having been added wherever there was room - they sat on seven
different lines. They are now in six groups between dividers, on three rows (y 7, 34 and 61):

| Group | Row 1 | Row 2 | Row 3 |
|---|---|---|---|
| The patch | Online, Tx/Rx, Patch/Perf Mode, the levels | <, >, Load, the performance's name | the patch's name, its category |
| What plays | Slot A-D, Not G2 | Variation 1-8, Init | Voices, Poly/Mono/Legato |
| Load | Cycles, Mem | VA | FX |
| View | Module Bar, Panel | Cables: Hide, Dim | the cable colours, I/O (the lamps round the sockets) |
| Volume, Clock | the name and value | the dial | the clock's Run/Stop |
| Morphs | the name and value | the dial | the source |

Volume and Clock are drawn as the morph groups are (`render_morph_groups()`): name, value, a 24-unit dial, a button
under it, all at the same heights.

<, > and Load (CT, 2026-12-23, as the other plug-ins have) stand over the patch's name and beside the performance's, whichever
the mode steps: menuActions.c notes §17. Load opens a file, or with a G2 connected offers its banks too.

 A control's place is its row in `topbarControls.def`; the labels, the dividers and
the load table have theirs at the top of topbarRender.c. A new control goes in the group it belongs to, on a row.

## Prev and Next width (2027-01-01)

The two navigation buttons use a wider face and clickable rectangle. The following Load button
is positioned clear of them in `topbarControls.def`.

## 10. The voice count's colours (2027-01-01)

Red: the G2 assigned fewer than the patch asks for. Amber: this computer's own limit (sound-engine-notes §256) is lower, and no G2 has said otherwise. The tip gives both figures, and with no G2 how many one would have room for.

## 11. Cycles and memory with no G2 (2027-01-01)

`device_ready()` decides: the G2's report, or `sound_engine_patch_load()` (sound-engine-notes §255). The plug-in always works them out. From 100 the decimal goes, so that the figure keeps its width.
