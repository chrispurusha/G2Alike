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
// Notes: Docs/code-notes/undo.c.md - "// notes §k" refers there.

#include <stdlib.h>
#include <string.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "globalVars.h"
#include "dataBase.h"
#include "msgQueue.h"
#include "moduleResourcesAccess.h"
#include "protocol.h"
#include "menus.h"
#include "selection.h"
#include "cableChain.h"
#include "undoImage.h"
#include "patchAdjuster.h"
#include "menuBar.h"
#include "undo.h"

#define UNDO_MAX_STEPS      (100)               // notes §8
#define UNDO_MAX_ENTRIES    (8192)
#define UNDO_MAX_BYTES      (64u * 1024u * 1024u)

// ─── Internal payload types ────────────────────────────────────────────────

typedef struct {
    uint32_t fromIndex;
    uint32_t fromIoCount;
    uint32_t toIndex;
    uint32_t toIoCount;
    uint32_t linkType;
    uint32_t colour;
    uint32_t place;            // in the location's list, so a saved file keeps its order
} tUndoCableEntry;

// A knob or global knob assignment, paired with the position it occupied — the position is what a
// restore needs and what the entry itself does not carry.
typedef struct {
    uint32_t knobIndex;
    tKnob    knob;
} tUndoKnobEntry;

typedef struct {
    uint32_t    knobIndex;
    tGlobalKnob knob;
} tUndoGlobalKnobEntry;

typedef struct {
    uint32_t             slot;
    uint32_t             location;
    uint32_t             moduleCount;
    tClipboardModule *   modules;     // malloc'd
    uint32_t             cableCount;
    tUndoCableEntry *    cables;      // malloc'd
    // What clear_assignments_for_module() releases as the modules go, so undo can hand it back.
    uint32_t             knobCount;
    tUndoKnobEntry       knobs[MAX_NUM_KNOBS];
    uint32_t             globalKnobCount;
    tUndoGlobalKnobEntry globalKnobs[MAX_NUM_KNOBS];
    uint32_t             controllerCount;
    tController          controllers[MAX_NUM_CONTROLLERS];
    uint32_t             tableCount;                      // the slot's whole table, for its order
    tController          table[MAX_NUM_CONTROLLERS];
} tUndoDeletePayload;

// notes §1
typedef struct {
    tModuleKey       key;
    tClipboardModule before;
    tClipboardModule after;
} tUndoModuleReplacePayload;

// Before/after images of every cable in one location — see undo_begin_cable_edit().
typedef struct {
    uint32_t          slot;
    uint32_t          location;
    uint32_t          beforeCount;
    tUndoCableEntry * before;    // malloc'd
    uint32_t          afterCount;
    tUndoCableEntry * after;     // malloc'd
} tUndoCableEditPayload;

typedef struct {
    uint32_t       slot;
    uint32_t       location;
    uint32_t       count;
    tUndoMoveEntry entries[MAX_NUM_MODULES];
} tUndoMovePayload;

typedef struct {
    uint32_t           slot;
    uint32_t           location;
    uint32_t           anchorCol;
    uint32_t           anchorRow;
    uint32_t           pastedCount;
    tModuleKey         pastedKeys[MAX_NUM_MODULES];
    uint32_t           clipModuleCount;
    tClipboardModule * clipModules;                // malloc'd copy
    uint32_t           clipCableCount;
    tClipboardCable *  clipCables;                 // malloc'd copy
    uint32_t           displacedCount;
    tUndoMoveEntry     displaced[MAX_NUM_MODULES]; // modules the paste pushed down its column
} tUndoPastePayload;

typedef struct {
    tModuleKey key;
    uint32_t   index;    // param index or mode index
    uint32_t   variation;
    uint32_t   oldValue;
    uint32_t   newValue;
    bool       isMode;
} tUndoParamPayload;

typedef struct {
    tModuleKey key;
    uint32_t   variation;
    uint32_t   count;    // params 0..count-1
    uint8_t    oldValue[MAX_NUM_PARAMETERS];
    uint8_t    newValue[MAX_NUM_PARAMETERS];
} tUndoParamBlockPayload;

typedef struct {
    uint32_t slot;
    uint32_t count;       // 1 or 2
    uint32_t index[2];
    tKnob    before[2];
    tKnob    after[2];
} tUndoKnobPayload;

typedef struct {
    tModuleKey key;
    char       oldName[CLAVIA_NAME_SIZE + 1];
    char       newName[CLAVIA_NAME_SIZE + 1];
} tUndoModuleNamePayload;

typedef struct {
    tModuleKey key;
    uint32_t   paramIndex;
    uint32_t   labelIndex;  // Which name OF that parameter — only a Channel Select group has more than one
    char       oldName[PROTOCOL_PARAM_NAME_SIZE + 1];
    bool       oldSet;
    char       newName[PROTOCOL_PARAM_NAME_SIZE + 1];
    bool       newSet;
} tUndoParamNamePayload;

typedef struct {
    uint32_t slot;
    uint8_t  which;
    uint8_t  oldValue;
    uint8_t  newValue;
} tUndoPatchDescrPayload;

typedef struct {
    tModuleKey key;
    uint8_t    oldValue;
    uint8_t    newValue;
} tUndoModuleExcludePayload;

typedef struct {
    uint32_t slot;
    char     oldName[CLAVIA_NAME_SIZE + 1];
    char     newName[CLAVIA_NAME_SIZE + 1];
} tUndoPatchNamePayload;

typedef struct {
    char oldName[CLAVIA_NAME_SIZE + 1];
    char newName[CLAVIA_NAME_SIZE + 1];
} tUndoPerfNamePayload;

typedef struct {
    uint8_t which;
    int32_t slot;
    uint8_t oldValue;
    uint8_t newValue;
} tUndoPerfSettingPayload;

// Add Module. The snapshot is taken AFTER creation so redo restores exactly what was made,
// defaults and all, rather than re-deriving it and hoping the defaults never change.
typedef struct {
    uint32_t         slot;
    uint32_t         location;
    tClipboardModule module;
    uint32_t         displacedCount;
    tUndoMoveEntry   displaced[MAX_NUM_MODULES]; // modules the new one pushed down its column
} tUndoCreatePayload;

typedef struct {
    tModuleKey key;
    uint32_t   oldColour;
    uint32_t   newColour;
} tUndoModuleColourPayload;

// notes §2
typedef struct {
    uint32_t    slot;
    uint32_t    beforeCount;
    tController before[MAX_NUM_CONTROLLERS];
    uint32_t    afterCount;
    tController after[MAX_NUM_CONTROLLERS];
} tUndoMidiCcPayload;

typedef struct {
    tGlobalKnob before[MAX_NUM_KNOBS];
    tGlobalKnob after[MAX_NUM_KNOBS];
} tUndoGlobalKnobPayload;

typedef struct {
    tModuleKey key;
    uint32_t   paramIndex;
    uint32_t   variation;
    uint32_t   group;
    uint8_t    oldRange;
    uint8_t    newRange;
} tUndoMorphPayload;

typedef struct {
    tUndoImage * before;
    tUndoImage * after;
} tUndoImagePayload;

// notes §11
typedef struct {
    tSynthSettings synth;
    tPerfSettings  perf;
    uint8_t        masterClock;
} tUndoSettings;

typedef struct {
    tUndoSettings before;
    tUndoSettings after;
} tUndoSettingsPayload;

typedef enum {
    eUndoCmdMove,
    eUndoCmdDelete,
    eUndoCmdPaste,
    eUndoCmdParam,
    eUndoCmdKnob,
    eUndoCmdModuleName,
    eUndoCmdParamName,
    eUndoCmdPatchDescr,
    eUndoCmdPatchName,
    eUndoCmdPerfName,
    eUndoCmdPerfSetting,
    eUndoCmdModuleExclude,
    eUndoCmdCableEdit,
    eUndoCmdCreate,
    eUndoCmdModuleColour,
    eUndoCmdMidiCc,
    eUndoCmdGlobalKnob,
    eUndoCmdModuleReplace,
    eUndoCmdParamBlock,
    eUndoCmdMorph,
    eUndoCmdImage,
    eUndoCmdSettings,
    eUndoCmdUpRates,
} tUndoCmdType;

#define UNDO_SCOPE_G2    (UNDO_SCOPE_PERF + 1u)   // the G2's own settings: no patch replaces them

// notes §13
typedef struct {
    uint32_t          slot;
    uint32_t          location;
    uint8_t           rateBefore[MAX_NUM_MODULES];
    uint8_t           rateAfter[MAX_NUM_MODULES];
    tUndoCableEntry * before;                  // for their colours only
    uint32_t          beforeCount;
    tUndoCableEntry * after;
    uint32_t          afterCount;
} tUndoUpRatesPayload;

typedef struct {
    tUndoCmdType type;
    void *       payload;
    size_t       bytes;
    uint32_t     scope;    // the slot it belongs to, UNDO_SCOPE_PERF or UNDO_SCOPE_G2
    uint32_t     step;     // entries of one step are undone together - notes §8
} tUndoCommand;

// ─── Stack state ───────────────────────────────────────────────────────────

// notes §10 - one per document, so every plug-in instance has its own
typedef struct {
    tUndoCommand *        history;
    int32_t               capacity;
    int32_t               count;      // valid commands in history[0..count-1]
    int32_t               cursor;     // # commands currently "applied"
    size_t                bytes;
    uint32_t              contentSerial[MAX_SLOTS + 1];
    _Atomic bool          stale;

    bool                  midiCcOpen;
    uint32_t              midiCcSlot;
    uint32_t              midiCcCount;
    tController           midiCcTable[MAX_NUM_CONTROLLERS];

    bool                  globalKnobOpen;
    tGlobalKnob           globalKnobTable[MAX_NUM_KNOBS];

    bool                  cableOpen;
    uint32_t              cableSlot;
    uint32_t              cableLocation;
    tUndoCableEntry *     cableBefore;
    uint32_t              cableBeforeCount;

    tUndoImage *          imageBefore;           // undo_begin_patch_edit()
    tUndoImage *          bankBefore;            // undo_expect_bank_load()

    bool                  settingsOpen;
    tUndoSettings         settingsBefore;

    bool                  dialOpen;
    tModuleKey            dialKey;
    uint32_t              dialParam;
    uint32_t              dialVariation;
    uint32_t              dialBefore;

    bool                  applying;
    tUndoUpRatesPayload * rates;               // undo_begin_up_rates()
} tUndoState;

static void undo_state_free(void * state);

static tUndoState * undo_state(void) {
    if (gUndoState == NULL) {
        tUndoState * made = (tUndoState *)calloc(1, sizeof(tUndoState));

        if (made == NULL) {
            LOG_ERROR("undo: no memory\n");
            abort();
        }

        for (uint32_t i = 0; i <= MAX_SLOTS; i++) {
            made->contentSerial[i] = gPatchContentSerial[i];
        }

        gUndoStateFree = undo_state_free;
        gUndoState     = made;
    }
    return (tUndoState *)gUndoState;
}

