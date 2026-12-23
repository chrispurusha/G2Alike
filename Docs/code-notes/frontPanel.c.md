# frontPanel.c notes

The longer comments for `frontPanel.c`, numbered; the code points at each as `// notes §k`. The design and
the decisions behind it are in `Docs/front-panel-mode-design.md`.

## 1. file scope

THE G2 KEYBOARD'S FRONT PANEL IN PLACE OF THE PATCH CANVAS, switched from the topbar's Panel button or
Tools > Show Front Panel / Show Editor. The menu bar and topbar stay; only the module
panes, split bar, scrollbars and dragged cable give way (graphics.c and plugin/g2Draw.c). The mode is a
document field, so every G2Alike instance has its own; the application remembers it in the preference
`frontPanelMode`, G2Alike in its state record as `panel=`.

First version (CT): the four displays, eight knobs, eight buttons, the PARAMETER PAGES buttons and the
PATCH SETTINGS / GLOBAL PANEL button.

## 2. `render_page_position()` and `position_is_button()`

ONE ASSIGNMENT PER POSITION. Each of the eight positions holds one parameter; `isLed` in the knob
record says whether the G2 puts it on the knob (0) or on the button under it (1). So a position draws a
live knob or a live button, never both, and the other is drawn blank.

A knob whose parameter the canvas drags as a dial is the canvas's own widget, `render_param_common()`
drawn into mainArea. That function registers the canvas's click handler for it, so press, drag (the
rotary rect captured at press), Alt-drag morphs, undo and right-click all come with it, in the
application and the plug-in, with no input code here. It draws its name and value ABOVE the dial
(value at dialY - textH, name at dialY - 2 textH). SynthLib's `set_dial_text_gap()` lifts those two
rows while the panel draws, so they land on the display's lines 2 and 3 and the dial sits clear below
the box; the panel's own lines 2 and 3 use the same rows. The gap goes back to 0 for the canvas.

## 3. `settings_button_click()`

PATCH SETTINGS / GLOBAL PANEL, as on the G2 (manual pp.33-34): a press switches the displays between
the Parameter Pages and the eight patch settings; Shift + press, or a second press within 400 ms,
switches to the performance's Global Parameter Pages, and from there a press goes back. A PARAMETER
PAGES button pressed during Patch Settings returns to the pages.

## 4. `tSettingKind`

WHERE EACH PATCH SETTING LIVES. Most are parameters of the hidden modules in locationMorph, and they are
PER VARIATION (sound-engine-reference §63a; CT 2026-10-08): the panel reads, writes, sends and undoes
them in the slot's active variation, through `send_param_value()`, as the topbar's Volume dial does. The
Patch Settings panel does the same since the same day; both go through `patch_settings_variation()`. The master clock is the instrument's
(gGlobalSettings), and voices and mono/poly are the patch descriptor's.

## 5. `kSettings`

THE PANEL'S OWN ORDER, knob over button, left to right (manual p.34): Master Clock rate / Run-Stop;
Voices / Poly-Mono-Legato; Arpeggiator period / On; Arp direction / range; Vibrato depth / source;
Glide rate / mode; Bend range / On; Patch Level / Mute. Voices are stored 0-31 and shown + 1, and a
Mono or Legato patch shows 1, as the topbar does. The arpeggiator's four periods are the Patch
Settings panel's; its dropdown offers fourteen, and which the G2 has is open (todo).

## 6. `front_panel_set_active()`

THE SELECTION IS CLEARED ON THE WAY IN. Delete, Cut and the rest are guarded in key_callback() while
the panel is up, but clearing the selection as well means nothing invisible can be acted on by a
path that guard does not know about.

## 7. in `render_page_position()`

DASHES FOR THE SAME MODULE, as the G2 displays them (manual p.38): when the position before is on the
same module, line 1 shows dashes instead of repeating the name. A global page names the slot too
("A:OscB"), because a global page's knobs can be on any slot's patch.

## 8. `front_panel_render()`

