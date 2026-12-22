# Building blocks

Living design note. Asked for by CT (2026-12-22), after the Library in the NordModularG2-Editor project: keep a set of
connected modules and drop it into any patch.

## Built (2026-12-22)

- Right-click a module or a selection: **Save as Block...**. Right-click the canvas: **Insert Block...**.
- The code is `src/blockFile.c`, its notes `Docs/code-notes/blockFile.c.md`. The browser remembers its own folder.
- **Tools > Building Blocks**: a panel listing the blocks folder by group, with a search over names, groups, tags and notes,
  favourites, the picked block's shape, and its tags and notes to edit. Drag a block onto the patch, double-click it, or Insert.
  `src/blocksPanel.c` and `src/blockLibrary.c`, with their notes in `Docs/code-notes/`.
- The blocks folder is where the first block was saved, or the one chosen with the panel's Folder... button.
- Backdoor: `SAVEBLOCK <path>`, `INSERTBLOCK <VA|FX> <column> <row> <path>`, `BLOCKS OPEN|CLOSE|FOLDER <path>`,
  `PANELS DOWN|MOVE|UP|KEY|TYPE ...`, `UNDO`, `REDO`.

## The file

A plain `.pch2` with one area in it, its modules at the top left: the same shape as that project's Library items, so files can
be shared either way. Six of theirs were read, inserted and given new tags and notes (2026-12-22).

What is shared beyond the patch itself:

- the group is the subfolder a file is in;
- the patch notes start with `[author: ]`, `[license: ]`, `[source: ]`, `[tags: a, b]` and `[assignments: ...]` lines, then
  free text. G2Alike shows and edits the tags and the text, and keeps the other lines as they are.

Favourites are not in the file. That project keeps them in its settings; G2Alike keeps them in `favourites.txt` in the blocks
folder.

## Next

- Offer the block's knob and MIDI CC assignments when it is inserted.
- Rename, move to another group and delete from the panel.