#define gUndoHistory             (undo_state()->history)
#define gUndoCount               (undo_state()->count)
#define gUndoCursor              (undo_state()->cursor)
#define gMidiCcEditOpen          (undo_state()->midiCcOpen)
#define gMidiCcEditSlot          (undo_state()->midiCcSlot)
#define gMidiCcEditCount         (undo_state()->midiCcCount)
#define gMidiCcEditTable         (undo_state()->midiCcTable)
#define gGlobalKnobEditOpen      (undo_state()->globalKnobOpen)
#define gGlobalKnobEditTable     (undo_state()->globalKnobTable)
#define gCableEditOpen           (undo_state()->cableOpen)
#define gCableEditSlot           (undo_state()->cableSlot)
#define gCableEditLocation       (undo_state()->cableLocation)
#define gCableEditBefore         (undo_state()->cableBefore)
#define gCableEditBeforeCount    (undo_state()->cableBeforeCount)

// ─── Memory management ─────────────────────────────────────────────────────

static void free_up_rates(tUndoUpRatesPayload * p) {
    if (p != NULL) {
        free(p->before);
        free(p->after);
        free(p);
    }
}

static void free_command(tUndoCommand * cmd) {
    if (cmd->payload == NULL) {
        return;
    }

    switch (cmd->type) {
        case eUndoCmdMove:
            free(cmd->payload);
            break;

        case eUndoCmdDelete:
        {
            tUndoDeletePayload * p = cmd->payload;
            free(p->modules);
            free(p->cables);
            free(p);
            break;
        }

        case eUndoCmdPaste:
        {
            tUndoPastePayload * p = cmd->payload;
            free(p->clipModules);
            free(p->clipCables);
            free(p);
            break;
        }

        case eUndoCmdCableEdit:
        {
            tUndoCableEditPayload * p = cmd->payload;
            free(p->before);
            free(p->after);
            free(p);
            break;
        }

        case eUndoCmdImage:
        {
            tUndoImagePayload * p = cmd->payload;
            undo_image_free(p->before);
            undo_image_free(p->after);
            free(p);
            break;
        }

        case eUndoCmdUpRates:
            free_up_rates(cmd->payload);
            break;

        case eUndoCmdMorph:
        case eUndoCmdSettings:
        case eUndoCmdParam:
        case eUndoCmdKnob:
        case eUndoCmdModuleName:
        case eUndoCmdParamName:
        case eUndoCmdPatchDescr:
        case eUndoCmdPatchName:
        case eUndoCmdPerfName:
        case eUndoCmdPerfSetting:
        case eUndoCmdModuleExclude:
        case eUndoCmdCreate:
        case eUndoCmdModuleColour:
        case eUndoCmdMidiCc:
        case eUndoCmdGlobalKnob:
        case eUndoCmdModuleReplace:
        case eUndoCmdParamBlock:
            free(cmd->payload);
            break;
    }
    cmd->payload = NULL;
}

// ─── Stack push ────────────────────────────────────────────────────────────

static size_t command_bytes(tUndoCmdType type, const void * payload) {
    switch (type) {
        case eUndoCmdImage:
        {
            const tUndoImagePayload * p = payload;
            return undo_image_size(p->before) + undo_image_size(p->after);
        }

        case eUndoCmdDelete:
        {
            const tUndoDeletePayload * p = payload;
            return sizeof(*p) + (p->moduleCount * sizeof(tClipboardModule)) + (p->cableCount * sizeof(tUndoCableEntry));
        }

        case eUndoCmdPaste:
        {
            const tUndoPastePayload * p = payload;
            return sizeof(*p) + (p->clipModuleCount * sizeof(tClipboardModule)) + (p->clipCableCount * sizeof(tClipboardCable));
        }

        case eUndoCmdCableEdit:
        {
            const tUndoCableEditPayload * p = payload;
            return sizeof(*p) + ((size_t)(p->beforeCount + p->afterCount) * sizeof(tUndoCableEntry));
        }

        case eUndoCmdUpRates:
        {
            const tUndoUpRatesPayload * p = payload;

            return sizeof(*p) + ((p->beforeCount + p->afterCount) * sizeof(tUndoCableEntry));
        }

        case eUndoCmdCreate:          return sizeof(tUndoCreatePayload);

        case eUndoCmdModuleReplace:   return sizeof(tUndoModuleReplacePayload);

        case eUndoCmdMove:            return sizeof(tUndoMovePayload);

        case eUndoCmdMidiCc:          return sizeof(tUndoMidiCcPayload);

        case eUndoCmdGlobalKnob:      return sizeof(tUndoGlobalKnobPayload);

        default:                      return 512u;
    }
}

// The slot a command belongs to, or the performance - notes §9
static uint32_t command_scope(tUndoCmdType type, const void * payload) {
    switch (type) {
        case eUndoCmdMove:            return ((const tUndoMovePayload *)payload)->slot;

        case eUndoCmdDelete:          return ((const tUndoDeletePayload *)payload)->slot;

        case eUndoCmdPaste:           return ((const tUndoPastePayload *)payload)->slot;

        case eUndoCmdParam:           return ((const tUndoParamPayload *)payload)->key.slot;

        case eUndoCmdParamBlock:      return ((const tUndoParamBlockPayload *)payload)->key.slot;

        case eUndoCmdKnob:            return ((const tUndoKnobPayload *)payload)->slot;

        case eUndoCmdModuleName:      return ((const tUndoModuleNamePayload *)payload)->key.slot;

        case eUndoCmdParamName:       return ((const tUndoParamNamePayload *)payload)->key.slot;

        case eUndoCmdPatchDescr:      return ((const tUndoPatchDescrPayload *)payload)->slot;

        case eUndoCmdPatchName:       return ((const tUndoPatchNamePayload *)payload)->slot;

        case eUndoCmdModuleExclude:   return ((const tUndoModuleExcludePayload *)payload)->key.slot;

        case eUndoCmdCableEdit:       return ((const tUndoCableEditPayload *)payload)->slot;

        case eUndoCmdCreate:          return ((const tUndoCreatePayload *)payload)->slot;

        case eUndoCmdModuleColour:    return ((const tUndoModuleColourPayload *)payload)->key.slot;

        case eUndoCmdMidiCc:          return ((const tUndoMidiCcPayload *)payload)->slot;

        case eUndoCmdModuleReplace:   return ((const tUndoModuleReplacePayload *)payload)->key.slot;

        case eUndoCmdMorph:           return ((const tUndoMorphPayload *)payload)->key.slot;

        case eUndoCmdImage:           return ((const tUndoImagePayload *)payload)->before->scope;

        case eUndoCmdUpRates:         return ((const tUndoUpRatesPayload *)payload)->slot;

        case eUndoCmdSettings:        return UNDO_SCOPE_G2;

        case eUndoCmdPerfName:
        case eUndoCmdPerfSetting:
        case eUndoCmdGlobalKnob:      return UNDO_SCOPE_PERF;
    }
    return UNDO_SCOPE_PERF;
}

// Takes out history[from..to), leaving the cursor on the command it was on
static void stack_remove(int32_t from, int32_t to) {
    tUndoState * u     = undo_state();
    int32_t      count = to - from;

    if (count <= 0) {
        return;
    }

    for (int32_t i = from; i < to; i++) {
        u->bytes -= u->history[i].bytes;
        free_command(&u->history[i]);
    }

    memmove(&u->history[from], &u->history[to], (size_t)(u->count - to) * sizeof(tUndoCommand));
    u->count -= count;

    if (u->cursor >= to) {
        u->cursor -= count;
    } else if (u->cursor > from) {
        u->cursor = from;
    }
}

// Where the step beginning at `at` ends
static int32_t step_end(int32_t at) {
    tUndoState * u   = undo_state();
    int32_t      end = at + 1;

    while ((end < u->count) && (u->history[end].step == u->history[at].step)) {
        end++;
    }
    return end;
}

static uint32_t step_count(void) {
    uint32_t steps = 0;

    for (int32_t at = 0; at < undo_state()->count; at = step_end(at)) {
        steps++;
    }

    return steps;
}

static void stack_push(tUndoCmdType type, void * payload) {
    undo_reconcile();

    tUndoState * u = undo_state();

    stack_remove(u->cursor, u->count);   // the redo history above the cursor

    if (u->count == u->capacity) {
        int32_t        room = (u->capacity > 0) ? (u->capacity * 2) : 64;
        tUndoCommand * more = (tUndoCommand *)realloc(u->history, (size_t)room * sizeof(tUndoCommand));

        if (more == NULL) {
            tUndoCommand lost = {.type = type, .payload = payload};

            free_command(&lost);
            undo_clear();   // a history with a hole in it would restore the wrong thing
            return;
        }
        u->history  = more;
        u->capacity = room;
    }
    u->history[u->count] = (tUndoCommand){
        .type  = type, .payload = payload, .bytes = command_bytes(type, payload),
        .scope = command_scope(type, payload), .step = gEditorInputSerial
    };
    u->bytes            += u->history[u->count].bytes;
    u->count++;
    u->cursor++;

    // notes §8 - oldest steps out, but never the one just made
    while (  (step_end(0) < u->count)
          && ((u->bytes > UNDO_MAX_BYTES) || (u->count > UNDO_MAX_ENTRIES) || (step_count() > UNDO_MAX_STEPS))) {
        stack_remove(0, step_end(0));
    }
}

// ─── Push helpers (public) ─────────────────────────────────────────────────

// notes §3
static void snapshot_module(tModule * mod, tClipboardModule * cm) {
    memset(cm, 0, sizeof(*cm));
    cm->type                = mod->type;
    cm->origIndex           = mod->key.index;
    cm->origColumn          = mod->column;
    cm->origRow             = mod->row;
    cm->dColumn             = 0;
    cm->dRow                = 0;
    cm->colour              = mod->colour;
    cm->upRate              = mod->upRate;
    cm->excludeFromMutation = mod->excludeFromMutation;
    cm->unknown1            = mod->unknown1;
    cm->paramCount          = mod->actualParamCount;
    COPY_STRING(cm->name, mod->name);

    if (sampler_file(mod->key) != NULL) {
        COPY_STRING(cm->samplePath, sampler_file(mod->key));
        cm->samplePreset = sampler_preset(mod->key);
    }
    memcpy(cm->param, mod->param, sizeof(cm->param));

    for (uint32_t m = 0; m < MAX_NUM_MODES; m++) {
        cm->mode[m] = mod->mode[m].value;
    }

    for (uint32_t pi = 0; pi < MAX_NUM_PARAMETERS; pi++) {
        cm->paramNumLabels[pi] = mod->paramNumLabels[pi];

        for (uint32_t l = 0; l < MAX_NUM_LABELS; l++) {
            cm->paramNameSet[pi][l] = mod->paramNameSet[pi][l];
            COPY_STRING(cm->paramName[pi][l], mod->paramName[pi][l]);
        }
    }
}