A FIXED LAYOUT IN mainArea UNITS, centred, the displays between 170 and 300 wide: the canvas widgets
drawn into it measure their text in those units, so the panel cannot simply be scaled. (Since 2026-12-22 the
widest is 252 - §14.) The area runs
from below the topbar and palette band to the bottom of the window. `set_click_region_clip(NULL)`
first: the last pane drawn would otherwise leave its clip on every region registered here.

INCLUDE defs.h FIRST. It defines G2ALIKE, and synthlibDefs.h picks the G2's 80-unit topbar only when
that is already defined; included after frontPanel.h, it gave TOP_BAR_HEIGHT 0 and drew the whole
panel 80 units high, under the topbar.

## 9. `tPanelDrag`

ONE DRAG FOR THE KNOBS THE CANVAS DOES NOT DRAG: a patch setting (the canvas would give any
locationMorph parameter a range of 128), and an assigned parameter that is a switch or a list, which
the G2's knob steps through. Started from the knob's own click region, moved from canvasDrag.c's
gesture table (`canvasGesturePanel`) so the application and the plug-in share it, and finished by
the same region's release or release-outside, which pushes one undo for the gesture.
`stop_dragging()` finishes it too. A parameter knob pressed and released without moving acts as a
click on its canvas widget would - a switch steps, a list opens.

## 10. the PARAMETER PAGES buttons

LAID OUT AS ON THE G2 (CT): the row buttons A-E down the right, the column buttons 1-3 across to the
left of E, level with it. A row and a column together pick one of the fifteen pages; each set lights
its selection. Patch and Global pages keep separate selections.

## 11. `display_line()` and `position_button()`

ONE CENTRE LINE PER POSITION (CT): the half of the display above a knob, the knob and the button under
it are all centred on it, as on the G2. The canvas widget cannot centre its own text - it draws name
and value left-aligned from the dial's edge - so the panel hides that text (SynthLib's
`set_dial_text_hidden()`) and draws both lines itself, the value being the very string the widget
formatted (`render_param_last_value_text()`).

## 12. `panel_button()`

THE LED SAYS IT, NOT THE BUTTON (CT): every panel button is a black cap with a pale line (grey until 2026-12-22) and carries a small LED above it, lit
for on - a position's switch, the selected page row and column, Patch Settings. Red, as the G2's are.

## 13. the colours and materials

ONE FAMILY WITH THE OTHER INSTRUMENT PANELS (CT 2026-12-22, second pass): bright red casing, navy surround, blue-grey
sections with darker plates, black domed caps in a black LED ring that is flat at its foot, long rubber buttons in
square slots, lime displays in black. White lettering is a button's own function, navy its second one (Shift).

A knob's ring is drawn OVER the canvas's own dial, which still owns the drag, the undo and the value. A second LED, amber,
shows where the morph group in hand takes the parameter. A position whose knob does nothing has its ring dark.

## 14. the layout

AT THE INSTRUMENT'S OWN POSITIONS (CT 2026-12-22: "there are actually more buttons and dials on the real G2", "positions
for the G2 layout are not all correct"). Every place in the file is in units measured from the manual's drawing of the
panel (p.25); lettering that differs there from the instruments sold follows the instrument (System / Dump One, Patch /
Dump CC, Perf.Mode, rows A-E and columns 1-3). `front_panel_render()` works out one scale and `at_x()`, `at_y()` and
`area()` apply it, so the whole panel grows with the window.

IN A NARROW WINDOW THE CASING RIGHT OF THE CONTROLS GOES FIRST: below `FP_SMALLEST` the lettering would be too small, so the
panel is narrowed from `FP_WIDE` towards `FP_NARROW` and the keys are squeezed to fit under the controls.

ALL FIVE DISPLAYS ARE ONE SIZE, three lines (CT 2026-12-22). The instrument's have two; Display Mode chooses there which two
of the three to see, so here it has nothing to do.

MORPH turns the VARIATIONS buttons into the morph group buttons (§17). Slots and variations go through the topbar's own
handlers (`topbar_select_slot()`, `topbar_select_variation()`), so Shift links variations here too.

