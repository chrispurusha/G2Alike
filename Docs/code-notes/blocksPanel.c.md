# blocksPanel.c - notes

The longer explanations behind `src/blocksPanel.c`, numbered; the code points here as `// notes §k`. The design is
`Docs/building-blocks-design.md`.

## 1. The dragged block

Drawn as its modules' own faces where they would land, as the palette draws a dragged module, with the click regions clipped
away so that a face being dragged cannot be clicked. Cables are not drawn. It is drawn before the panel's own chrome, so the
panel stays in front.

A block dropped outside the panes, on any floating panel, or while the front panel is shown, is abandoned.

## 2. Moves, releases and the wheel

A drag starts on the panel and ends on the canvas, so the coordinator (floatingPanels.c) hands moves and releases here first,
whichever panel is in front. A drag starts after four units, so a click only picks. In the application a move with no button
down means the release went missing, and the drag is abandoned. The wheel goes to the list only when this panel is the front
one under the pointer.

## 3. Typing

The search, tags and notes fields take the keyboard through textEdit.c, in the application and the plug-in alike. Search acts
as it is typed. Tags and notes are written to the file when the field is left; Escape puts them back. `]` is refused in tags,
because it would end the line in the file.