void undo_push_delete_selection(void) {
    if (gSelection.count == 0) {
        return;
    }
    uint32_t             slot     = (uint32_t)gSlot;
    uint32_t             location = (uint32_t)gLocation;

    tUndoDeletePayload * p        = malloc(sizeof(tUndoDeletePayload));

    if (!p) {
        return;
    }
    p->slot            = slot;
    p->location        = location;
    p->modules         = malloc(gSelection.count * sizeof(tClipboardModule));
    p->cables          = malloc(MAX_NUM_CABLES * sizeof(tUndoCableEntry));

    if (!p->modules || !p->cables) {
        free(p->modules);
        free(p->cables);
        free(p);
        return;
    }
    p->moduleCount     = 0;
    p->cableCount      = 0;
    p->knobCount       = 0;
    p->globalKnobCount = 0;
    p->controllerCount = 0;
    p->tableCount      = gControllerCount[slot];
    memcpy(p->table, gControllerArray[slot].controller, sizeof(p->table));

    // Every knob, global knob and MIDI CC assignment naming a module that is about to go. The delete
    // releases all three (clear_assignments_for_module()), so without this an undone Cut brought the
    // modules back with their knob page blank.
    for (uint32_t i = 0; i < MAX_NUM_KNOBS; i++) {
        tKnob * knob = &gKnobArray[slot].knob[i];

        if (!knob->assigned || !is_selected((tModuleKey){slot, knob->location, knob->moduleIndex})) {
            continue;
        }
        p->knobs[p->knobCount].knobIndex = i;
        p->knobs[p->knobCount].knob      = *knob;
        p->knobCount++;
    }

    for (uint32_t i = 0; i < MAX_NUM_KNOBS; i++) {
        tGlobalKnob * knob = &gGlobalKnobArray[i];

        if (!knob->assigned || !is_selected((tModuleKey){knob->slotIndex, knob->location, knob->moduleIndex})) {
            continue;
        }
        p->globalKnobs[p->globalKnobCount].knobIndex = i;
        p->globalKnobs[p->globalKnobCount].knob      = *knob;
        p->globalKnobCount++;
    }

    for (uint32_t i = 0; i < gControllerCount[slot]; i++) {
        tController * controller = &gControllerArray[slot].controller[i];

        if (!is_selected((tModuleKey){slot, controller->location, controller->moduleIndex})) {
            continue;
        }
        p->controllers[p->controllerCount++] = *controller;
    }

    // Snapshot each selected module
    for (uint32_t si = 0; si < gSelection.count; si++) {
        tModule * mod = get_module(gSelection.keys[si]);

        if (!mod) {
            continue;
        }
        snapshot_module(mod, &p->modules[p->moduleCount++]);
    }

    // Every cable here, not only the selection's: the delete turns what it leaves unfed white. notes §15
    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        tCable *          cable = get_cable_slot(slot, location, i);

        if (!cable || !cable->active) {
            continue;
        }
        tUndoCableEntry * ce    = &p->cables[p->cableCount++];
        ce->fromIndex   = cable->key.moduleFromIndex;
        ce->fromIoCount = cable->key.connectorFromIoCount;
        ce->toIndex     = cable->key.moduleToIndex;
        ce->toIoCount   = cable->key.connectorToIoCount;
        ce->linkType    = cable->key.linkType;
        ce->colour      = cable->colour;
        ce->place       = i;
    }

    // Shrink cable allocation to actual usage
    if (p->cableCount > 0) {
        tUndoCableEntry * shrunk = realloc(p->cables, p->cableCount * sizeof(tUndoCableEntry));

        if (shrunk) {
            p->cables = shrunk;
        }
    } else {
        free(p->cables);
        p->cables = NULL;
    }
    stack_push(eUndoCmdDelete, p);
}

void undo_push_move(uint32_t slot, uint32_t location, tUndoMoveEntry * entries, uint32_t count) {
    if (count == 0) {
        return;
    }
    tUndoMovePayload * p = malloc(sizeof(tUndoMovePayload));

    if (!p) {
        return;
    }
    p->slot     = slot;
    p->location = location;
    p->count    = count;
    memcpy(p->entries, entries, count * sizeof(tUndoMoveEntry));
    stack_push(eUndoCmdMove, p);
}

// The module pasted from the clipboard's origIndex, or -1
static int32_t pasted_index(const tUndoPastePayload * p, uint32_t origIndex) {
    for (uint32_t i = 0; (p->clipModules != NULL) && (i < p->clipModuleCount) && (i < p->pastedCount); i++) {
        if (p->clipModules[i].origIndex == origIndex) {
            return (int32_t)p->pastedKeys[i].index;
        }
    }

    return -1;
}

// notes §13
static void keep_pasted_colours(tUndoPastePayload * p) {
    for (uint32_t i = 0; i < p->clipCableCount; i++) {
        tClipboardCable * cc    = &p->clipCables[i];
        int32_t           from  = pasted_index(p, cc->fromOrigIndex);
        int32_t           to    = pasted_index(p, cc->toOrigIndex);

        if ((from < 0) || (to < 0)) {
            continue;
        }
        tCableKey         key   = {0};
        key.slot                 = p->slot;
        key.location             = p->location;
        key.moduleFromIndex      = (uint32_t)from;
        key.connectorFromIoCount = cc->fromIoCount;
        key.linkType             = cc->linkType;
        key.moduleToIndex        = (uint32_t)to;
        key.connectorToIoCount   = cc->toIoCount;

        const tCable *    cable = get_cable(key);

        if (cable != NULL) {
            cc->colour = cable->colour;
        }
    }
}

void undo_push_paste(uint32_t slot, uint32_t location,
                     uint32_t anchorCol, uint32_t anchorRow,
                     tModuleKey * pastedKeys, uint32_t pastedCount,
                     const tClipboardModule * clipModules, uint32_t clipModuleCount,
                     const tClipboardCable * clipCables, uint32_t clipCableCount,
                     tUndoMoveEntry * displaced, uint32_t displacedCount) {
    tUndoPastePayload * p = malloc(sizeof(tUndoPastePayload));

    if (!p) {
        return;
    }
    p->slot            = slot;
    p->location        = location;
    p->anchorCol       = anchorCol;
    p->anchorRow       = anchorRow;
    p->pastedCount     = pastedCount < MAX_NUM_MODULES ? pastedCount : MAX_NUM_MODULES;
    memcpy(p->pastedKeys, pastedKeys, p->pastedCount * sizeof(tModuleKey));

    p->clipModuleCount = clipModuleCount;
    p->clipModules     = NULL;

    if (clipModuleCount > 0) {
        p->clipModules = malloc(clipModuleCount * sizeof(tClipboardModule));

        if (p->clipModules) {
            memcpy(p->clipModules, clipModules, clipModuleCount * sizeof(tClipboardModule));

            for (uint32_t i = 0; (i < clipModuleCount) && (i < p->pastedCount); i++) {   // notes §13
                tModule * mod = get_module(pastedKeys[i]);

                if (mod != NULL) {
                    p->clipModules[i].upRate = mod->upRate;
                }
            }
        }
    }
    p->clipCableCount  = clipCableCount;
    p->clipCables      = NULL;

    if (clipCableCount > 0) {
        p->clipCables = malloc(clipCableCount * sizeof(tClipboardCable));

        if (p->clipCables) {
            memcpy(p->clipCables, clipCables, clipCableCount * sizeof(tClipboardCable));
            keep_pasted_colours(p);
        }
    }
    p->displacedCount  = displacedCount < MAX_NUM_MODULES ? displacedCount : MAX_NUM_MODULES;

    if ((displaced != NULL) && (p->displacedCount > 0)) {
        memcpy(p->displaced, displaced, p->displacedCount * sizeof(tUndoMoveEntry));
    } else {
        p->displacedCount = 0;
    }
    stack_push(eUndoCmdPaste, p);
}

// ─── Apply helpers ─────────────────────────────────────────────────────────

static void apply_move(tUndoMovePayload * p, bool isUndo) {
    for (uint32_t i = 0; i < p->count; i++) {
        tModule * mod = get_module(p->entries[i].key);

        if (!mod) {
            continue;
        }

        if (isUndo) {
            mod->column = p->entries[i].oldColumn;
            mod->row    = p->entries[i].oldRow;
        } else {
            mod->column = p->entries[i].newColumn;
            mod->row    = p->entries[i].newRow;
        }
        send_module_move_msg(mod);
    }

    synthlib_request_redraw();
}

static void recreate_module(uint32_t slot, uint32_t location, tClipboardModule * cm) {
    tModuleKey      key      = {slot, location, cm->origIndex};

    // Abort if the original slot is occupied by something else
    tModule *       existing = get_module_slot(slot, location, cm->origIndex);

    if (existing && existing->active) {
        LOG_ERROR("undo_delete: index %u occupied\n", cm->origIndex);
        return;
    }
    tModule         module   = {0};
    module.key                         = key;
    module.type                        = cm->type;
    module.column                      = cm->origColumn;
    module.row                         = cm->origRow;
    module.colour                      = cm->colour;
    module.upRate                      = cm->upRate;
    module.excludeFromMutation         = cm->excludeFromMutation;
    module.unknown1                    = cm->unknown1;
    module.modeCount                   = module_mode_count(cm->type);    // a file has only the modes and
    module.actualParamCount            = cm->paramCount;                 // morphs these two count - notes §3
    COPY_STRING(module.name, cm->name);

    tMessageContent msg      = {0};
    msg.cmd                            = eMsgCmdWriteModule;
    msg.slot                           = slot;
    msg.moduleData.moduleKey           = key;
    msg.moduleData.type                = cm->type;
    msg.moduleData.row                 = cm->origRow;
    msg.moduleData.column              = cm->origColumn;
    msg.moduleData.colour              = cm->colour;
    msg.moduleData.upRate              = cm->upRate;
    msg.moduleData.excludeFromMutation = cm->excludeFromMutation;
    msg.moduleData.unknown1            = cm->unknown1;
    msg.moduleData.modeCount           = module_mode_count(cm->type);

    for (uint32_t m = 0; m < MAX_NUM_MODES; m++) {
        msg.moduleData.mode[m] = (uint8_t)cm->mode[m];
    }

    COPY_STRING(msg.moduleData.name, cm->name);
    msg_send(&gToUsbThread, &msg);

    write_module(key, &module);

    tModule * dbMod      = get_module(key);

    if (!dbMod) {
        return;
    }
    uint32_t  paramCount = module_param_count(cm->type);
    uint32_t  modeCount  = module_mode_count(cm->type);

    if ((cm->samplePath[0] != '\0') && sampler_file_set(key, cm->samplePath)) {
        sampler_preset_set(key, cm->samplePreset);
    }

    for (uint32_t v = 0; v < NUM_VARIATIONS; v++) {  // NUM_VARIATIONS (9), not 10 - 8 is Init, 9 the Mutator's audition, never saved
        for (uint32_t pi = 0; pi < paramCount; pi++) {
            dbMod->param[v][pi] = cm->param[v][pi];
            send_param_value(slot, key, pi, v, cm->param[v][pi].value);

            for (uint32_t group = 0; group < NUM_MORPHS; group++) {   // zeroed when it was deleted
                if (cm->param[v][pi].morphRange[group] != 0) {
                    send_param_morph(slot, key, pi, group, v, cm->param[v][pi].morphRange[group]);
                }
            }
        }
    }

    for (uint32_t m = 0; m < modeCount; m++) {
        dbMod->mode[m].value = cm->mode[m];
        send_mode_value(slot, key, m, cm->mode[m]);
    }

    for (uint32_t pi = 0; pi < paramCount; pi++) {
        dbMod->paramNumLabels[pi] = cm->paramNumLabels[pi];

        for (uint32_t l = 0; l < MAX_NUM_LABELS; l++) {
            dbMod->paramNameSet[pi][l] = cm->paramNameSet[pi][l];
            COPY_STRING(dbMod->paramName[pi][l], cm->paramName[pi][l]);

            if (cm->paramNameSet[pi][l]) {
                tMessageContent nmsg = {0};
                nmsg.cmd                       = eMsgCmdSetParamLabel;
                nmsg.slot                      = slot;
                nmsg.paramLabelData.moduleKey  = key;
                nmsg.paramLabelData.paramIndex = pi;
                COPY_STRING(nmsg.paramLabelData.name, cm->paramName[pi][l]);
                msg_send(&gToUsbThread, &nmsg);
            }
        }
    }
}

