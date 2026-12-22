# undoImage.c - notes

The longer comments of `src/undoImage.c`, numbered; the code points here as `// notes §k`.

## 1. `undo_image_take()`

A whole patch or performance kept in memory, for the edits that replace one: opening a file, New Patch, a bank load,
copying a variation, the topbar's patch volume. It is the file the Save command would write, in the extended form
(`.pchx` / `.prfx`), so engine-only modules and sample paths come back too, with what a file does not hold beside it: the
name, the saved path, the bank it came from and patch or performance mode. Using the file writer means anything a saved
patch keeps, undo keeps.

## 2. `put_origin()`

Where the patch was opened from is put back only where the edit changed it. A Save made after the edit moves the path on,
and undoing the edit must not point the next Save at the older file.

## 3. in `put_slot()`

The variation on screen is a choice, not an edit, so it stays where it is when a patch is put back.

## 4. in `undo_image_put()`

With a G2 connected, patch and performance mode hold two separate sets of slots (slotSets.c). An edit that also changed
the mode is undone by changing the mode back: the other set is still there, and writing over it would lose it.
