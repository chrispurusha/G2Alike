# tips.c notes

The words that show when the pointer rests on something (2027-01-01). SynthLib's tooltip.c decides when one shows and draws it
(its notes: `SynthLib/Docs/code-notes/tooltip.md`); this file holds the words for the modules and passes them on.

## 1. The tables

`kAbout` says what each module is for, by its name in `gModuleProperties`: the palette's tiles and a module's own name show it.
`kParams`, `kModes`, `kJacks` and `kLamps` say what the controls are for. A row names its modules and its controls by pattern
(`synthlib_help_matches()`: `*` anything, `#` a number, `|` or), and the FIRST row that fits is used, so a particular one goes
above a common one. A control is matched by three things, any of which will do: its number on the module (`p3`, `m0`, `i1`, `o0`),
the label on the face, or its role in `gModuleRoleList`. Numbers and roles are for controls the face does not name.

A row with no help is a control deliberately left without words. Only RndClkA's Dice is: what it does to the sound has not been
settled.

A new module needs a row in `kAbout`, and rows for whatever the common ones do not already cover. Plain words, no more than 200
characters, ASCII only (the glyph atlas has nothing else).

## 2. The name and the value

The first line is the module's name, the control's and what it is set to. The control's name is the user's own if it has been
given one, then the row's, then the face's label. A `#` in a row's name becomes the number of the control among those of its
module that the same row covers: "Level #" on a mixer's third dial is "Level 3". KeyQuant's keys are note names, from its E.

The value is the text the face shows, handed over by the code that drew it. Lamps and buttons whose two texts are the same read
On or Off, and a button that only acts (Rnd, Clr) has none.

## 3. The canvas and everything over it

Everything says its words as it is drawn, so what is drawn last over a point is what answers. Anything that hides what is beneath
calls `tip_cover()` with its rectangle first: the top bar, the module bar, the front panel and each floating panel.

The canvas needs more care, since a module can run under the top bar or out of its pane. `tip_canvas()` and the module calls
answer only inside `module_area()`, the pane being drawn, and keep their words until `tips_canvas_done()`, which drops whatever
SynthLib's buttons said for themselves out there. The rectangles are those the clicks use, already on the screen's scale. Only a
module's NAME answers for the module: its whole face would put a tip in the way of every drag.

The parameter pages and the front panel draw the canvas's own dials in `mainArea`; `tip_param()` is then told it is not on the
canvas.

Drawn by the popup list just under the menus (`TIPS_POPUP`), so above the floating panels and below menus, browsers and alerts.
None shows while one of those is open, nor during a drag.

## 4. Waking up

The application sleeps in `glfwWaitEvents()`, so a tip that is due would wait for the next event. `tips_wait()` is how long until
one is, and `wait_events()` (graphics.c) sleeps no longer than that; one frame is drawn when the time comes, and none after it.
The plug-in's meter timer asks the same thing (`g2_draw_tip_due()`), as it otherwise draws only while the engine runs.

A host can have several editors open, and they share SynthLib's one tip. Only the editor the pointer was last in
(`g2_input_pointer_is_ours()`) says it is here, and the wait belongs to the document whose frame began it.

## 5. Turning them off

Controls > Tooltips, and the ? key once no name field, panel or shortcut has taken it. Kept as `tooltips` in the APPLICATION's
settings file, shared with the plug-in as the looks are (persistence notes §3). On unless turned off.

## 6. Checking

`HOVER <x> <y>` in the backdoor rests a pointer there without moving the real one (backdoor notes §32).