static bool delete_took_cable(const tUndoDeletePayload * p, const tUndoCableEntry * ce) {
    for (uint32_t i = 0; i < p->moduleCount; i++) {
        if ((p->modules[i].origIndex == ce->fromIndex) || (p->modules[i].origIndex == ce->toIndex)) {
            return true;
        }
    }

    return false;
}

static void apply_delete_undo(tUndoDeletePayload * p) {
    // Re-create all modules at their original indices
    for (uint32_t i = 0; i < p->moduleCount; i++) {
        recreate_module(p->slot, p->location, &p->modules[i]);
    }

    // Re-create all cables
    for (uint32_t i = 0; i < p->cableCount; i++) {
        tUndoCableEntry * ce       = &p->cables[i];

        tCableKey         cableKey = {0};
        cableKey.slot                      = p->slot;
        cableKey.location                  = p->location;
        cableKey.moduleFromIndex           = ce->fromIndex;
        cableKey.connectorFromIoCount      = ce->fromIoCount;
        cableKey.linkType                  = ce->linkType;
        cableKey.moduleToIndex             = ce->toIndex;
        cableKey.connectorToIoCount        = ce->toIoCount;

        if (!delete_took_cable(p, ce)) {
            tCable * left = get_cable(cableKey);

            if ((left != NULL) && (left->colour != ce->colour)) {
                left->colour = ce->colour;
                cable_send_message(eMsgCmdSetCableColour, p->slot, p->location, &cableKey, left->colour);
            }
            continue;
        }
        tCable            cable    = {0};
        cable.key                          = cableKey;
        cable.colour                       = ce->colour;
        cable.active                       = true;
        write_cable_at(cableKey, &cable, ce->place);

        tMessageContent   msg      = {0};
        msg.cmd                            = eMsgCmdWriteCable;
        msg.slot                           = p->slot;
        msg.cableData.location             = p->location;
        msg.cableData.colour               = ce->colour;
        msg.cableData.moduleFromIndex      = ce->fromIndex;
        msg.cableData.connectorFromIoIndex = ce->fromIoCount;
        msg.cableData.linkType             = ce->linkType;
        msg.cableData.moduleToIndex        = ce->toIndex;
        msg.cableData.connectorToIoIndex   = ce->toIoCount;
        msg_send(&gToUsbThread, &msg);
    }

    // Knob, global knob and MIDI CC assignments, put back on the modules that now exist again. AFTER
    // the recreate: the MIDI CC restore writes a shadow flag onto the module's own parameter, which
    // has to be there to receive it. Redo needs no counterpart — its delete re-releases them.
    for (uint32_t i = 0; i < p->knobCount; i++) {
        uint32_t        knobIndex = p->knobs[i].knobIndex;
        tKnob           knob      = p->knobs[i].knob;

        gKnobArray[p->slot].knob[knobIndex] = knob;

        tMessageContent msg       = {0};
        msg.cmd                             = eMsgCmdAssignKnob;
        msg.slot                            = p->slot;
        msg.knobAssignData.moduleKey        = (tModuleKey){
            p->slot, knob.location, knob.moduleIndex
        };
        msg.knobAssignData.paramIndex       = knob.paramIndex;
        msg.knobAssignData.knobIndex        = knobIndex;
        msg_send(&gToUsbThread, &msg);
    }

    for (uint32_t i = 0; i < p->globalKnobCount; i++) {
        uint32_t        knobIndex = p->globalKnobs[i].knobIndex;
        tGlobalKnob     knob      = p->globalKnobs[i].knob;

        gGlobalKnobArray[knobIndex]          = knob;

        tMessageContent msg       = {0};
        msg.cmd                              = eMsgCmdAssignGlobalKnob;
        msg.globalKnobAssignData.slotIndex   = knob.slotIndex;
        msg.globalKnobAssignData.location    = knob.location;
        msg.globalKnobAssignData.moduleIndex = knob.moduleIndex;
        msg.globalKnobAssignData.paramIndex  = knob.paramIndex;
        msg.globalKnobAssignData.knobIndex   = knobIndex;
        msg_send(&gToUsbThread, &msg);
    }

    for (uint32_t i = 0; i < p->controllerCount; i++) {
        if (gControllerCount[p->slot] >= MAX_NUM_CONTROLLERS) {
            LOG_ERROR("undo_delete: controller table full, %u assignment(s) lost\n",
                      p->controllerCount - i);
            break;
        }
        tController     controller = p->controllers[i];
        tModuleKey      key        = {p->slot, controller.location, controller.moduleIndex};
        tModule *       mod        = get_module(key);

        gControllerArray[p->slot].controller[gControllerCount[p->slot]++] = controller;

        if ((mod != NULL) && (controller.paramIndex < MAX_NUM_PARAMETERS)) {
            mod->param[0][controller.paramIndex].midiCC    = controller.midiCC;
            mod->param[0][controller.paramIndex].hasMidiCC = true;
        }
        tMessageContent msg        = {0};
        msg.cmd                                                           = eMsgCmdAssignMidiCC;
        msg.slot                                                          = p->slot;
        msg.midiCCAssignData.moduleKey                                    = key;
        msg.midiCCAssignData.paramIndex                                   = controller.paramIndex;
        msg.midiCCAssignData.midiCC                                       = controller.midiCC;
        msg_send(&gToUsbThread, &msg);
    }

    if (gControllerCount[p->slot] == p->tableCount) {
        memcpy(gControllerArray[p->slot].controller, p->table, sizeof(p->table));   // the same assignments, in their old order
    }
    update_module_up_rates();
    synthlib_request_redraw();
}

static void apply_delete_redo(tUndoDeletePayload * p) {
    for (uint32_t i = 0; i < p->moduleCount; i++) {
        tModuleKey key = {p->slot, p->location, p->modules[i].origIndex};
        tModule *  mod = get_module(key);

        if (mod && mod->active) {
            delete_module_and_cables(key);
        }
    }

    selection_clear();
    update_module_up_rates();
    synthlib_request_redraw();
}

static void apply_paste_undo(tUndoPastePayload * p) {
    for (uint32_t i = 0; i < p->pastedCount; i++) {
        tModule * mod = get_module(p->pastedKeys[i]);

        if (mod && mod->active) {
            delete_module_and_cables(p->pastedKeys[i]);
        }
    }

    // Put back anything the paste shoved down its column to make room. After the deletes above, so
    // the rows they are returning to are free again.
    for (uint32_t i = 0; i < p->displacedCount; i++) {
        tModule * mod = get_module(p->displaced[i].key);

        if (mod == NULL || !mod->active) {
            continue;
        }
        mod->column = p->displaced[i].oldColumn;
        mod->row    = p->displaced[i].oldRow;
        send_module_move_msg(mod);
    }

    selection_clear();
    update_module_up_rates();
    synthlib_request_redraw();
}

static void apply_paste_redo(tUndoPastePayload * p) {
    if (!p->clipModules || p->clipModuleCount == 0) {
        return;
    }
    paste_snapshot(p->slot, p->location,
                   p->anchorCol, p->anchorRow,
                   p->clipModules, p->clipModuleCount,
                   p->clipCables, p->clipCableCount);
}

// ─── Add module ────────────────────────────────────────────────────────────

void undo_push_create_module(tModuleKey key, tUndoMoveEntry * displaced, uint32_t displacedCount) {
    tModule *            mod = get_module(key);

    if (mod == NULL) {
        return;
    }
    tUndoCreatePayload * p   = malloc(sizeof(tUndoCreatePayload));

    if (!p) {
        return;
    }
    p->slot           = key.slot;
    p->location       = key.location;
    snapshot_module(mod, &p->module);

    p->displacedCount = displacedCount < MAX_NUM_MODULES ? displacedCount : MAX_NUM_MODULES;

    if ((displaced != NULL) && (p->displacedCount > 0)) {
        memcpy(p->displaced, displaced, p->displacedCount * sizeof(tUndoMoveEntry));
    } else {
        p->displacedCount = 0;
    }
    stack_push(eUndoCmdCreate, p);
}

static void apply_create(tUndoCreatePayload * p, bool isUndo) {
    if (isUndo) {
        tModuleKey key = {p->slot, p->location, p->module.origIndex};
        tModule *  mod = get_module(key);

        if ((mod != NULL) && mod->active) {
            delete_module_and_cables(key);  // Cables too: anything patched to it since goes with it
        }
        selection_clear();
    } else {
        recreate_module(p->slot, p->location, &p->module);
    }

    // Whatever the new module shoved down its column goes back where it was on undo, and back out of
    // the way on redo — recreate_module() restores the module's own recorded position, so nothing
    // else re-derives the shift.
    for (uint32_t i = 0; i < p->displacedCount; i++) {
        tModule * mod = get_module(p->displaced[i].key);

        if (mod == NULL || !mod->active) {
            continue;
        }
        mod->column = isUndo ? p->displaced[i].oldColumn : p->displaced[i].newColumn;
        mod->row    = isUndo ? p->displaced[i].oldRow : p->displaced[i].newRow;
        send_module_move_msg(mod);
    }

    update_module_up_rates();
    synthlib_request_redraw();
}

// ─── Module colour ─────────────────────────────────────────────────────────

void undo_push_module_colour(tModuleKey key, uint32_t oldColour, uint32_t newColour) {
    if (oldColour == newColour) {
        return;
    }
    tUndoModuleColourPayload * p = malloc(sizeof(tUndoModuleColourPayload));

    if (!p) {
        return;
    }
    p->key       = key;
    p->oldColour = oldColour;
    p->newColour = newColour;
    stack_push(eUndoCmdModuleColour, p);
}

