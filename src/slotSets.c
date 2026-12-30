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
// Notes: Docs/code-notes/slotSets.c.md - "// notes §k" refers there.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "defs.h"
#include "types.h"
#include "utils.h"
#include "msgQueue.h"
#include "dataBase.h"
#include "globalVars.h"
#include "protocol.h"
#include "patchWrite.h"
#include "soundEngine.h"
#include "slotSets.h"

// notes §4 - every section ends inside the file and there is a patch in it: a file of zeros passes its CRC
static bool sections_are_whole(const uint8_t * body, int64_t length, uint8_t type) {
    int64_t  at     = 0;
    uint32_t slots  = 0;
    uint32_t wanted = (type == 1) ? (uint32_t)MAX_SLOTS : 1u;

    if (type > 1) {
        return false;
    }

    if (type == 1) {
        if ((length < 3) || (body[0] != SUB_RESPONSE_PERF_HEADER)) {
            return false;
        }
        at = 3 + (int64_t)((body[1] << 8) | body[2]);
    }

    while (at < length) {
        uint8_t section = body[at++];

        if (section == SUB_RESPONSE_SEL_PARAM_PAGE) {
            at++;
            continue;
        }

        if ((at + 2) > length) {
            return false;
        }
        int64_t count   = (int64_t)((body[at] << 8) | body[at + 1]);

        at    += 2;

        if ((count > INT16_MAX) || ((at + count) > length)) {
            return false;
        }
        slots += ((section == SUB_RESPONSE_PATCH_DESCRIPTION) && (count > 0)) ? 1u : 0u;
        at    += count;
    }
    return slots >= wanted;
}

// notes §2 - where a .pch2/.prf2 image's data starts, after its text header and the version and type bytes; false
// if the header or the CRC is wrong. The data ends 2 bytes before `size`.
bool file_image_body(const uint8_t * buff, int64_t size, int64_t * body, uint8_t * type) {
    int64_t at = 0;

    if ((buff == NULL) || (size < 8)) {
        return false;
    }

    for (int64_t i = 0; i < size; i++) {
        if (buff[i] == 0x00) {
            at = i + 1;
            break;
        }
    }

    if (  (at == 0) || ((at + 2) >= size)
       || ((uint32_t)((buff[size - 2] << 8) | buff[size - 1]) != calc_crc16(buff + at, (uint32_t)((size - at) - 2)))) {
        return false;
    }

    if (sections_are_whole(buff + at + 2, (size - at) - 4, buff[at + 1]) == false) {
        return false;
    }
    *type = buff[at + 1];
    *body = at + 2;
    return true;
}

// A .prf2 or .prfx by its own Type= line, whatever it is called
bool file_is_performance(const char * path) {
    FILE * file     = fopen(path, "rb");
    char   head[96] = {0};

    if (file == NULL) {
        return false;
    }
    (void)fread(head, 1, sizeof(head) - 1u, file);
    fclose(file);
    return strstr(head, "Type=Performance") != NULL;
}

// notes §2
bool perf_image_parse(const uint8_t * buff, int64_t size) {
    int64_t body = 0;
    uint8_t type = 0;

    if ((file_image_body(buff, size, &body, &type) == false) || (type != 1)) {
        return false;
    }
    database_write_lock();                             // parse_perf() does not take it
    parse_perf((uint8_t *)(buff + body), (int)((size - body) - 2));

    for (uint32_t s = 0; s < MAX_SLOTS; s++) {
        protocol_upgrade_patch(s, buff[body - 2]);     // protocol.c notes §28 - a .prf2 opened from disk
    }

    perf_engine_only_header_apply(buff, (size_t)body); // patchWrite.c notes §3
    database_write_unlock();
    return true;
}

// notes §3
void slot_set_other_take(const uint8_t * image, size_t length, const char * perfName) {
    free(gOtherSlotSet);
    gOtherSlotSet    = NULL;
    gOtherSlotSetLen = 0;

    if ((image != NULL) && (length > 0u)) {
        gOtherSlotSet = (uint8_t *)malloc(length);

        if (gOtherSlotSet != NULL) {
            memcpy(gOtherSlotSet, image, length);
            gOtherSlotSetLen = length;
        }
    }
    snprintf(gOtherPerfName, sizeof(gOtherPerfName), "%s", (perfName != NULL) ? perfName : "");
}

// notes §1
void perf_mode_set(bool perf) {
    if (device_ready()) {
        // The G2 swaps its own sets; the editor reads the new one back
        tMessageContent msg = {0};

        msg.cmd                  = perf ? eMsgCmdWriteModePerf : eMsgCmdWriteModePatch;
        gGlobalSettings.perfMode = perf ? 1 : 0;
        msg_send(&gToUsbThread, &msg);
        return;
    }

    if (perf == (gGlobalSettings.perfMode == 1)) {
        return;
    }
    size_t    length  = 0;
    uint8_t * leaving = NULL;
    char      name[CLAVIA_NAME_SIZE + 1];

    database_read_lock();
    leaving                  = write_perf_to_memory(&length, true); // patchWrite.c notes §3 - everything, engine-only too
    database_read_unlock();
    snprintf(name, sizeof(name), "%s", gGlobalSettings.perfName);

    database_write_lock();

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        clear_slot_data(slot);
        init_patch(slot);
    }

    database_write_unlock();

    // The set this mode had when it was last left; a mode never used yet starts empty, as the G2's first does
    if ((gOtherSlotSet != NULL) && (perf_image_parse(gOtherSlotSet, (int64_t)gOtherSlotSetLen) == true)) {
        snprintf(gGlobalSettings.perfName, sizeof(gGlobalSettings.perfName), "%s", gOtherPerfName);
    }
    slot_set_other_take(leaving, length, name);
    free(leaving);

    gGlobalSettings.perfMode = perf ? 1 : 0;

    database_read_lock();
    sound_engine_update_from_patch();
    database_read_unlock();

    if (perf) {
        sound_engine_start_performance();   // soundEngine notes §216
    }
}
