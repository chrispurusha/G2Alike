# blockFile.c notes

The longer comments for `blockFile.c`; the code points at each as `// notes §k`. The design is in
`Docs/building-blocks-design.md`.

## 1. Building blocks (2026-12-22)

The selected modules and the cables between them, saved as a file and inserted into any patch. A block is an ordinary
`.pch2` (`.pchx` with a Sampler in it), so it also opens as a patch, and any patch file can be inserted.

The menus only ask: `block_save_begin()` and `block_insert_begin()` post to the GUI queue, and the application
(graphics.c) and the plug-in (g2Draw.c) open the browser from their frame, as for a sample (menuActions notes §15). Where
to insert is taken when the menu is used. If another slot has been selected by the time a file is chosen, nothing is inserted.

A block is built and read in a document of its own (globalVars.h), selected on this thread for the time it takes, so the
patch code is used as it is and the patch on screen is never touched. That document must not reach the sound engine: its
`engineIndex` is 0, which is somebody else's.

## 2. What a block holds

One area's modules, moved so the leftmost is in column 0 and the topmost in row 0, with every variation, morph range, label
and name; the cables with both ends selected; knob and MIDI CC assignments of those modules; and the patch's own settings
(volume, glide, morph groups and their names, voices), so that it plays the same when opened as a patch. The patch's notes are
left out: they are about the patch.

## 3. What is inserted

The Voice Area's modules, or the FX Area's when the Voice Area is empty, into the area clicked, as a paste with one undo.
Morph ranges come with them and answer to the same-numbered groups of the patch they land in. Knob and MIDI CC assignments
stay in the file: the patch's own knobs are not taken over. Performances are refused, and so is a block that would take the
area past 127 modules.
A cable coloured by hand can go back to its signal's colour when a module's rate is worked out afresh, as after any edit
(protocol notes §20).
