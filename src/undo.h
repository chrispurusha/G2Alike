/*
 * The G2Alike application.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/undo.h.md - "// notes §k" refers there.

#ifndef UNDO_H
#define UNDO_H

#include <stdbool.h>
#include <stdint.h>
#include "types.h"

typedef struct {
    tModuleKey key;
    uint32_t   oldColumn;
    uint32_t   oldRow;
    uint32_t   newColumn;
    uint32_t   newRow;
} tUndoMoveEntry;

// Snapshot gSelection + all touching cables, push as a delete command.
void undo_push_delete_selection(void);

// Record module position changes (called after drop).
void undo_push_move(uint32_t slot, uint32_t location, tUndoMoveEntry * entries, uint32_t count);

// Record a paste operation so it can be undone and redone. displaced/displacedCount carry the
// modules the paste pushed down its column to make room, so undo restores them in the same step
// that removes the pasted modules; redo needs no such list, as the paste re-derives it.
void undo_push_paste(uint32_t slot, uint32_t location, uint32_t anchorCol, uint32_t anchorRow, tModuleKey * pastedKeys, uint32_t pastedCount, const tClipboardModule * clipModules, uint32_t clipModuleCount, const tClipboardCable * clipCables, uint32_t clipCableCount, tUndoMoveEntry * displaced, uint32_t displacedCount);

// notes §1
void undo_begin_cable_edit(uint32_t slot, uint32_t location);
void undo_commit_cable_edit(void);

// notes §2
void undo_push_create_module(tModuleKey key, tUndoMoveEntry * displaced, uint32_t displacedCount);

// Record a module colour change (old → new).
void undo_push_module_colour(tModuleKey key, uint32_t oldColour, uint32_t newColour);

// MIDI CC assignment changes, bracketed like cable edits: assigning a CC another parameter owns
// is two changes at once (steal, then assign), so the slot's whole controller table is snapshotted
// rather than the individual entries. Commit pushes nothing if the table came out unchanged.
void undo_begin_midi_cc_edit(uint32_t slot);
void undo_commit_midi_cc_edit(void);

// Global knob assignments, bracketed like the MIDI CC pair and for the same reason. Performance-
// wide, so no slot argument.
void undo_begin_global_knob_edit(void);
void undo_commit_global_knob_edit(void);

// Record a single param value change (old → new). variation ignored for modes.
void undo_push_param_change(tModuleKey key, uint32_t paramIndex, uint32_t variation, uint32_t oldValue, uint32_t newValue);
void undo_push_mode_change(tModuleKey key, uint32_t modeIndex, uint32_t oldValue, uint32_t newValue);

// Record params 0..count-1 of one variation changing together (a DrumSynth preset), as one step.
void undo_push_param_block(tModuleKey key, uint32_t variation, uint32_t count, const uint8_t * oldValues, const uint8_t * newValues);

// Record knob assignment change. idx2 == -1 if only one knob changed.
void undo_push_knob(uint32_t slot, uint32_t idx1, const tKnob * before1, const tKnob * after1, int32_t idx2, const tKnob * before2, const tKnob * after2);

// Record a module name change (old → new).
void undo_push_module_name(tModuleKey key, const char * oldName, const char * newName);

// Record a Patch Mutator "Exclude From Mutation" toggle (old → new). Applying (undo/redo) also
// sends the change live via send_mutation_lock_value() - see its comment in protocol.h/defs.h.
void undo_push_module_exclude(tModuleKey key, uint8_t oldValue, uint8_t newValue);

// Record a module swapped for another of the same group. Both images are complete, so undo and
// redo are the same operation with a different one. module_replace() brackets itself with
// undo_begin_cable_edit as well, and that entry carries the cables.
void undo_push_module_replace(tModuleKey key, const tClipboardModule * before, const tClipboardModule * after);

// Record a param label change (old → new). oldSet/newSet indicate whether
// a custom label existed before/after.
void undo_push_param_name(tModuleKey key, uint32_t paramIndex, uint32_t labelIndex, const char * oldName, bool oldSet, const char * newName, bool newSet);

// Patch-descriptor field identifiers for undo_push_patch_descr.
#define UNDO_PATCH_DESCR_VOICE_COUNT    0u
#define UNDO_PATCH_DESCR_MONO_POLY      1u
#define UNDO_PATCH_DESCR_CATEGORY       2u

// Record a change to one field of gPatchDescr[slot]. Use the constants above.
void undo_push_patch_descr(uint32_t slot, uint8_t which, uint8_t oldValue, uint8_t newValue);

// Record a patch name change (old → new).
void undo_push_patch_name(uint32_t slot, const char * oldName, const char * newName);

// Record a perf name change (old → new).
void undo_push_perf_name(const char * oldName, const char * newName);

// Perf-setting field identifiers for undo_push_perf_setting.
#define UNDO_PERF_SLOT_ENABLED      0u
#define UNDO_PERF_SLOT_KEYBOARD     1u
#define UNDO_PERF_SLOT_HOLD         2u
#define UNDO_PERF_KEYBOARD_RANGE    3u

// Record a change to one perf-settings boolean. slot is the slot index for
// per-slot fields; ignored for UNDO_PERF_KEYBOARD_RANGE.
void undo_push_perf_setting(uint8_t which, int32_t slot, uint8_t oldValue, uint8_t newValue);

// Record a morph amount (morphRange as stored: 0-127 up, 129-255 down).
void undo_push_param_morph(tModuleKey key, uint32_t paramIndex, uint32_t variation, uint32_t group, uint8_t oldRange, uint8_t newRange);

// A settings panel's dial, from press to release: one step holding where it started and ended.
void undo_begin_dial_edit(tModuleKey key, uint32_t paramIndex, uint32_t variation);
void undo_commit_dial_edit(void);

// Synth settings, performance settings and the tempo. Commit pushes nothing if none changed.
void undo_begin_settings_edit(void);
void undo_commit_settings_edit(void);
void undo_push_tempo(uint8_t oldBpm, uint8_t newBpm);

// Anything that rewrites much of a patch: kept whole, before and after. scope is a slot, or
// UNDO_SCOPE_PERF (undoImage.h) for the performance. Commit pushes nothing if nothing changed. undo.c notes §12
void undo_begin_patch_edit(uint32_t scope);
void undo_commit_patch_edit(void);

// The G2 is about to load a bank patch into this slot; the step is made when it has arrived. undo.c notes §9
void undo_expect_bank_load(uint32_t slot);

// What update_module_up_rates() is about to change, and has changed; it leaves rates alone while a step
// is being undone or redone. undo.c notes §13
bool undo_applying(void);
void undo_begin_up_rates(uint32_t slot, uint32_t location);
void undo_commit_up_rates(void);

// Drops what no longer applies because the G2 put another patch in place. UI thread, no lock held.
void undo_reconcile(void);

// The whole patch database has been replaced from outside; any thread. The UI thread clears.
void undo_invalidate(void);

void undo_register_menu_bar(void);

bool undo_can_undo(void);
bool undo_can_redo(void);
void undo_undo(void);
void undo_redo(void);
void undo_clear(void);

#endif /* UNDO_H */