## 15. the performance controls

PLAYED, NOT EDITED. The pitch stick, mod wheel, the two global wheels, the control pedal and the sustain pedal
move the local engine's controllers exactly as MIDI does. They change no patch data, so nothing is undone and the
patch is not marked as changed. The stick springs back when it is let go; the sustain pedal latches on a click,
as one mouse cannot hold it and play.

THEIR POSITIONS ARE READ BACK FROM THE ENGINE each frame, not kept here, so a wheel moved over MIDI or by a
plug-in's host moves on the panel as well.

THEY DO NOT REACH THE G2. No message is known that moves a G2's own wheels from the computer, so with a G2 connected
these play only the local engine. In the plug-in they do not write to the host's parameters either.

## 16. A button held down is drawn down (2026-12-22, CT)

The panel's buttons act on release, so until then nothing showed. `button_held()` keeps where the press was, and
`panel_button()` draws the button that holds that point pressed in, its pale line dimmed and a little lower. A
drag off the button leaves it down until the mouse is let go, as a module's buttons do (moduleGraphics notes §105).

## 17. What the lamps, rings and displays show (2026-12-22, CT)

As the instrument's own panel behaves:

- PATCH SETTINGS leaves the displays' top line empty: what each position holds is printed above it.
- A lamp there is lit for ON. Voices (Poly, Mono, Legato) and the arpeggio's range are choices that are never off, so
  theirs never lights. Vibrato and Glide light for anything but Off.
- In Mono and Legato the voice count means nothing: no number, and a dark ring.
- MORPH turns the eight Variation buttons into the morph groups with none lit. One press lights a group, and while it is
  lit the knobs set that group's range instead of the parameter (`front_panel_morph_editing()`, the canvas's Alt-drag);
  the same button again, or Morph, lets go. On the instrument it is held or latched; one mouse can only latch.
- On the GLOBAL pages a variation is chosen for every enabled slot at once (`select_variation_all_slots()`).
- Every position's button goes down when pressed, with or without anything assigned to it.

The LEDs over the slots: above, the slots the keyboard plays; below, the active ones, the selected one always.

## 18. the keys

37, one at a time under the mouse, sliding from key to key while it is held down. They play through `virtual_keyboard_play()`,
the Virtual Keyboard panel's own path, so the G2 and the local engine both sound, and move with Octave Shift. The four LEDs
above them mark the split point (§21).

## 19. the buttons that came with the full layout, and Shift

SHIFT LATCHES for the next button, as one mouse cannot hold it; the computer's Shift key does the same. What each does here:

| Button | Does | With Shift |
|---|---|---|
| System | Synth Settings | - |
| Patch | Patch Settings panel | - |
| Store | saves over the file the patch or performance came from, or asks for one | Store As: asks for a file |
| Navigator, rotary dial | §20 | - |
| Load Patch | loads what the dial chose; with nothing chosen, opens a file | |
| Slot A-D | selects | active or not |
| KB Split | §21 | moves the split point |
| Octave Shift | the slot's | left: the whole keyboard's instead; its LEDs are then inverted |
| KB Hold | the panel's keys stay down, and the slot's Hold setting is sent | Panic: every note off |
| Focus/Copy | copies the variation in use to the next one pressed | - |

"-" and Display Mode, Sub Func, Perf. Transfer, Master Level and Mic Level are there for the look of the instrument; a dead
button says so on the main display. The MIDI LED is lit while a voice sounds.

## 20. the rotary dial

Steps through the patch files (performance files in Performance mode) in the folder of the file last opened, by name, showing
each on the main display; nothing loads until Load Patch, whose LED is lit meanwhile. Navigator left and right step by one, up
and down by ten. The folder is read again at each step, so it is never out of date. With no file opened yet there is no
folder, and Load Patch opens the file browser.

## 21. KB Split

Performance mode only, as on the instrument: slots A and B play below the split point and C and D from it up, by setting the
performance's key ranges and switching them on. Off gives every slot the whole keyboard again. Undo covers the switch, not the
ranges.