static void apply_module_colour(tUndoModuleColourPayload * p, bool isUndo) {
    tModule *       module = get_module(p->key);

    if (module == NULL) {
        return;
    }
    module->colour                 = isUndo ? p->oldColour : p->newColour;

    tMessageContent msg    = {0};

    msg.cmd                        = eMsgCmdSetModuleColour;
    msg.slot                       = p->key.slot;
    msg.moduleColourData.moduleKey = p->key;
    msg.moduleColourData.colour    = module->colour;
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

// ─── MIDI CC assignments ───────────────────────────────────────────────────

void undo_begin_midi_cc_edit(uint32_t slot) {
    if (gMidiCcEditOpen || (slot >= MAX_SLOTS)) {
        return;
    }
    gMidiCcEditOpen  = true;
    gMidiCcEditSlot  = slot;
    gMidiCcEditCount = gControllerCount[slot];
    memcpy(gMidiCcEditTable, gControllerArray[slot].controller, sizeof(gMidiCcEditTable));
}

void undo_commit_midi_cc_edit(void) {
    if (!gMidiCcEditOpen) {
        return;
    }
    gMidiCcEditOpen = false;

    uint32_t             slot = gMidiCcEditSlot;
    bool                 same = (gMidiCcEditCount == gControllerCount[slot])
                                && (memcmp(gMidiCcEditTable, gControllerArray[slot].controller,
                                           gMidiCcEditCount * sizeof(tController)) == 0);

    if (same) {
        return;
    }
    tUndoMidiCcPayload * p    = malloc(sizeof(tUndoMidiCcPayload));

    if (!p) {
        return;
    }
    p->slot         = slot;
    p->beforeCount  = gMidiCcEditCount;
    memcpy(p->before, gMidiCcEditTable, sizeof(p->before));
    p->afterCount   = gControllerCount[slot];
    memcpy(p->after, gControllerArray[slot].controller, sizeof(p->after));
    stack_push(eUndoCmdMidiCc, p);
}

// notes §4
static void apply_midi_cc(tUndoMidiCcPayload * p, bool isUndo) {
    const tController * target      = isUndo ? p->before : p->after;
    uint32_t            targetCount = isUndo ? p->beforeCount : p->afterCount;
    tMessageContent     msg         = {0};

    // The hasMidiCC shadow on each module param is what the canvas and the MIDI CC overlay read,
    // so clear the outgoing image's flags before stamping the incoming one — otherwise a CC that
    // the target does not have stays lit on the module it used to belong to.
    for (uint32_t i = 0; i < gControllerCount[p->slot]; i++) {
        tModuleKey key = {
            p->slot, gControllerArray[p->slot].controller[i].location,
            gControllerArray[p->slot].controller[i].moduleIndex
        };
        tModule *  mod = get_module(key);
        uint32_t   pi  = gControllerArray[p->slot].controller[i].paramIndex;

        if ((mod != NULL) && (pi < MAX_NUM_PARAMETERS)) {
            mod->param[0][pi].hasMidiCC = false;
        }
    }

    gControllerCount[p->slot] = targetCount;
    memcpy(gControllerArray[p->slot].controller, target, MAX_NUM_CONTROLLERS * sizeof(tController));

    for (uint32_t i = 0; i < targetCount; i++) {
        tModuleKey key = {p->slot, target[i].location, target[i].moduleIndex};
        tModule *  mod = get_module(key);

        if ((mod != NULL) && (target[i].paramIndex < MAX_NUM_PARAMETERS)) {
            mod->param[0][target[i].paramIndex].midiCC    = target[i].midiCC;
            mod->param[0][target[i].paramIndex].hasMidiCC = true;
        }
    }

    msg.cmd                   = eMsgCmdWritePatch;
    msg.slot                  = p->slot;
    msg_send(&gToUsbThread, &msg);

    synthlib_request_redraw();
}

// notes §5

void undo_begin_global_knob_edit(void) {
    if (gGlobalKnobEditOpen) {
        return;
    }
    gGlobalKnobEditOpen = true;
    memcpy(gGlobalKnobEditTable, gGlobalKnobArray, sizeof(gGlobalKnobEditTable));
}

void undo_commit_global_knob_edit(void) {
    if (!gGlobalKnobEditOpen) {
        return;
    }
    gGlobalKnobEditOpen = false;

    if (memcmp(gGlobalKnobEditTable, gGlobalKnobArray, sizeof(gGlobalKnobEditTable)) == 0) {
        return;
    }
    tUndoGlobalKnobPayload * p = malloc(sizeof(tUndoGlobalKnobPayload));

    if (!p) {
        return;
    }
    memcpy(p->before, gGlobalKnobEditTable, sizeof(p->before));
    memcpy(p->after, gGlobalKnobArray, sizeof(p->after));
    stack_push(eUndoCmdGlobalKnob, p);
}

static void apply_global_knob(tUndoGlobalKnobPayload * p, bool isUndo) {
    const tGlobalKnob * target = isUndo ? p->before : p->after;
    tMessageContent     msg    = {0};

    for (uint32_t i = 0; i < MAX_NUM_KNOBS; i++) {
        // Only touch knobs that actually differ — the device does not need to hear about the 100+
        // that this edit never went near.
        if (memcmp(&gGlobalKnobArray[i], &target[i], sizeof(tGlobalKnob)) == 0) {
            continue;
        }
        gGlobalKnobArray[i] = target[i];

        memset(&msg, 0, sizeof(msg));

        if (target[i].assigned) {
            msg.cmd                              = eMsgCmdAssignGlobalKnob;
            msg.globalKnobAssignData.slotIndex   = target[i].slotIndex;
            msg.globalKnobAssignData.location    = target[i].location;
            msg.globalKnobAssignData.moduleIndex = target[i].moduleIndex;
            msg.globalKnobAssignData.paramIndex  = target[i].paramIndex;
            msg.globalKnobAssignData.knobIndex   = i;
        } else {
            msg.cmd                              = eMsgCmdDeassignGlobalKnob;
            msg.globalKnobDeassignData.knobIndex = i;
        }
        msg_send(&gToUsbThread, &msg);
    }

    synthlib_request_redraw();
}

// ─── Cable edits ───────────────────────────────────────────────────────────

// The bracket opened by undo_begin_cable_edit(). Only one can be open at a time; the cable
// commands are driven from the UI thread one user action at a time, so that is not a race,
// just a guard against a nested bracket stealing the outer one's before-image.

static tCableKey cable_key_from_entry(uint32_t slot, uint32_t location, const tUndoCableEntry * ce) {
    tCableKey key = {0};  // Zeroed whole: get_cable() compares keys with memcmp, so padding counts

    key.slot                 = slot;
    key.location             = location;
    key.moduleFromIndex      = ce->fromIndex;
    key.connectorFromIoCount = ce->fromIoCount;
    key.linkType             = ce->linkType;
    key.moduleToIndex        = ce->toIndex;
    key.connectorToIoCount   = ce->toIoCount;

    return key;
}

// Every live cable in one location. Returns the count and points *out at a malloc'd array, or
// NULL when there are none (or on allocation failure, which then reads as an empty location —
// see the guard in undo_commit_cable_edit()).
static uint32_t snapshot_cables(uint32_t slot, uint32_t location, tUndoCableEntry ** out) {
    uint32_t          count   = 0;
    tUndoCableEntry * entries = malloc(MAX_NUM_CABLES * sizeof(tUndoCableEntry));

    *out = NULL;

    if (entries == NULL) {
        return 0;
    }

    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        tCable * cable = get_cable_slot(slot, location, i);

        if ((cable == NULL) || !cable->active) {
            continue;
        }
        entries[count].fromIndex   = cable->key.moduleFromIndex;
        entries[count].fromIoCount = cable->key.connectorFromIoCount;
        entries[count].toIndex     = cable->key.moduleToIndex;
        entries[count].toIoCount   = cable->key.connectorToIoCount;
        entries[count].linkType    = cable->key.linkType;
        entries[count].colour      = cable->colour;
        entries[count].place       = i;
        count++;
    }

    if (count == 0) {
        free(entries);
        return 0;
    }
    tUndoCableEntry * shrunk = realloc(entries, count * sizeof(tUndoCableEntry));

    *out = (shrunk != NULL) ? shrunk : entries;

    return count;
}

static bool cable_entry_same_key(const tUndoCableEntry * a, const tUndoCableEntry * b) {
    return (a->fromIndex == b->fromIndex) && (a->fromIoCount == b->fromIoCount)
           && (a->toIndex == b->toIndex) && (a->toIoCount == b->toIoCount)
           && (a->linkType == b->linkType);
}

static const tUndoCableEntry * find_cable_entry(const tUndoCableEntry * list, uint32_t count,
                                                const tUndoCableEntry * want) {
    for (uint32_t i = 0; i < count; i++) {
        if (cable_entry_same_key(&list[i], want)) {
            return &list[i];
        }
    }

    return NULL;
}

// notes §6
static bool cable_sets_differ(const tUndoCableEntry * a, uint32_t aCount,
                              const tUndoCableEntry * b, uint32_t bCount) {
    if (aCount != bCount) {
        return true;
    }

    for (uint32_t i = 0; i < aCount; i++) {
        const tUndoCableEntry * match = find_cable_entry(b, bCount, &a[i]);

        if ((match == NULL) || (match->colour != a[i].colour)) {
            return true;
        }
    }

    return false;
}

void undo_begin_cable_edit(uint32_t slot, uint32_t location) {
    if (gCableEditOpen) {
        return;  // Already bracketed by an outer edit, which owns the before-image
    }
    gCableEditOpen        = true;
    gCableEditSlot        = slot;
    gCableEditLocation    = location;
    gCableEditBeforeCount = snapshot_cables(slot, location, &gCableEditBefore);
}

void undo_commit_cable_edit(void) {
    if (!gCableEditOpen) {
        return;
    }
    gCableEditOpen = false;

    tUndoCableEntry *       after      = NULL;
    uint32_t                afterCount = snapshot_cables(gCableEditSlot, gCableEditLocation, &after);

    // A snapshot that failed to allocate looks empty, and restoring from it would delete every
    // cable in the location. Dropping the command instead costs an undo step and nothing else.
    bool                    usable     = ((gCableEditBeforeCount == 0) || (gCableEditBefore != NULL))
                                         && ((afterCount == 0) || (after != NULL));

    tUndoCableEditPayload * p          = NULL;

    if (usable && cable_sets_differ(gCableEditBefore, gCableEditBeforeCount, after, afterCount)) {
        p = malloc(sizeof(tUndoCableEditPayload));
    }

    if (p == NULL) {
        free(gCableEditBefore);
        free(after);
        gCableEditBefore      = NULL;
        gCableEditBeforeCount = 0;
        return;
    }
    p->slot               = gCableEditSlot;
    p->location           = gCableEditLocation;
    p->before             = gCableEditBefore;
    p->beforeCount        = gCableEditBeforeCount;
    p->after              = after;
    p->afterCount         = afterCount;

    gCableEditBefore      = NULL;
    gCableEditBeforeCount = 0;
    stack_push(eUndoCmdCableEdit, p);
}

// The cables are the snapshot's by now, but one that was there all along may be in another place of the list. Only here:
// the G2 keeps its own order
static void settle_cable_places(uint32_t slot, uint32_t location, const tUndoCableEntry * entries, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        delete_cable(cable_key_from_entry(slot, location, &entries[i]));
    }

    for (uint32_t i = 0; i < count; i++) {
        tCableKey key   = cable_key_from_entry(slot, location, &entries[i]);
        tCable    cable = {.key = key, .colour = entries[i].colour, .active = true};

        write_cable_at(key, &cable, entries[i].place);
    }
}

