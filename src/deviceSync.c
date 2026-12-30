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

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "msgQueue.h"
#include "globalVars.h"
#include "graphics.h"
#include "prefs.h"
#include "deviceSync.h"
#include "patchWrite.h"

// Does this queued command change the patch the G2 holds? Queries, view state and whole-file
// operations do not: replaying them would be pointless rather than wrong, and counting them as
// divergence would fire the conflict dialog on a reconnect where nothing was actually edited.
static bool command_changes_patch(uint32_t cmd) {
    switch (cmd) {
        case eMsgCmdSetValue:
        case eMsgCmdSetMode:
        case eMsgCmdSetParamMorph:
        case eMsgCmdWriteModule:
        case eMsgCmdDeleteModule:
        case eMsgCmdMoveModule:
        case eMsgCmdSetModuleUpRate:
        case eMsgCmdWriteCable:
        case eMsgCmdSetCableColour:
        case eMsgCmdDeleteCable:
        case eMsgCmdSetModuleLabel:
        case eMsgCmdSetPatchName:
        case eMsgCmdSetModuleColour:
        case eMsgCmdWritePatchDescr:
        case eMsgCmdAssignKnob:
        case eMsgCmdDeassignKnob:
        case eMsgCmdAssignMidiCC:
        case eMsgCmdDeassignMidiCC:
        case eMsgCmdCopyVariation:
        case eMsgCmdWriteVariation:
        case eMsgCmdSetParamLabel:
        case eMsgCmdSetCustomData:
        case eMsgCmdSetMutationLock:
        case eMsgCmdWritePatch:      // a paste, a replaced module, patch notes, several of undo's steps
            return true;

        default:
            return false;
    }
}

// notes §3 - the slots a command edits, with DEVICE_SYNC_PERF for what belongs to the performance
uint32_t device_sync_edited_by(const tMessageContent * msg) {
    switch (msg->cmd) {
        case eMsgCmdWritePerf:
            return DEVICE_SYNC_PERF | ((1u << MAX_SLOTS) - 1u);

        case eMsgCmdWritePerfName:
        case eMsgCmdWritePerfSettings:
        case eMsgCmdAssignGlobalKnob:
        case eMsgCmdDeassignGlobalKnob:
        case eMsgCmdSetMasterClockBPM:
        case eMsgCmdSetMasterClockRun:
            return (gGlobalSettings.perfMode == 1) ? DEVICE_SYNC_PERF : 0u;

        default:
        {
            bool audition = (msg->cmd == eMsgCmdWriteVariation) && (msg->variationData.variation >= NUM_VARIATIONS);

            return (command_changes_patch(msg->cmd) && !audition && (msg->slot < MAX_SLOTS)) ? (1u << msg->slot) : 0u;
        }
    }
}

static uint32_t sKept;          // notes §3 - edits the G2 does not have, though they left the queue; USB thread only
static bool     sSendFailed;

void device_sync_keep_edits(uint32_t slotMask, bool sendFailed) {
    sKept      |= slotMask;
    sSendFailed = sSendFailed || sendFailed;
}

bool device_sync_take_send_failed(void) {
    bool failed = sSendFailed;

    sSendFailed = false;
    return failed;
}

uint32_t device_sync_drain_offline_edits(void) {
    tMessageContent messageContent = {0};
    uint32_t        slotMask       = sKept;
    uint32_t        discarded      = 0;

    sKept = 0;

    while (msg_receive(&gToUsbThread, eRcvPoll, &messageContent) == EXIT_SUCCESS) {
        discarded++;
        slotMask |= device_sync_edited_by(&messageContent);
        memset(&messageContent, 0, sizeof(messageContent));
    }

    if (discarded > 0) {
        LOG_DEBUG("Discarded %u queued command(s) from the offline period, dirty slot mask 0x%x\n",
                  discarded, slotMask);
    }
    return slotMask;
}

