# undo.c notes

The longer comments from `undo.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. `tUndoModuleReplacePayload`

A module swapped for another of the same group. Both images are complete tClipboardModules, so
undo and redo are the same operation with a different one — there is no need to work out what
changed. The CABLES are not in here: module_replace() brackets itself with undo_begin_cable_edit,
so the cable half arrives as its own adjacent entry.

## 2. `tUndoMidiCcPayload`

MIDI CC assignments are recorded as a before/after image of the whole slot's controller table,
for the same reason cable edits are: assigning a CC that another parameter already owns both
steals it from that parameter AND assigns it here, so a single click is two changes, and the
table is the only thing that describes the result honestly.

## 3. `snapshot_module()`

Everything about a module that has to survive being deleted and put back: type, position,
colour, up-rate, name, every variation's params, modes, morph amounts, and any custom param labels. The same
snapshot serves delete-undo, create-redo and the clipboard, which is why it is a tClipboardModule
rather than a private struct.

`recreate_module()` must also set `modeCount` and `actualParamCount`: they say how many of each a saved file writes. Until
2026-12-22 it did not, so a patch saved after undoing a delete had lost that module's modes and morphs. The record's six unknown
bits, the number of dials the file gave and the order of the MIDI controller table come back too, so the file is the same to
the byte. Replacing a module also records what a taller one pushed down (until 2026-12-25 undo left it there).

## 4. `apply_midi_cc()`

Drives the slot's controller table to the chosen image, then tells the G2 with ONE whole-patch
write. This used to replay a deassign per dropped CC followed by an assign per surviving entry,
which put it in exactly the position the bulk Tools sweep was in: each of those commands carries
the slot's patch version, that version only advances when the device's async 0x38 notification is
parsed, and back-to-back commands race it — so undoing a sweep of 120 assignments landed only
partly, silently. write_controllers() (protocol.c) sends the whole table inside a single
versioned command, which is both atomic and exact, so there is no over-apply to reason about.
See the bulk MIDI CC note in menus.c.

## 5. `gGlobalKnobEditOpen`

─── Global knob assignments ───────────────────────────────────────────────

Same shape as MIDI CC: assigning a knob that is already taken frees it first, so one click is
two changes and the table is what has to be recorded. Global knobs are performance-wide, hence
no slot on the payload.

## 6. `cable_sets_differ()`

Cables are compared as a SET, not as two ordered lists: deleting and re-creating a cable
moves it to a different index in the database array, so an identical patch can snapshot in a
different order. Keys are unique within a location, so with equal counts a one-way lookup is
a full set comparison.

## 7. `apply_module_replace()`

Puts the module back to one of its two images. The whole record is written rather than a diff:
a replace changes the type, the parameter count, the mode count, every parameter value and
possibly the name, and picking those apart afterwards would be a second chance to get the role
mapping wrong. update_module_up_rates() is not called here - the cable entry that always
accompanies this one calls it, and the two are applied together.

## 8. Steps and limits (`stack_push()`)

One click can push several entries: a deleted module, then the rates of the modules it fed. Each entry carries
`gEditorInputSerial`, which counts mouse, key and menu input; entries with the same number are one step and are undone and
redone together. The history keeps at most 100 steps, 8192 entries and 64 MB, and drops whole steps from the old end, never
the newest.

## 9. `undo_reconcile()`

An entry only makes sense against the patch it was made on. When something else replaces a slot's content (a patch chosen on
the G2, a reconnect, another slot set) `gPatchContentSerial` moves, and the entries for that slot are dropped, with those of
the performance, whose kept images hold the slot. A replaced performance drops every slot's. The G2's own settings
(`UNDO_SCOPE_G2`) survive. A bank load asked for here is expected instead (`undo_expect_bank_load()`) and becomes a step.

## 10. One history per document

The history hangs off the document, so each plug-in instance undoes only its own edits. `undo_invalidate()` may be called
from any thread; it only marks the history stale, and the next reconcile on the editor's thread clears it.

## 11. Settings

Synth Settings, Performance Settings and the master clock are kept as before-and-after copies. Putting one back changes only
the bytes that edit changed, so a setting the G2 has altered since is left alone.

## 12. Whole-patch edits

`undo_begin_patch_edit()` before, `undo_commit_patch_edit()` after: two images (undoImage.c), pushed only when they differ.
For edits that touch too much to list.

## 13. Module rates

Adding or deleting a module or cable makes `update_module_up_rates()` work out every module's rate again, which can change
modules the edit never touched, and the cables from them. Those changes are an entry of their own in the same step. While
undo is putting things back the calculation is skipped (`undo_applying()`), or it would overrule the rates being restored.

A paste is recorded with the rates its modules and the colours its cables ended with, not those on the clipboard: redoing it happens after the rates
were put back, when the modules are not there yet.

## 14. What has no undo

Not edits to the sound: the split position, zoom, cable visibility, the slot and variation shown, clock run and stop, and
buttons that act only while held. Bank Store, Delete and Restore write to the G2's memory and cannot be taken back.
Mutator auditions are undone by not keeping them. Changing between patch and performance mode, and loading a performance
from a bank, clear the history.

## 15. The cables a delete leaves behind

A delete records every cable of its location, not only those of the modules that go. Deleting a module that feeds a chain of
input-to-input cables leaves the rest of the chain with no source, and it turns white; those cables are not the module's own, so
until 2026-12-25 undoing the delete left them white. Undo writes back the cables the delete took, each in the place it had in the
list (`write_cable_at()`), and only recolours the others.