// Drives the location's cables to the chosen snapshot: delete what the snapshot does not have,
// then write what it does. Colour is carried in the snapshot rather than re-derived, so a
// user's colour override survives undo just as the topology does.
static void apply_cable_edit(tUndoCableEditPayload * p, bool isUndo) {
    const tUndoCableEntry * target      = isUndo ? p->before : p->after;
    uint32_t                targetCount = isUndo ? p->beforeCount : p->afterCount;
    tUndoCableEntry *       live        = NULL;
    uint32_t                liveCount   = snapshot_cables(p->slot, p->location, &live);

    for (uint32_t i = 0; i < liveCount; i++) {
        if (find_cable_entry(target, targetCount, &live[i]) != NULL) {
            continue;
        }
        tCableKey key = cable_key_from_entry(p->slot, p->location, &live[i]);

        cable_send_message(eMsgCmdDeleteCable, p->slot, p->location, &key, live[i].colour);
        delete_cable(key);
    }

    free(live);

    for (uint32_t i = 0; i < targetCount; i++) {
        tCableKey key      = cable_key_from_entry(p->slot, p->location, &target[i]);
        tCable *  existing = get_cable(key);

        if ((existing != NULL) && (existing->colour == target[i].colour)) {
            continue;
        }
        // A cable that is merely the wrong colour must be RECOLOURED, not rewritten: the G2
        // treats a write as an add and would end up holding it twice. See
        // send_write_cable_colour() in usbComms.c.
        uint32_t  cmd      = (existing != NULL) ? eMsgCmdSetCableColour : eMsgCmdWriteCable;

        tCable    cable    = {0};
        cable.key    = key;
        cable.colour = target[i].colour;
        cable.active = true;
        write_cable_at(key, &cable, target[i].place);  // Updates the colour in place if the cable already exists
        cable_send_message(cmd, p->slot, p->location, &key, cable.colour);
    }

    settle_cable_places(p->slot, p->location, target, targetCount);
    update_module_up_rates();
    synthlib_request_redraw();
}

// notes §7
static void apply_module_replace(tUndoModuleReplacePayload * p, bool isUndo) {
    const tClipboardModule * image  = isUndo ? &p->before : &p->after;
    tModule *                module = get_module(p->key);
    uint32_t                 v      = 0;
    uint32_t                 i      = 0;
    uint32_t                 l      = 0;

    if (module == NULL) {
        return;
    }
    module->type                = image->type;
    module->colour              = image->colour;
    module->upRate              = image->upRate;
    module->excludeFromMutation = image->excludeFromMutation;
    module->unknown1            = image->unknown1;
    module->actualParamCount    = image->paramCount;
    module->modeCount           = module_mode_count(image->type);
    COPY_STRING(module->name, image->name);

    for (v = 0; v < NUM_VARIATIONS_USB; v++) {
        for (i = 0; i < MAX_NUM_PARAMETERS; i++) {
            module->param[v][i] = image->param[v][i];
        }
    }

    for (i = 0; i < MAX_NUM_MODES; i++) {
        module->mode[i].value = image->mode[i];
    }

    for (i = 0; i < MAX_NUM_PARAMETERS; i++) {
        module->paramNumLabels[i] = image->paramNumLabels[i];

        for (l = 0; l < MAX_NUM_LABELS; l++) {
            module->paramNameSet[i][l] = image->paramNameSet[i][l];
            COPY_STRING(module->paramName[i][l], image->paramName[i][l]);
        }
    }

    // One whole-patch write, for the same reason module_replace() sends one: the device treats a
    // module write as an add, and a row of per-field commands would race the patch version.
    tMessageContent msg = {0};
    msg.cmd  = eMsgCmdWritePatch;
    msg.slot = p->key.slot;
    msg_send(&gToUsbThread, &msg);

    synthlib_request_redraw();
}

void undo_push_module_replace(tModuleKey key, const tClipboardModule * before,
                              const tClipboardModule * after) {
    tUndoModuleReplacePayload * p = malloc(sizeof(tUndoModuleReplacePayload));

    if (p == NULL) {
        return;
    }
    p->key    = key;
    p->before = *before;
    p->after  = *after;
    stack_push(eUndoCmdModuleReplace, p);
}

void undo_push_param_change(tModuleKey key, uint32_t paramIndex, uint32_t variation,
                            uint32_t oldValue, uint32_t newValue) {
    if (oldValue == newValue) {
        return;
    }
    tUndoParamPayload * p = malloc(sizeof(tUndoParamPayload));

    if (!p) {
        return;
    }
    p->key       = key;
    p->index     = paramIndex;
    p->variation = variation;
    p->oldValue  = oldValue;
    p->newValue  = newValue;
    p->isMode    = false;
    stack_push(eUndoCmdParam, p);
}

void undo_push_mode_change(tModuleKey key, uint32_t modeIndex,
                           uint32_t oldValue, uint32_t newValue) {
    if (oldValue == newValue) {
        return;
    }
    tUndoParamPayload * p = malloc(sizeof(tUndoParamPayload));

    if (!p) {
        return;
    }
    p->key       = key;
    p->index     = modeIndex;
    p->variation = 0;
    p->oldValue  = oldValue;
    p->newValue  = newValue;
    p->isMode    = true;
    stack_push(eUndoCmdParam, p);
}

static void apply_param(tUndoParamPayload * p, bool isUndo) {
    tModule * mod   = get_module(p->key);

    if (!mod) {
        return;
    }
    uint32_t  value = isUndo ? p->oldValue : p->newValue;

    if (p->isMode) {
        if (p->index >= MAX_NUM_MODES) {
            LOG_ERROR("apply_param: mode index %u out of range\n", p->index);
            return;
        }
        mod->mode[p->index].value = value;
        send_mode_value(p->key.slot, p->key, p->index, value);
    } else {
        if (p->variation >= NUM_VARIATIONS_USB || p->index >= MAX_NUM_PARAMETERS) {
            LOG_ERROR("apply_param: param index %u or variation %u out of range\n", p->index, p->variation);
            return;
        }
        set_param_value(mod, p->variation, p->index, (uint8_t)value);

        if ((p->key.location != (uint32_t)locationMorph) && (paramLocationList[mod->param[p->variation][p->index].paramRef].type == paramTypeCustomData)) {
            send_custom_data_value(p->key.slot, p->key);
        } else {
            send_param_value(p->key.slot, p->key, p->index, p->variation, value);
        }
    }
    synthlib_request_redraw();
}

void undo_push_param_block(tModuleKey key, uint32_t variation, uint32_t count,
                           const uint8_t * oldValues, const uint8_t * newValues) {
    if ((count > MAX_NUM_PARAMETERS) || (memcmp(oldValues, newValues, count) == 0)) {
        return;
    }
    tUndoParamBlockPayload * p = malloc(sizeof(tUndoParamBlockPayload));

    if (!p) {
        return;
    }
    p->key       = key;
    p->variation = variation;
    p->count     = count;
    memcpy(p->oldValue, oldValues, count);
    memcpy(p->newValue, newValues, count);
    stack_push(eUndoCmdParamBlock, p);
}

static void apply_param_block(tUndoParamBlockPayload * p, bool isUndo) {
    tModule *       mod    = get_module(p->key);
    const uint8_t * values = isUndo ? p->oldValue : p->newValue;

    if (!mod || (p->variation >= NUM_VARIATIONS_USB)) {
        return;
    }

    for (uint32_t i = 0; i < p->count; i++) {
        if (mod->param[p->variation][i].value != values[i]) {
            set_param_value(mod, p->variation, i, values[i]);
            send_param_value(p->key.slot, p->key, i, p->variation, values[i]);
        }
    }

    synthlib_request_redraw();
}

static void apply_knob_entry(uint32_t slot, uint32_t idx, const tKnob * k) {
    gKnobArray[slot].knob[idx] = *k;

    tMessageContent msg = {0};

    if (k->assigned) {
        msg.cmd                       = eMsgCmdAssignKnob;
        msg.slot                      = slot;
        msg.knobAssignData.moduleKey  = (tModuleKey){
            slot, k->location, k->moduleIndex
        };
        msg.knobAssignData.paramIndex = k->paramIndex;
        msg.knobAssignData.knobIndex  = idx;
        msg_send(&gToUsbThread, &msg);
    } else {
        msg.cmd                        = eMsgCmdDeassignKnob;
        msg.slot                       = slot;
        msg.knobDeassignData.knobIndex = idx;
        msg_send(&gToUsbThread, &msg);
    }
}

static void apply_knob(tUndoKnobPayload * p, bool isUndo) {
    for (uint32_t i = 0; i < p->count; i++) {
        apply_knob_entry(p->slot, p->index[i], isUndo ? &p->before[i] : &p->after[i]);
    }

    synthlib_request_redraw();
}

void undo_push_knob(uint32_t slot,
                    uint32_t idx1, const tKnob * before1, const tKnob * after1,
                    int32_t idx2, const tKnob * before2, const tKnob * after2) {
    tUndoKnobPayload * p = malloc(sizeof(tUndoKnobPayload));

    if (!p) {
        return;
    }
    p->slot      = slot;
    p->count     = 1;
    p->index[0]  = idx1;
    p->before[0] = *before1;
    p->after[0]  = *after1;

    if (idx2 >= 0 && before2 && after2) {
        p->index[1]  = (uint32_t)idx2;
        p->before[1] = *before2;
        p->after[1]  = *after2;
        p->count     = 2;
    }
    stack_push(eUndoCmdKnob, p);
}

