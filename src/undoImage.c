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
// Notes: Docs/code-notes/undoImage.c.md - "// notes §k" refers there.

#include <stdlib.h>
#include <string.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "globalVars.h"
#include "dataBase.h"
#include "msgQueue.h"
#include "patchWrite.h"
#include "protocol.h"
#include "slotSets.h"
#include "soundEngine.h"
#include "undoImage.h"

static char * saved_path(uint32_t scope) {
    return (scope == UNDO_SCOPE_PERF) ? gSavedPerfPath : gSavedPatchPath[scope];
}

static char * scope_name(uint32_t scope) {
    return (scope == UNDO_SCOPE_PERF) ? gGlobalSettings.perfName : gGlobalSettings.slot[scope].patchName;
}

// notes §1
tUndoImage * undo_image_take(uint32_t scope) {
    tUndoImage * image = (scope <= UNDO_SCOPE_PERF) ? (tUndoImage *)calloc(1, sizeof(*image)) : NULL;

    if (image == NULL) {
        return NULL;
    }
    database_write_lock();   // the writers borrow fields of the patch while they work
    image->data       = (scope == UNDO_SCOPE_PERF) ? write_perf_to_memory(&image->size, true)
                                             : write_patch_to_memory(scope, true, &image->size);
    database_write_unlock();

    if (image->data == NULL) {
        free(image);
        return NULL;
    }
    image->scope      = scope;
    image->perfMode   = gGlobalSettings.perfMode;
    image->bankOrigin = gBankOrigin[scope];
    image->pathSerial = gSavedPathSerial[scope];
    COPY_STRING(image->name, scope_name(scope));
    COPY_STRING(image->path, saved_path(scope));
    return image;
}

void undo_image_free(tUndoImage * image) {
    if (image != NULL) {
        free(image->data);
        free(image);
    }
}

size_t undo_image_size(const tUndoImage * image) {
    return (image != NULL) ? (sizeof(*image) + image->size) : 0u;
}

bool undo_image_same(const tUndoImage * a, const tUndoImage * b) {
    return (a->scope == b->scope) && (a->perfMode == b->perfMode) && (a->size == b->size)
           && (strcmp(a->name, b->name) == 0) && (memcmp(a->data, b->data, a->size) == 0);
}

// notes §2
static void put_origin(const tUndoImage * target, const tUndoImage * leaving) {
    uint32_t scope = target->scope;

    if ((strcmp(target->path, leaving->path) != 0) || (target->pathSerial != leaving->pathSerial)) {
        memcpy(saved_path(scope), target->path, sizeof(target->path));
        gSavedPathSerial[scope] = target->pathSerial;
    }

    if (target->bankOrigin != leaving->bankOrigin) {
        gBankOrigin[scope] = target->bankOrigin;
    }
}

static bool put_slot(const tUndoImage * target) {
    int64_t  body  = 0;
    uint8_t  type  = 0;
    uint32_t shown = gPatchDescr[target->scope].activeVariation;

    if ((file_image_body(target->data, (int64_t)target->size, &body, &type) == false) || (type != 0u)) {
        LOG_ERROR("undo: the kept patch does not read back\n");
        return false;
    }
    database_write_lock();
    clear_slot_data(target->scope);
    database_write_unlock();
    parse_patch(target->scope, target->data + body, (int)((int64_t)target->size - body - 2));   // takes the lock itself
    database_write_lock();
    engine_only_header_apply(target->scope, target->data, (size_t)body);
    database_write_unlock();

    if (shown < (uint32_t)NUM_VARIATIONS) {
        gPatchDescr[target->scope].activeVariation = (uint8_t)shown;   // notes §3
    }
    memcpy(scope_name(target->scope), target->name, sizeof(target->name));
    return true;
}

static bool put_performance(const tUndoImage * target) {
    database_write_lock();

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        clear_slot_data(slot);
    }

    database_write_unlock();

    if (perf_image_parse(target->data, (int64_t)target->size) == false) {   // takes the lock itself
        LOG_ERROR("undo: the kept performance does not read back\n");
        return false;
    }
    memcpy(gGlobalSettings.perfName, target->name, sizeof(target->name));
    return true;
}

void undo_image_put(const tUndoImage * target, const tUndoImage * leaving) {
    tMessageContent msg = {0};

    // notes §4
    if ((target->perfMode != leaving->perfMode) && device_ready()) {
        perf_mode_set(target->perfMode != 0u);
        put_origin(target, leaving);
        return;
    }

    if (!((target->scope == UNDO_SCOPE_PERF) ? put_performance(target) : put_slot(target))) {
        return;
    }
    gGlobalSettings.perfMode = target->perfMode;
    put_origin(target, leaving);

    msg.cmd                  = (target->scope == UNDO_SCOPE_PERF) ? eMsgCmdWritePerf : eMsgCmdWritePatch;
    msg.slot                 = (target->scope == UNDO_SCOPE_PERF) ? 0u : target->scope;
    msg_send(&gToUsbThread, &msg);
}