// Recovery files are the app's own, not the user's, so they live in the app's folder rather than
// among real patches in whatever directory was last browsed. The dialog quotes the path, which is
// the only time anyone needs to know where it is.
#define RECOVERY_KEEP    (20u)  // Newest N kept; older ones pruned on each write

// What the last write produced, so a subsequent explicit Save As can retire the automatic copy it
// has just made redundant. Only ever holds one conflict's worth — the dialog is modal.
static char sRecoveryPath[MAX_SLOTS + 1][FILE_PATH_SIZE] = {0};   // by slot, then the performance

// Builds (and creates) <app support>/G2Alike/Recovery. Mirrors prefs.cpp's platform choice.
static bool recovery_folder(char * out, size_t outSize) {
#if defined (_WIN32)
    const char * home                   = getenv("APPDATA");   // where prefs.cpp keeps prefs on Windows
#else
    const char * home                   = getenv("HOME");
#endif

    if ((home == NULL) || (home[0] == '\0')) {
        return false;
    }
    char         parent[FILE_PATH_SIZE] = {0};

#if defined (__linux__)
    const char * config                 = getenv("XDG_CONFIG_HOME");   // beside the prefs, as prefs.cpp places them

    if ((config != NULL) && (config[0] != '\0')) {
        snprintf(parent, sizeof(parent), "%s/G2Alike", config);
    } else {
        snprintf(parent, sizeof(parent), "%s/.config/G2Alike", home);
    }
    snprintf(out, outSize, "%s/Recovery", parent);
#elif defined (_WIN32)
    snprintf(parent, sizeof(parent), "%s\\G2Alike", home);
    snprintf(out, outSize, "%s\\Recovery", parent);
#else
    snprintf(parent, sizeof(parent), "%s/Library/Application Support/G2Alike", home);
    snprintf(out, outSize, "%s/Recovery", parent);
#endif

    // Both levels, ignoring "already there" — anything else is a real failure and the caller's
    // write will report it.
    if ((mkdir(parent, 0755) != 0) && (errno != EEXIST)) {
        LOG_ERROR("Could not create %s (errno %d)\n", parent, errno);
        return false;
    }

    if ((mkdir(out, 0755) != 0) && (errno != EEXIST)) {
        LOG_ERROR("Could not create %s (errno %d)\n", out, errno);
        return false;
    }
    return true;
}

// Keeps the newest RECOVERY_KEEP recovery files and deletes the rest. Called after writing, so a
// conflict's own files are always among the newest and can never be the ones pruned.
static void prune_recovery_folder(const char * folder) {
    struct dirent * entry                     = NULL;
    DIR *           dir                       = opendir(folder);

    if (dir == NULL) {
        return;
    }
    char            paths[64][FILE_PATH_SIZE] = {0};
    time_t          times[64]                 = {0};
    size_t          count                     = 0;

    while (((entry = readdir(dir)) != NULL) && (count < 64)) {
        const char * dot = strrchr(entry->d_name, '.');

        if (  (dot == NULL) || (strstr(entry->d_name, "(recovered ") == NULL)
           || ((strcmp(dot, ".pch2") != 0) && (strcmp(dot, ".pchx") != 0) && (strcmp(dot, ".prf2") != 0) && (strcmp(dot, ".prfx") != 0))) {
            continue;
        }
        struct stat  st;

        snprintf(paths[count], FILE_PATH_SIZE, "%s/%s", folder, entry->d_name);

        if (stat(paths[count], &st) == 0) {
            times[count] = st.st_mtime;
            count++;
        }
    }
    closedir(dir);

    if (count <= RECOVERY_KEEP) {
        return;
    }

    // Selection sort by mtime, oldest first, deleting until only RECOVERY_KEEP remain. count is
    // capped at 64 so the quadratic pass costs nothing worth optimising.
    for (size_t removed = 0; removed < (count - RECOVERY_KEEP); removed++) {
        size_t oldest = SIZE_MAX;

        for (size_t i = 0; i < count; i++) {
            if ((paths[i][0] != '\0') && ((oldest == SIZE_MAX) || (times[i] < times[oldest]))) {
                oldest = i;
            }
        }

        if (oldest == SIZE_MAX) {
            break;
        }
        LOG_DEBUG("Pruning old recovery file %s\n", paths[oldest]);
        remove(paths[oldest]);
        paths[oldest][0] = '\0';
    }
}