static void apply_module_name(tUndoModuleNamePayload * p, bool isUndo) {
    tModule *       mod  = get_module(p->key);

    if (!mod) {
        return;
    }
    const char *    name = isUndo ? p->oldName : p->newName;
    tMessageContent msg  = {0};

    COPY_STRING(mod->name, name);
    msg.cmd                       = eMsgCmdSetModuleLabel;
    msg.slot                      = p->key.slot;
    msg.moduleLabelData.moduleKey = p->key;
    COPY_STRING(msg.moduleLabelData.name, name);
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

void undo_push_module_name(tModuleKey key, const char * oldName, const char * newName) {
    if (strcmp(oldName, newName) == 0) {
        return;
    }
    tUndoModuleNamePayload * p = malloc(sizeof(tUndoModuleNamePayload));

    if (!p) {
        return;
    }
    p->key = key;
    COPY_STRING(p->oldName, oldName);
    COPY_STRING(p->newName, newName);
    stack_push(eUndoCmdModuleName, p);
}

static void apply_param_name(tUndoParamNamePayload * p, bool isUndo) {
    tModule *       mod  = get_module(p->key);

    if (!mod || p->paramIndex >= MAX_NUM_PARAMETERS) {
        return;
    }
    uint32_t        pi   = p->paramIndex;
    uint32_t        li   = p->labelIndex;
    const char *    name = isUndo ? p->oldName : p->newName;
    bool            set  = isUndo ? p->oldSet : p->newSet;

    if (li >= MAX_NUM_LABELS) {
        return;
    }
    mod->paramNameSet[pi][li]     = set;
    COPY_STRING(mod->paramName[pi][li], name);

    // GROW ONLY. Undoing the rename of one Channel Select button must not drop the names of the
    // others — the count is how many names the parameter HAS, not how many this edit touched.
    if (set && (mod->paramNumLabels[pi] < (li + 1))) {
        mod->paramNumLabels[pi] = li + 1;
    } else if (!set && (li == 0) && (mod->paramNumLabels[pi] <= 1)) {
        mod->paramNumLabels[pi] = 0;
    }
    tMessageContent msg  = {0};

    msg.cmd                       = eMsgCmdSetParamLabel;
    msg.slot                      = p->key.slot;
    msg.paramLabelData.moduleKey  = p->key;
    msg.paramLabelData.paramIndex = pi;
    COPY_STRING(msg.paramLabelData.name, set ? name : "");
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

void undo_push_param_name(tModuleKey key, uint32_t paramIndex, uint32_t labelIndex,
                          const char * oldName, bool oldSet,
                          const char * newName, bool newSet) {
    if (oldSet == newSet && strcmp(oldName, newName) == 0) {
        return;
    }
    tUndoParamNamePayload * p = malloc(sizeof(tUndoParamNamePayload));

    if (!p) {
        return;
    }
    p->key        = key;
    p->paramIndex = paramIndex;
    p->labelIndex = labelIndex;
    COPY_STRING(p->oldName, oldName);
    p->oldSet     = oldSet;
    COPY_STRING(p->newName, newName);
    p->newSet     = newSet;
    stack_push(eUndoCmdParamName, p);
}

static void apply_patch_descr(tUndoPatchDescrPayload * p, bool isUndo) {
    uint8_t         value = isUndo ? p->oldValue : p->newValue;

    switch (p->which) {
        case UNDO_PATCH_DESCR_VOICE_COUNT: gPatchDescr[p->slot].voiceCount = value;
            break;
        case UNDO_PATCH_DESCR_MONO_POLY:   gPatchDescr[p->slot].monoPoly   = value;
            break;
        case UNDO_PATCH_DESCR_CATEGORY:    gPatchDescr[p->slot].category   = value;
            break;
    }
    tMessageContent msg   = {0};
    msg.cmd  = eMsgCmdWritePatchDescr;
    msg.slot = p->slot;
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

static void apply_module_exclude(tUndoModuleExcludePayload * p, bool isUndo) {
    tModule * module = get_module(p->key);
    uint32_t  value  = isUndo ? p->oldValue : p->newValue;

    if (module != NULL) {
        module->excludeFromMutation = value;
        send_mutation_lock_value(p->key.slot, p->key, value);
    }
    synthlib_request_redraw();
}

void undo_push_module_exclude(tModuleKey key, uint8_t oldValue, uint8_t newValue) {
    if (oldValue == newValue) {
        return;
    }
    tUndoModuleExcludePayload * p = malloc(sizeof(tUndoModuleExcludePayload));

    if (!p) {
        return;
    }
    p->key      = key;
    p->oldValue = oldValue;
    p->newValue = newValue;
    stack_push(eUndoCmdModuleExclude, p);
}

void undo_push_patch_descr(uint32_t slot, uint8_t which, uint8_t oldValue, uint8_t newValue) {
    if (oldValue == newValue) {
        return;
    }
    tUndoPatchDescrPayload * p = malloc(sizeof(tUndoPatchDescrPayload));

    if (!p) {
        return;
    }
    p->slot     = slot;
    p->which    = which;
    p->oldValue = oldValue;
    p->newValue = newValue;
    stack_push(eUndoCmdPatchDescr, p);
}

static void apply_patch_name(tUndoPatchNamePayload * p, bool isUndo) {
    const char *    name = isUndo ? p->oldName : p->newName;
    tMessageContent msg  = {0};

    COPY_STRING(gGlobalSettings.slot[p->slot].patchName, name);
    msg.cmd  = eMsgCmdSetPatchName;
    msg.slot = p->slot;
    COPY_STRING(msg.patchName.name, name);
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

void undo_push_patch_name(uint32_t slot, const char * oldName, const char * newName) {
    if (strcmp(oldName, newName) == 0) {
        return;
    }
    tUndoPatchNamePayload * p = malloc(sizeof(tUndoPatchNamePayload));

    if (!p) {
        return;
    }
    p->slot = slot;
    COPY_STRING(p->oldName, oldName);
    COPY_STRING(p->newName, newName);
    stack_push(eUndoCmdPatchName, p);
}

static void apply_perf_name(tUndoPerfNamePayload * p, bool isUndo) {
    const char *    name = isUndo ? p->oldName : p->newName;
    tMessageContent msg  = {0};

    COPY_STRING(gGlobalSettings.perfName, name);
    msg.cmd = eMsgCmdWritePerfName;
    msg_send(&gToUsbThread, &msg);
    synthlib_request_redraw();
}

void undo_push_perf_name(const char * oldName, const char * newName) {
    if (strcmp(oldName, newName) == 0) {
        return;
    }
    tUndoPerfNamePayload * p = malloc(sizeof(tUndoPerfNamePayload));

    if (!p) {
        return;
    }
    COPY_STRING(p->oldName, oldName);
    COPY_STRING(p->newName, newName);
    stack_push(eUndoCmdPerfName, p);
}

static void apply_perf_setting(tUndoPerfSettingPayload * p, bool isUndo) {
    uint8_t value = isUndo ? p->oldValue : p->newValue;

    switch (p->which) {
        case UNDO_PERF_SLOT_ENABLED:
            gGlobalSettings.slot[p->slot].enabled       = value;
            break;

        case UNDO_PERF_SLOT_KEYBOARD:
            gPerfSettings.slot[p->slot].keyboardEnabled = value;
            break;

        case UNDO_PERF_SLOT_HOLD:
            gPerfSettings.slot[p->slot].holdEnabled     = value;
            break;

        case UNDO_PERF_KEYBOARD_RANGE:
            gPerfSettings.keyboardRange                 = value;
            break;
    }
    send_perf_settings_msg();
    synthlib_request_redraw();
}

void undo_push_perf_setting(uint8_t which, int32_t slot, uint8_t oldValue, uint8_t newValue) {
    if (oldValue == newValue) {
        return;
    }
    tUndoPerfSettingPayload * p = malloc(sizeof(tUndoPerfSettingPayload));

    if (!p) {
        return;
    }
    p->which    = which;
    p->slot     = slot;
    p->oldValue = oldValue;
    p->newValue = newValue;
    stack_push(eUndoCmdPerfSetting, p);
}

// ─── Morph amounts ─────────────────────────────────────────────────────────

void undo_push_param_morph(tModuleKey key, uint32_t paramIndex, uint32_t variation, uint32_t group,
                           uint8_t oldRange, uint8_t newRange) {
    if (oldRange == newRange) {
        return;
    }
    tUndoMorphPayload * p = malloc(sizeof(tUndoMorphPayload));

    if (!p) {
        return;
    }
    *p = (tUndoMorphPayload){
        key, paramIndex, variation, group, oldRange, newRange
    };
    stack_push(eUndoCmdMorph, p);
}

static void apply_morph(const tUndoMorphPayload * p, bool isUndo) {
    tModule * mod   = get_module(p->key);
    uint8_t   range = isUndo ? p->oldRange : p->newRange;

    if (  !mod || (p->variation >= NUM_VARIATIONS_USB) || (p->paramIndex >= MAX_NUM_PARAMETERS)
       || (p->group >= NUM_MORPHS)) {
        return;
    }
    mod->param[p->variation][p->paramIndex].morphRange[p->group] = range;
    send_param_morph(p->key.slot, p->key, p->paramIndex, p->group, p->variation, range);
}

// ─── A dial of the settings panels ─────────────────────────────────────────

void undo_begin_dial_edit(tModuleKey key, uint32_t paramIndex, uint32_t variation) {
    tUndoState * u   = undo_state();
    tModule *    mod = get_module(key);

    u->dialOpen = (mod != NULL) && (paramIndex < MAX_NUM_PARAMETERS) && (variation < NUM_VARIATIONS_USB);

    if (u->dialOpen) {
        u->dialKey       = key;
        u->dialParam     = paramIndex;
        u->dialVariation = variation;
        u->dialBefore    = mod->param[variation][paramIndex].value;
    }
}

void undo_commit_dial_edit(void) {
    tUndoState * u   = undo_state();
    tModule *    mod = u->dialOpen ? get_module(u->dialKey) : NULL;

    u->dialOpen = false;

    if (mod != NULL) {
        undo_push_param_change(u->dialKey, u->dialParam, u->dialVariation, u->dialBefore,
                               mod->param[u->dialVariation][u->dialParam].value);
    }
}

// ─── Synth settings, performance settings and tempo ────────────────────────

static void settings_take(tUndoSettings * out) {
    memset(out, 0, sizeof(*out));
    memcpy(&out->synth, &gSynthSettings, sizeof(out->synth));
    memcpy(&out->perf, &gPerfSettings, sizeof(out->perf));
    out->masterClock = gGlobalSettings.masterClock;
}

void undo_begin_settings_edit(void) {
    tUndoState * u = undo_state();

    settings_take(&u->settingsBefore);
    u->settingsOpen = true;
}

void undo_commit_settings_edit(void) {
    tUndoState *           u = undo_state();
    tUndoSettings          after;

    if (!u->settingsOpen) {
        return;
    }
    u->settingsOpen = false;
    settings_take(&after);

    if (memcmp(&after, &u->settingsBefore, sizeof(after)) == 0) {
        return;
    }
    tUndoSettingsPayload * p = malloc(sizeof(tUndoSettingsPayload));

    if (!p) {
        return;
    }
    p->before       = u->settingsBefore;
    p->after        = after;
    stack_push(eUndoCmdSettings, p);
}

void undo_push_tempo(uint8_t oldBpm, uint8_t newBpm) {
    if (oldBpm == newBpm) {
        return;
    }
    tUndoSettingsPayload * p = malloc(sizeof(tUndoSettingsPayload));

    if (!p) {
        return;
    }
    settings_take(&p->after);
    p->before             = p->after;
    p->before.masterClock = oldBpm;
    p->after.masterClock  = newBpm;
    stack_push(eUndoCmdSettings, p);
}

// notes §11 - only what the edit changed, so a setting the G2 has since changed itself is left alone
static bool put_changed_bytes(void * live, const void * target, const void * leaving, size_t size) {
    uint8_t *       to      = live;
    const uint8_t * want    = target;
    const uint8_t * was     = leaving;
    bool            changed = false;

    for (size_t i = 0; i < size; i++) {
        if (want[i] != was[i]) {
            to[i]   = want[i];
            changed = true;
        }
    }

    return changed;
}

static void apply_settings(const tUndoSettingsPayload * p, bool isUndo) {
    const tUndoSettings * target  = isUndo ? &p->before : &p->after;
    const tUndoSettings * leaving = isUndo ? &p->after : &p->before;

    if (put_changed_bytes((void *)&gSynthSettings, &target->synth, &leaving->synth, sizeof(target->synth))) {
        send_synth_settings_msg();
    }

    if (put_changed_bytes((void *)&gPerfSettings, &target->perf, &leaving->perf, sizeof(target->perf))) {
        send_perf_settings_msg();
    }

    if (target->masterClock != leaving->masterClock) {
        gGlobalSettings.masterClock = target->masterClock;
        send_master_clock_bpm(target->masterClock);
    }
}

// ─── A whole patch or performance ──────────────────────────────────────────

// notes §12
void undo_begin_patch_edit(uint32_t scope) {
    tUndoState * u = undo_state();

    undo_image_free(u->imageBefore);
    u->imageBefore = undo_image_take(scope);
}

static void push_image(tUndoImage * before) {
    tUndoImage *        after = undo_image_take(before->scope);
    tUndoImagePayload * p     = ((after != NULL) && !undo_image_same(before, after)) ? malloc(sizeof(tUndoImagePayload)) : NULL;

    if (p == NULL) {
        undo_image_free(before);
        undo_image_free(after);
        return;
    }
    p->before = before;
    p->after  = after;
    stack_push(eUndoCmdImage, p);
}

void undo_commit_patch_edit(void) {
    tUndoState * u      = undo_state();
    tUndoImage * before = u->imageBefore;

    u->imageBefore = NULL;

    if (before != NULL) {
        push_image(before);
    }
}

void undo_expect_bank_load(uint32_t slot) {
    tUndoState * u = undo_state();

    undo_image_free(u->bankBefore);
    u->bankBefore = undo_image_take(slot);
}

// ─── Module rates ──────────────────────────────────────────────────────────

bool undo_applying(void) {
    return undo_state()->applying;
}

void undo_begin_up_rates(uint32_t slot, uint32_t location) {
    tUndoState *          u = undo_state();
    tUndoUpRatesPayload * p = calloc(1, sizeof(tUndoUpRatesPayload));

    free_up_rates(u->rates);
    u->rates       = p;

    if (p == NULL) {
        return;
    }
    p->slot        = slot;
    p->location    = location;
    p->beforeCount = snapshot_cables(slot, location, &p->before);

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * mod = get_module_slot(slot, location, i);

        p->rateBefore[i] = ((mod != NULL) && mod->active) ? (uint8_t)mod->upRate : 0;
    }
}

void undo_commit_up_rates(void) {
    tUndoState *          u = undo_state();
    tUndoUpRatesPayload * p = u->rates;

    u->rates      = NULL;

    if (p == NULL) {
        return;
    }
    p->afterCount = snapshot_cables(p->slot, p->location, &p->after);

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * mod = get_module_slot(p->slot, p->location, i);

        p->rateAfter[i] = ((mod != NULL) && mod->active) ? (uint8_t)mod->upRate : 0;
    }

    stack_push(eUndoCmdUpRates, p);
}

static void apply_up_rates(const tUndoUpRatesPayload * p, bool isUndo) {
    const tUndoCableEntry * from      = isUndo ? p->after : p->before;
    const tUndoCableEntry * to        = isUndo ? p->before : p->after;
    uint32_t                fromCount = isUndo ? p->afterCount : p->beforeCount;
    uint32_t                toCount   = isUndo ? p->beforeCount : p->afterCount;

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule *       mod  = get_module_slot(p->slot, p->location, i);
        uint8_t         rate = isUndo ? p->rateBefore[i] : p->rateAfter[i];

        if ((mod == NULL) || !mod->active || (p->rateBefore[i] == p->rateAfter[i]) || (mod->upRate == rate)) {
            continue;
        }
        mod->upRate              = rate;

        tMessageContent msg  = {0};

        msg.cmd                  = eMsgCmdSetModuleUpRate;
        msg.slot                 = p->slot;
        msg.moduleData.moduleKey = mod->key;
        msg.moduleData.upRate    = rate;
        msg_send(&gToUsbThread, &msg);
    }

    for (uint32_t i = 0; i < toCount; i++) {
        const tUndoCableEntry * was = find_cable_entry(from, fromCount, &to[i]);

        if ((was != NULL) && (was->colour != to[i].colour)) {
            tCableKey key   = cable_key_from_entry(p->slot, p->location, &to[i]);
            tCable *  cable = get_cable(key);

            if (cable != NULL) {
                cable->colour = to[i].colour;
                cable_send_message(eMsgCmdSetCableColour, p->slot, p->location, &key, cable->colour);
            }
        }
    }
}

// ─── Public undo / redo ────────────────────────────────────────────────────

// notes §9
void undo_reconcile(void) {
    tUndoState * u        = undo_state();
    uint32_t     replaced = 0;

    if (atomic_exchange(&u->stale, false)) {
        undo_clear();
    }

    for (uint32_t i = 0; i <= MAX_SLOTS; i++) {
        uint32_t serial = gPatchContentSerial[i];

        if (serial != u->contentSerial[i]) {
            u->contentSerial[i] = serial;
            replaced           |= 1u << i;
        }
    }

    if (replaced == 0) {
        return;
    }
    tUndoImage * asked    = u->bankBefore;

    if ((asked != NULL) && ((replaced & (1u << UNDO_SCOPE_PERF)) == 0) && ((replaced & (1u << asked->scope)) != 0)) {
        u->bankBefore = NULL;
        replaced     &= ~(1u << asked->scope);
        gEditorInputSerial++;
        push_image(asked);
    }

    if ((replaced & (1u << UNDO_SCOPE_PERF)) != 0) {
        replaced = (1u << (UNDO_SCOPE_PERF + 1u)) - 1u;
    } else if (replaced != 0) {
        replaced |= 1u << UNDO_SCOPE_PERF;   // a kept performance holds the replaced slot too
    }

    for (int32_t i = u->count - 1; i >= 0; i--) {
        if ((u->history[i].scope <= UNDO_SCOPE_PERF) && ((replaced & (1u << u->history[i].scope)) != 0)) {
            stack_remove(i, i + 1);
        }
    }

    synthlib_request_redraw();
}

void undo_invalidate(void) {
    if (gUndoState != NULL) {
        atomic_store(&((tUndoState *)gUndoState)->stale, true);
    }
}

bool undo_can_undo(void) {
    return gUndoCursor > 0;
}

bool undo_can_redo(void) {
    return gUndoCursor < gUndoCount;
}

static void apply_command(tUndoCommand * cmd, bool isUndo) {
    switch (cmd->type) {
        case eUndoCmdMove:
            apply_move(cmd->payload, isUndo);
            break;

        case eUndoCmdDelete:

            if (isUndo) {
                apply_delete_undo(cmd->payload);
            } else {
                apply_delete_redo(cmd->payload);
            }
            break;

        case eUndoCmdPaste:

            if (isUndo) {
                apply_paste_undo(cmd->payload);
            } else {
                apply_paste_redo(cmd->payload);
            }
            break;

        case eUndoCmdParam:
            apply_param(cmd->payload, isUndo);
            break;

        case eUndoCmdParamBlock:
            apply_param_block(cmd->payload, isUndo);
            break;

        case eUndoCmdKnob:
            apply_knob(cmd->payload, isUndo);
            break;

        case eUndoCmdModuleName:
            apply_module_name(cmd->payload, isUndo);
            break;

        case eUndoCmdParamName:
            apply_param_name(cmd->payload, isUndo);
            break;

        case eUndoCmdPatchDescr:
            apply_patch_descr(cmd->payload, isUndo);
            break;

        case eUndoCmdPatchName:
            apply_patch_name(cmd->payload, isUndo);
            break;

        case eUndoCmdPerfName:
            apply_perf_name(cmd->payload, isUndo);
            break;

        case eUndoCmdPerfSetting:
            apply_perf_setting(cmd->payload, isUndo);
            break;

        case eUndoCmdModuleExclude:
            apply_module_exclude(cmd->payload, isUndo);
            break;

        case eUndoCmdCableEdit:
            apply_cable_edit(cmd->payload, isUndo);
            break;

        case eUndoCmdCreate:
            apply_create(cmd->payload, isUndo);
            break;

        case eUndoCmdModuleColour:
            apply_module_colour(cmd->payload, isUndo);
            break;

        case eUndoCmdMidiCc:
            apply_midi_cc(cmd->payload, isUndo);
            break;

        case eUndoCmdGlobalKnob:
            apply_global_knob(cmd->payload, isUndo);
            break;

        case eUndoCmdModuleReplace:
            apply_module_replace(cmd->payload, isUndo);
            break;

        case eUndoCmdMorph:
            apply_morph(cmd->payload, isUndo);
            break;

        case eUndoCmdImage:
        {
            const tUndoImagePayload * p = cmd->payload;

            undo_image_put(isUndo ? p->before : p->after, isUndo ? p->after : p->before);
            break;
        }

        case eUndoCmdSettings:
            apply_settings(cmd->payload, isUndo);
            break;

        case eUndoCmdUpRates:
            apply_up_rates(cmd->payload, isUndo);
            break;
    }
}

static void after_apply(void) {
    adjuster_note_patch_changed();   // its knobs work from the values it last saw
    synthlib_request_redraw();
}

void undo_undo(void) {
    undo_reconcile();

    if (!undo_can_undo()) {
        return;
    }
    tUndoState * u    = undo_state();
    uint32_t     step = u->history[u->cursor - 1].step;

    while ((u->cursor > 0) && (u->history[u->cursor - 1].step == step)) {
        u->cursor--;
        u->applying = true;
        apply_command(&u->history[u->cursor], true);
        u->applying = false;
    }
    after_apply();
}

void undo_redo(void) {
    undo_reconcile();

    if (!undo_can_redo()) {
        return;
    }
    tUndoState * u    = undo_state();
    uint32_t     step = u->history[u->cursor].step;

    while ((u->cursor < u->count) && (u->history[u->cursor].step == step)) {
        u->cursor++;
        u->applying = true;
        apply_command(&u->history[u->cursor - 1], false);
        u->applying = false;
    }
    after_apply();
}

void undo_clear(void) {
    tUndoState * u = undo_state();

    stack_remove(0, u->count);

    // An open bracket's before-image would describe a patch that is no longer loaded
    u->midiCcOpen       = false;
    u->globalKnobOpen   = false;
    u->settingsOpen     = false;
    u->dialOpen         = false;
    u->cableOpen        = false;
    free(u->cableBefore);
    u->cableBefore      = NULL;
    u->cableBeforeCount = 0;
    undo_image_free(u->imageBefore);
    u->imageBefore      = NULL;
    undo_image_free(u->bankBefore);
    u->bankBefore       = NULL;
}

// Another document may be the current one, so nothing here goes through undo_state()
static void undo_state_free(void * state) {
    tUndoState * u = state;

    if (u == NULL) {
        return;
    }

    for (int32_t i = 0; i < u->count; i++) {
        free_command(&u->history[i]);
    }

    free(u->history);
    free(u->cableBefore);
    undo_image_free(u->imageBefore);
    undo_image_free(u->bankBefore);
    free_up_rates(u->rates);
    free(u);
}

// SynthLib menuBar notes §2: Undo and Redo at the menu bar's right end, where every plug-in has them
static bool menu_bar_can_undo(bool redo) {
    return redo ? undo_can_redo() : undo_can_undo();
}

static void menu_bar_undo(bool redo) {
    if (redo) {
        undo_redo();
    } else {
        undo_undo();
    }
}

void undo_register_menu_bar(void) {
    static const tMenuBarUndo buttons = {menu_bar_can_undo, menu_bar_undo};

    menu_bar_set_undo(&buttons);
}
