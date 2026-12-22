# blockLibrary.c - notes

The longer explanations behind `src/blockLibrary.c`, numbered; the code points here as `// notes §k`. The design is
`Docs/building-blocks-design.md`.

## 1. The list

Every `.pch2` and `.pchx` in the blocks folder and its subfolders, to a depth of four, sorted by group (the subfolder's path)
and then by name; the folder's own files have no group. At most 1024 blocks and 8192 folder entries are looked at, and a file
over 256 KB is passed over, so that choosing a huge folder by mistake cannot hang the editor. A file is only skimmed for its
notes and its module count; it is read as a patch when it is picked. The list is made again when the panel opens and after a
block is saved.

The folder is remembered from the last scan, so an index handed out by it stays good if the setting changes in between.

## 2. Notes and tags in the file

The patch notes hold `[key: value]` lines and then free text (building-blocks-design.md). Only the notes section and the
file's checksum are written again; every other byte of the file is left as it was. The header lines other than tags are kept
word for word. Lines end in a plain newline.

## 3. Favourites

`favourites.txt` in the blocks folder, one path a line, relative to the folder, so that moving the folder keeps them. A line
naming a block that is not there is kept: the block may only be missing for now.