// notes §2 - "<name> (recovered A 2026-12-30 14.05.12).pch2": the time, so one conflict's file never replaces another's
static bool write_recovery_file(const char * folder, uint32_t slot) {
    bool         perf                     = (slot == MAX_SLOTS);
    const char * from                     = perf ? gGlobalSettings.perfName : gGlobalSettings.slot[slot].patchName;
    char         name[64]                 = {0};
    char         when[32]                 = {0};
    char         path[FILE_PATH_SIZE]     = {0};
    char         extended[FILE_PATH_SIZE] = {0};
    const char * target                   = NULL;
    time_t       now                      = time(NULL);
    struct tm *  local                    = localtime(&now);

    snprintf(name, sizeof(name), "%s", (from[0] != '\0') ? from : "Untitled");

    for (char * c = name; *c != '\0'; c++) {
        if (((unsigned char)*c < 0x20u) || (strchr("/\\:*?\"<>|", *c) != NULL)) {
            *c = '_';
        }
    }

    if (local != NULL) {
        strftime(when, sizeof(when), " %Y-%m-%d %H.%M.%S", local);
    }

    for (uint32_t n = 1; n < 1000; n++) {
        char again[16] = {0};

        if (n > 1) {
            snprintf(again, sizeof(again), " %u", (unsigned)n);
        }

        if (perf) {
            snprintf(path, sizeof(path), "%s/%s (recovered performance%s%s).prf2", folder, name, when, again);
            target = perf_save_path(path, extended, sizeof(extended));
        } else {
            snprintf(path, sizeof(path), "%s/%s (recovered %c%s%s).pch2", folder, name, (char)('A' + slot), when, again);
            target = patch_save_path(slot, path, extended, sizeof(extended));
        }

        if (access(target, F_OK) != 0) {
            break;
        }
    }

    if ((perf ? write_perf_to_file(target) : write_database_to_file(target, slot)) != EXIT_SUCCESS) {
        LOG_ERROR("Recovery write failed: %s\n", target);
        return false;
    }
    COPY_STRING(sRecoveryPath[slot], target);
    return true;
}

uint32_t device_sync_write_recovery_files(uint32_t slotMask, char * outLocation, size_t outLocationSize) {
    char     folder[FILE_PATH_SIZE] = {0};
    uint32_t written                = 0;

    if ((outLocation != NULL) && (outLocationSize > 0)) {
        outLocation[0] = '\0';
    }

    if (!recovery_folder(folder, sizeof(folder))) {
        return 0;
    }

    for (uint32_t slot = 0; slot <= MAX_SLOTS; slot++) {
        sRecoveryPath[slot][0] = '\0';

        if (((slotMask & (1u << slot)) != 0u) && write_recovery_file(folder, slot)) {
            written++;

            if (outLocation != NULL) {
                // One file: quote it exactly. More than one: the folder they share.
                snprintf(outLocation, outLocationSize, "%s", (written == 1) ? sRecoveryPath[slot] : folder);
            }
        }
    }

    prune_recovery_folder(folder);
    return written;
}

void device_sync_discard_recovery_files(uint32_t slotMask) {
    for (uint32_t slot = 0; slot <= MAX_SLOTS; slot++) {
        if (((slotMask & (1u << slot)) != 0u) && (sRecoveryPath[slot][0] != '\0')) {
            LOG_DEBUG("Save As made recovery file redundant, removing %s\n", sRecoveryPath[slot]);
            remove(sRecoveryPath[slot]);
            sRecoveryPath[slot][0] = '\0';
        }
    }
}

#ifdef __cplusplus
}
#endif
