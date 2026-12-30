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
// Notes: Docs/code-notes/menuActions.c.md - "// notes §k" refers there.

// File/Settings/Backup/Restore menu action bodies, split out of misc.mm so the only code left in
// that Objective-C++ file is what genuinely needs Cocoa (the native menu-bar bootstrap and
// sleep/wake notifications) — none of this needs Objective-C, so it lives in plain C instead.

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>

#include "nordSample.h"
#include "misc.h"
#include "programBanks.h"
#include "defs.h"
#include "types.h"
#include "utils.h"
#include "undo.h"
#include "globalVars.h"
#include "dataBase.h"
#include "graphics.h"
#include "mouseHandle.h"
#include "alertDialog.h"
#include "fileBrowser.h"
#include "bankBrowser.h"
#include "msgQueue.h"
#include "paramPages.h"
#include "paramOverview.h"
#include "virtualKeyboard.h"
#include "patchAdjuster.h"
#include "soundEngine.h"
#include "usbComms.h"

// notes §1
static uint32_t sPendingBackupBank        = 0;
static bool     sPendingBackupIsPerf      = false;

// notes §2
static uint32_t sPendingRestoreBank       = 0;
static bool     sPendingRestoreIsPerf     = false;
static uint32_t sPendingRestoreTargetBank = 0;

static void on_bank_backup_folder_chosen(const char * path) {
    if (path == NULL) {
        return;
    }
    tMessageContent msg = {0};

    msg.cmd                   = eMsgCmdBackupBank;
    msg.bankBackupData.bank   = sPendingBackupBank;
    msg.bankBackupData.isPerf = sPendingBackupIsPerf;
    strncpy(msg.bankBackupData.destFolder, path, sizeof(msg.bankBackupData.destFolder) - 1);
    msg_send(&gToUsbThread, &msg);
}

// notes §3
static void on_backup_bank_picked(bool confirmed, uint32_t bank1Indexed) {
    char title[64] = {0};

    if (!confirmed) {
        return;
    }
    sPendingBackupBank = bank1Indexed - 1;
    snprintf(title, sizeof(title), "Choose a Folder for %s Bank %u Backup",
             sPendingBackupIsPerf ? "Performance" : "Patch", bank1Indexed);
    open_file_browser_folder(on_bank_backup_folder_chosen, title);
}

static void on_synth_settings_backup_folder_chosen(const char * path) {
    if (path == NULL) {
        return;
    }
    tMessageContent msg = {0};

    msg.cmd = eMsgCmdBackupSynthSettings;
    strncpy(msg.settingsBackupData.destFolder, path, sizeof(msg.settingsBackupData.destFolder) - 1);
    msg_send(&gToUsbThread, &msg);
}

// Kicks off the find+parse of the latest backup file in the chosen folder — the actual confirm
// dialog and eMsgCmdApplySynthSettingsRestore send happen later in graphics.cpp's
// check_action_flags(), once the (fast, local-disk-only) peek result lands in gSynthRestorePeek*.
static void on_synth_settings_restore_folder_chosen(const char * path) {
    if (path == NULL) {
        return;
    }
    tMessageContent msg = {0};

    msg.cmd = eMsgCmdPeekSynthSettingsRestore;
    strncpy(msg.synthSettingsRestoreData.srcFolder, path, sizeof(msg.synthSettingsRestoreData.srcFolder) - 1);
    msg_send(&gToUsbThread, &msg);
}

static void on_everything_backup_folder_chosen(const char * path) {
    if (path == NULL) {
        return;
    }
    tMessageContent msg = {0};

    msg.cmd = eMsgCmdBackupEverything;
    strncpy(msg.settingsBackupData.destFolder, path, sizeof(msg.settingsBackupData.destFolder) - 1);
    msg_send(&gToUsbThread, &msg);
}

static void on_program_banks_folder_chosen(const char * path) {
    char message[256] = {0};

    if (path == NULL) {
        return;
    }
    program_banks_choose(path);

    if ((program_banks_files(false) + program_banks_files(true)) == 0u) {
        snprintf(message, sizeof(message), "No .pch2 or .prf2 files were found in that folder or the folders in it.");
    } else {
        snprintf(message, sizeof(message),
                 "Found %u patch%s in %u bank%s and %u performance%s in %u bank%s. A program change now loads one: a patch into the "
                 "selected slot, or in performance mode a performance. Bank Select (controller 32) picks the bank.",
                 program_banks_files(false), (program_banks_files(false) == 1u) ? "" : "es",
                 program_banks_count(false), (program_banks_count(false) == 1u) ? "" : "s",
                 program_banks_files(true), (program_banks_files(true) == 1u) ? "" : "s",
                 program_banks_count(true), (program_banks_count(true) == 1u) ? "" : "s");
    }
    show_alert("Program Change Folder", message);
}

void file_menu_program_banks(void) {
    open_file_browser_folder(on_program_banks_folder_chosen, "Choose the Folder Program Changes Load From");
}

static char sPendingEverythingFolder[FILE_PATH_SIZE];

static void on_everything_restore_counted(bool confirmed) {
    tMessageContent msg = {0};

    if (!confirmed) {
        return;
    }
    msg.cmd = eMsgCmdRestoreEverything;
    COPY_STRING(msg.synthSettingsRestoreData.srcFolder, sPendingEverythingFolder);
    msg_send(&gToUsbThread, &msg);
}

static void on_everything_restore_folder_chosen(const char * path) {
    char message[400] = {0};
    int  banks[2]     = {0, 0};
    int  files[2]     = {0, 0};
    int  erased       = 0;

    if (path == NULL) {
        return;
    }

    for (uint32_t perf = 0; perf < 2; perf++) {
        for (uint32_t bank = 0; bank < ((perf == 1) ? NUM_PERF_BANKS : NUM_PATCH_BANKS); bank++) {
            int count = bank_backup_count(path, perf == 1, bank);

            if (count >= 0) {
                banks[perf]++;
                files[perf] += count;
                erased      += (int)NUM_LOCATIONS_PER_BANK - count;
            }
        }
    }

    COPY_STRING(sPendingEverythingFolder, path);
    snprintf(message, sizeof(message),
             "This folder holds %d patch bank%s (%d patches) and %d performance bank%s (%d performances). Restoring writes those over the "
             "G2's banks of the same numbers and ERASES the other %d locations in them. Banks not in the folder are left alone. "
             "This cannot be undone.",
             banks[0], (banks[0] == 1) ? "" : "s", files[0], banks[1], (banks[1] == 1) ? "" : "s", files[1], erased);
    show_confirm("Restore Everything", message, "Restore", on_everything_restore_counted);
}

static void on_restore_everything_confirmed(bool confirmed) {
    if (!confirmed) {
        return;
    }
    open_file_browser_folder(on_everything_restore_folder_chosen, "Choose the Backup Folder to Restore Everything From");
}

static char sPendingRestoreFolder[FILE_PATH_SIZE];

static void on_bank_restore_counted(bool confirmed) {
    tMessageContent msg = {0};

    if (!confirmed) {
        return;
    }
    msg.cmd                        = eMsgCmdRestoreBank;
    msg.bankRestoreData.sourceBank = sPendingRestoreBank;
    msg.bankRestoreData.destBank   = sPendingRestoreTargetBank;
    msg.bankRestoreData.isPerf     = sPendingRestoreIsPerf;
    COPY_STRING(msg.bankRestoreData.srcFolder, sPendingRestoreFolder);
    msg_send(&gToUsbThread, &msg);
}

// usbComms.c notes §38 - what this backup does to the bank, counted from its own list
static void on_bank_restore_folder_chosen(const char * path) {
    char message[320] = {0};
    int  count        = 0;

    if (path == NULL) {
        return;
    }
    count = bank_backup_count(path, sPendingRestoreIsPerf, sPendingRestoreBank);

    if (count < 0) {
        snprintf(message, sizeof(message), "There is no complete backup of %s Bank %u in that folder. Nothing was written or erased.",
                 sPendingRestoreIsPerf ? "Performance" : "Patch", sPendingRestoreBank + 1);
        show_alert("Restore", message);
        return;
    }
    COPY_STRING(sPendingRestoreFolder, path);
    snprintf(message, sizeof(message),
             "This backup holds %d %s%s. Restoring it writes %s to %s Bank %u and ERASES the other %d location%s of that bank. "
             "This cannot be undone.",
             count, sPendingRestoreIsPerf ? "performance" : "patch", (count == 1) ? "" : (sPendingRestoreIsPerf ? "s" : "es"),
             (count == 1) ? "it" : "them", sPendingRestoreIsPerf ? "Performance" : "Patch", sPendingRestoreTargetBank + 1,
             (int)NUM_LOCATIONS_PER_BANK - count, ((int)NUM_LOCATIONS_PER_BANK - count == 1) ? "" : "s");
    show_confirm("Restore", message, "Restore", on_bank_restore_counted);
}

static void on_bank_restore_confirmed(bool confirmed, uint32_t targetBank1Indexed) {
    char title[80] = {0};

    if (!confirmed) {
        return;
    }
    sPendingRestoreTargetBank = targetBank1Indexed - 1;
    snprintf(title, sizeof(title), "Choose the Backup Folder to Restore %s Bank %u From",
             sPendingRestoreIsPerf ? "Performance" : "Patch", sPendingRestoreBank + 1);
    open_file_browser_folder(on_bank_restore_folder_chosen, title);
}

// notes §4
static void on_restore_source_bank_picked(bool confirmed, uint32_t bank1Indexed) {
    char message[320] = {0};

    if (!confirmed) {
        return;
    }
    sPendingRestoreBank = bank1Indexed - 1;
    snprintf(message, sizeof(message),
             "This reads %s Bank %u's backup and writes it to the target bank chosen below on the G2. "
             "Any location not present in that backup will be erased there. This cannot be undone.",
             sPendingRestoreIsPerf ? "Performance" : "Patch", bank1Indexed);
    show_bank_confirm(sPendingRestoreIsPerf ? "Restore Performance Bank" : "Restore Patch Bank",
                      message, "Restore...", "Restore to Bank:", bank1Indexed,
                      sPendingRestoreIsPerf ? NUM_PERF_BANKS : NUM_PATCH_BANKS,
                      on_bank_restore_confirmed);
}

// notes §5
static bool sPendingStoreIsPerf  = false;

// notes §6
static void on_store_bank_location_chosen(bool confirmed, uint32_t bank1Indexed, uint32_t location1Indexed) {
    tMessageContent msg = {0};

    if (!confirmed) {
        return;
    }
    msg.cmd                           = eMsgCmdPeekBankLocation;
    msg.bankLocationPerfData.bank     = bank1Indexed - 1;
    msg.bankLocationPerfData.location = location1Indexed - 1;
    msg.bankLocationPerfData.isPerf   = sPendingStoreIsPerf;
    msg_send(&gToUsbThread, &msg);
}

// notes §7
static bool sPendingDeleteIsPerf = false;

// Same "kick off the peek, let graphics.cpp take it from there" shape as
// on_store_bank_location_chosen above.
static void on_delete_bank_location_chosen(bool confirmed, uint32_t bank1Indexed, uint32_t location1Indexed) {
    tMessageContent msg = {0};

    if (!confirmed) {
        return;
    }
    msg.cmd                           = eMsgCmdPeekDeleteTarget;
    msg.bankLocationPerfData.bank     = bank1Indexed - 1;
    msg.bankLocationPerfData.location = location1Indexed - 1;
    msg.bankLocationPerfData.isPerf   = sPendingDeleteIsPerf;
    msg_send(&gToUsbThread, &msg);
}

// Domain for the pending Load flow, set by file_menu_load_patch_location()/
// file_menu_load_perf_location() right before opening the bank/location dialog — same stash
// pattern as sPendingDeleteIsPerf above.
static bool sPendingLoadIsPerf   = false;

// Same "kick off the peek, let graphics.cpp take it from there" shape as
// on_store_bank_location_chosen/on_delete_bank_location_chosen above.
static void on_load_bank_location_chosen(bool confirmed, uint32_t bank1Indexed, uint32_t location1Indexed) {
    tMessageContent msg = {0};

    if (!confirmed) {
        return;
    }
    msg.cmd                           = eMsgCmdPeekLoadTarget;
    msg.bankLocationPerfData.bank     = bank1Indexed - 1;
    msg.bankLocationPerfData.location = location1Indexed - 1;
    msg.bankLocationPerfData.isPerf   = sPendingLoadIsPerf;
    msg_send(&gToUsbThread, &msg);
}

// notes §8
static void build_bank_browser_items(bool isPerf, bool populatedOnly,
                                     tBankBrowserItem ** outItems, char(**outNames)[CLAVIA_NAME_SIZE + 1], uint32_t * outCount) {
    uint32_t           numBanks = isPerf ? NUM_PERF_BANKS : NUM_PATCH_BANKS;
    uint32_t           count    = 0;
    uint32_t           i        = 0;
    tBankBrowserItem * items    = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;

    for (uint32_t bank = 0; bank < numBanks; bank++) {
        for (uint32_t location = 0; location < NUM_LOCATIONS_PER_BANK; location++) {
            bool populated = isPerf ? gPerfNameTable[bank][location].populated : gPatchNameTable[bank][location].populated;

            if (!populatedOnly || populated) {
                count++;
            }
        }
    }

    items                              = (tBankBrowserItem *)malloc(count * sizeof(tBankBrowserItem));
    names                              = (char(*)[CLAVIA_NAME_SIZE + 1])malloc(count * sizeof(*names));

    for (uint32_t bank = 0; (bank < numBanks) && (i < count); bank++) {
        for (uint32_t location = 0; (location < NUM_LOCATIONS_PER_BANK) && (i < count); location++) {
            bool populated = isPerf ? gPerfNameTable[bank][location].populated : gPatchNameTable[bank][location].populated;

            if (!populatedOnly || populated) {
                // notes §9
                if (populated) {
                    COPY_STRING(names[i], isPerf ? gPerfNameTable[bank][location].name : gPatchNameTable[bank][location].name);
                } else {
                    COPY_STRING(names[i], "(empty)");
                }
                items[i].name             = names[i];
                items[i].category         = populated ? (isPerf ? gPerfNameTable[bank][location].category : gPatchNameTable[bank][location].category) : 0;
                items[i].bank1Indexed     = bank + 1;
                items[i].location1Indexed = location + 1;
                i++;
            }
        }
    }

    *outItems = items;
    *outNames = names;
    *outCount = count;
}

// Defer the actual browser open to the render loop (it must not open mid-menu-callback) by posting
// onto the GUI-thread work queue — the drain in check_action_flags() opens it. wake_glfw() nudges the
// loop to drain promptly.
void file_menu_open_patch(void) {
    tMessageContent msg = {0};

    msg.cmd = eRspShowOpenRead;
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

// File > Open Recent — the path is already known, so no browser, but the same deferral: opening a
// patch from inside a menu callback would run the load while the menu that raised it is still on
// screen.
void file_menu_open_path(const char * path) {
    tMessageContent msg = {0};

    if ((path == NULL) || (path[0] == '\0')) {
        return;
    }
    msg.cmd = eRspOpenPath;
    COPY_STRING(msg.patchFileData.filePath, path);
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

// .pch2 and .pchx, or .prf2 and .prfx
static bool file_name_is_kind(const char * name, bool isPerf) {
    size_t       length = strlen(name);
    const char * ending = (length > 5u) ? (name + length - 5u) : "";

    return (name[0] != '.') && ((strcasecmp(ending, isPerf ? ".prf2" : ".pch2") == 0) || (strcasecmp(ending, isPerf ? ".prfx" : ".pchx") == 0));
}

bool file_menu_next_file(const char * from, bool isPerf, int32_t direction, bool wrap, char * next) {
    char            folder[FILE_PATH_SIZE] = {0};
    char            name[FILE_PATH_SIZE]   = {0};
    char            best[FILE_PATH_SIZE]   = {0};
    char            first[FILE_PATH_SIZE]  = {0};   // the far end, for going round
    char *          at                     = NULL;
    DIR *           dir                    = NULL;
    struct dirent * entry                  = NULL;

    COPY_STRING(folder, from);
    at  = strrchr(folder, '/');
    at  = (at == NULL) ? strrchr(folder, '\\') : at;

    if (at == NULL) {
        return false;
    }
    COPY_STRING(name, at + 1);
    *at = '\0';
    dir = opendir(folder);

    if (dir == NULL) {
        return false;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (file_name_is_kind(entry->d_name, isPerf) == false) {
            continue;
        }

        if (((strcasecmp(entry->d_name, name) * direction) > 0) && ((best[0] == '\0') || ((strcasecmp(entry->d_name, best) * direction) < 0))) {
            COPY_STRING(best, entry->d_name);
        }

        if ((first[0] == '\0') || ((strcasecmp(entry->d_name, first) * direction) < 0)) {
            COPY_STRING(first, entry->d_name);
        }
    }
    closedir(dir);

    if ((best[0] == '\0') && wrap && (strcasecmp(first, name) != 0)) {
        COPY_STRING(best, first);
    }
    return (best[0] != '\0') && (snprintf(next, FILE_PATH_SIZE, "%s/%s", folder, best) < FILE_PATH_SIZE);
}

// The bank location the current patch or performance stands at: where it was loaded from, else the one with its name
static bool step_bank_position(bool isPerf, uint32_t * position) {
    uint32_t bank                       = 0;
    uint32_t location                   = 0;
    uint32_t count                      = (isPerf ? NUM_PERF_BANKS : NUM_PATCH_BANKS) * NUM_LOCATIONS_PER_BANK;
    char     name[CLAVIA_NAME_SIZE + 1] = {0};

    if (file_menu_bank_origin(isPerf, &bank, &location)) {
        *position = (bank * NUM_LOCATIONS_PER_BANK) + location;
        return *position < count;
    }

    if (isPerf) {
        COPY_STRING(name, gGlobalSettings.perfName);
    } else {
        COPY_STRING(name, gGlobalSettings.slot[(uint32_t)gSlot % MAX_SLOTS].patchName);
    }

    for (uint32_t i = 0; (name[0] != '\0') && (i < count); i++) {
        const tNameTableEntry * entry = isPerf ? &gPerfNameTable[0][0] + i : &gPatchNameTable[0][0] + i;

        if (entry->populated && (strcmp(entry->name, name) == 0)) {
            *position = i;
            return true;
        }
    }

    return false;
}

#define STEP_ARRIVE_MS    (1500.0)   // how long a click waits for the load before it to come in

// False when the G2 has no other filled location to go to
static bool step_bank(bool isPerf, uint32_t position, int32_t direction) {
    static double   asked  = 0.0;
    static int32_t  target = BANK_ORIGIN_NONE;
    uint32_t        count  = (isPerf ? NUM_PERF_BANKS : NUM_PATCH_BANKS) * NUM_LOCATIONS_PER_BANK;
    uint32_t        next   = position;

    if (((get_time_ms() - asked) < STEP_ARRIVE_MS) && (gBankOrigin[isPerf ? BANK_ORIGIN_PERF : (uint32_t)gSlot] != target)) {
        return true;
    }

    do {
        next = (next + count + (uint32_t)direction) % count;
    } while ((next != position) && !(isPerf ? &gPerfNameTable[0][0] : &gPatchNameTable[0][0])[next].populated);

    if (next == position) {
        return false;
    }
    tMessageContent msg    = {0};

    if (!isPerf) {
        undo_expect_bank_load((uint32_t)gSlot);
    }
    msg.cmd                           = eMsgCmdLoadPatch;
    msg.bankLocationPerfData.bank     = next / NUM_LOCATIONS_PER_BANK;
    msg.bankLocationPerfData.location = next % NUM_LOCATIONS_PER_BANK;
    msg.bankLocationPerfData.isPerf   = isPerf;
    msg_send(&gToUsbThread, &msg);
    target                            = BANK_ORIGIN(msg.bankLocationPerfData.bank, msg.bankLocationPerfData.location);
    asked                             = get_time_ms();
    return true;
}

// notes §17
void file_menu_step(int32_t direction) {
    bool         isPerf               = (gGlobalSettings.perfMode == 1);
    const char * from                 = file_menu_saved_path(isPerf);
    uint32_t     position             = 0;
    char         next[FILE_PATH_SIZE] = {0};

    if (gDeviceOpInProgress > 0) {
        return;    // the one before is still going in
    }

    if ((from == NULL) && device_ready()) {
        if (step_bank_position(isPerf, &position) == false) {    // from none, Next is the first and Prev the last
            position = (direction > 0) ? (((isPerf ? NUM_PERF_BANKS : NUM_PATCH_BANKS) * NUM_LOCATIONS_PER_BANK) - 1u) : 0u;
        }

        if (step_bank(isPerf, position, direction)) {
            return;
        }
    }

    for (uint32_t i = 0; (from == NULL) && (i < recent_files_count()); i++) {
        from = file_name_is_kind(recent_files_path(i), isPerf) ? recent_files_path(i) : NULL;
    }

    if (from == NULL) {
        file_menu_open_patch();
    } else if (file_menu_next_file(from, isPerf, direction, true, next)) {
        file_menu_open_path(next);
    }
}

// notes §14 - which of the two a save in flight is writing. Set as the message is posted and read by
// graphics.c when the browser comes back, since the answer has to survive the trip through the queue.
static bool sSaveAsPerf;

bool file_menu_save_is_perf(void) {
    return sSaveAsPerf;
}

void file_menu_save_patch(bool asPerf) {
    tMessageContent msg = {0};

    sSaveAsPerf = asPerf;
    msg.cmd     = eRspShowOpenWrite;
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

// File > Save — overwrite the file this patch/perf was last opened from or saved to. Offered by
// the menu only when file_menu_have_saved_path() says there is one.
void file_menu_save_patch_to_current_path(bool asPerf) {
    tMessageContent msg = {0};

    sSaveAsPerf = asPerf;
    msg.cmd     = eRspSaveToCurrentPath;
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

// The file Save would write to, or NULL - see file_menu_have_saved_path().
const char * file_menu_saved_path(bool isPerf) {
    if (!file_menu_have_saved_path(isPerf)) {
        return NULL;
    }
    return isPerf ? gSavedPerfPath : gSavedPatchPath[(uint32_t)gSlot];
}

// Only while the G2 has not since put something else there - a bank load, its own panel, a Store.
bool file_menu_have_saved_path(bool isPerf) {
    uint32_t     index = isPerf ? BANK_ORIGIN_PERF : (uint32_t)gSlot;
    const char * path  = isPerf ? gSavedPerfPath : gSavedPatchPath[index];

    return (path[0] != '\0') && (gSavedPathSerial[index] == gPatchSourceSerial[index]);
}

void file_menu_new_patch(void) {
    // notes §10
    tMessageContent messageContent = {0};

    // notes §11
    undo_begin_patch_edit((uint32_t)gSlot);

    if (!device_ready()) {
        init_patch(gSlot);
        undo_commit_patch_edit();
        notify_full_patch_change();
        synthlib_request_redraw();
        wake_glfw();
        return;
    }
    messageContent.cmd                = eMsgCmdNewPatch;
    messageContent.patchFileData.slot = gSlot;
    msg_send(&gToUsbThread, &messageContent);
    device_op_begin("New Patch...");

    wake_glfw();
}

// Where the current patch (or, in performance mode, the performance) was loaded from, if a bank.
bool file_menu_bank_origin(bool isPerf, uint32_t * bank, uint32_t * location) {
    int32_t origin = gBankOrigin[isPerf ? BANK_ORIGIN_PERF : (uint32_t)gSlot];

    if (origin == BANK_ORIGIN_NONE) {
        return false;
    }
    *bank     = BANK_ORIGIN_BANK(origin);
    *location = BANK_ORIGIN_LOCATION(origin);
    return true;
}

// Store back to where it came from: the same peek-and-confirm as Store to Bank, with the location
// already chosen, so what is there now is still shown before anything is written.
void file_menu_store_back_to_bank(bool isPerf) {
    uint32_t bank     = 0;
    uint32_t location = 0;

    if (!device_ready() || !file_menu_bank_origin(isPerf, &bank, &location)) {
        return;
    }
    sPendingStoreIsPerf = isPerf;
    on_store_bank_location_chosen(true, bank + 1, location + 1);
}

void file_menu_store_to_bank(bool isPerf) {
    const char *       typeName     = isPerf ? "performance" : "patch";
    char               message[320] = {0};
    tBankBrowserItem * items        = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;
    uint32_t           count        = 0;

    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before storing to a bank.");
        return;
    }
    sPendingStoreIsPerf                = isPerf;
    snprintf(message, sizeof(message),
             "Choose the bank and location to store the current edit buffer %s to. "
             "You'll be shown what's currently there before anything is written.", typeName);
    build_bank_browser_items(isPerf, false, &items, &names, &count);
    open_bank_browser(isPerf ? "Store Performance to Bank" : "Store Patch to Bank", message, "Next...",
                      items, count, patchTypeStrMap, patchTypeUserMax, on_store_bank_location_chosen);
    free(items);
    free(names);
}

void file_menu_delete_patch_location(void) {
    tBankBrowserItem * items = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;
    uint32_t           count = 0;

    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before deleting a patch.");
        return;
    }
    sPendingDeleteIsPerf               = false;
    build_bank_browser_items(false, true, &items, &names, &count);
    open_bank_browser("Delete Patch",
                      "Choose the patch to delete. "
                      "You'll be shown its name again before anything is erased.",
                      "Next...", items, count, patchTypeStrMap, patchTypeUserMax, on_delete_bank_location_chosen);
    free(items);
    free(names);
}

void file_menu_delete_perf_location(void) {
    tBankBrowserItem * items = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;
    uint32_t           count = 0;

    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before deleting a performance.");
        return;
    }
    sPendingDeleteIsPerf               = true;
    build_bank_browser_items(true, true, &items, &names, &count);
    open_bank_browser("Delete Performance",
                      "Choose the performance to delete. "
                      "You'll be shown its name again before anything is erased.",
                      "Next...", items, count, patchTypeStrMap, patchTypeUserMax, on_delete_bank_location_chosen);
    free(items);
    free(names);
}

void file_menu_load_patch_location(void) {
    tBankBrowserItem * items = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;
    uint32_t           count = 0;

    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before loading a patch.");
        return;
    }
    sPendingLoadIsPerf                 = false;
    build_bank_browser_items(false, true, &items, &names, &count);
    open_bank_browser("Load Patch",
                      "Choose the patch to load into the current edit buffer. "
                      "You'll be shown its name again before anything is replaced.",
                      "Next...", items, count, patchTypeStrMap, patchTypeUserMax, on_load_bank_location_chosen);
    free(items);
    free(names);
}

void file_menu_load_perf_location(void) {
    tBankBrowserItem * items = NULL;

    char(*names)[CLAVIA_NAME_SIZE + 1] = NULL;
    uint32_t           count = 0;

    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before loading a performance.");
        return;
    }
    sPendingLoadIsPerf                 = true;
    build_bank_browser_items(true, true, &items, &names, &count);
    open_bank_browser("Load Performance",
                      "Choose the performance to load into the current edit buffer. "
                      "You'll be shown its name again before anything is replaced.",
                      "Next...", items, count, patchTypeStrMap, patchTypeUserMax, on_load_bank_location_chosen);
    free(items);
    free(names);
}

void settings_menu_open_synth(void) {
    uint32_t slot = gSlot;

    gPatchSettingsEdit.active = true;
    gPatchSettingsEdit.slot   = slot;
    wake_glfw();
}

void settings_menu_open_patch(void) {
    uint32_t slot = gSlot;

    gPatchParamsEdit.active = true;
    gPatchParamsEdit.slot   = slot;
    wake_glfw();
}

void settings_menu_open_param_pages(void) {
    open_param_pages_panel(gSlot);
    wake_glfw();
}

void settings_menu_open_param_overview(void) {
    open_param_overview_panel(gSlot);
    wake_glfw();
}

void settings_menu_open_virtual_keyboard(void) {
    open_virtual_keyboard_panel();
    wake_glfw();
}

void settings_menu_open_patch_adjuster(void) {
    open_patch_adjuster_panel(gSlot);
    wake_glfw();
}

void settings_menu_open_perf(void) {
    gPerfSettingsEdit.active = true;
    wake_glfw();
}

void settings_menu_open_notes(void) {
    uint32_t slot = gSlot;

    gPatchNotesEdit.active    = true;
    gPatchNotesEdit.slot      = slot;
    gPatchNotesEdit.cursorPos = gPatchNotesSize[slot];
    memset(gPatchNotesEdit.buffer, 0, sizeof(gPatchNotesEdit.buffer));
    memcpy(gPatchNotesEdit.buffer, gPatchNotes[slot], gPatchNotesSize[slot]);
    memset(gPatchNotesEdit.original, 0, sizeof(gPatchNotesEdit.original));
    memcpy(gPatchNotesEdit.original, gPatchNotes[slot], gPatchNotesSize[slot]);
    wake_glfw();
}

void backup_menu_patch_bank(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before backing up a bank.");
        return;
    }
    sPendingBackupIsPerf = false;
    show_bank_confirm("Backup Patch Bank", "Choose which patch bank to back up.", "Backup...",
                      "Bank to Back Up:", sPendingBackupBank + 1, NUM_PATCH_BANKS,
                      on_backup_bank_picked);
}

void backup_menu_perf_bank(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before backing up a performance bank.");
        return;
    }
    sPendingBackupIsPerf = true;
    show_bank_confirm("Backup Performance Bank", "Choose which performance bank to back up.", "Backup...",
                      "Bank to Back Up:", sPendingBackupBank + 1, NUM_PERF_BANKS,
                      on_backup_bank_picked);
}

void backup_menu_synth_settings(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before backing up synth settings.");
        return;
    }
    open_file_browser_folder(on_synth_settings_backup_folder_chosen, "Choose a Folder for Synth Settings Backup");
}

void backup_menu_everything(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before backing up everything.");
        return;
    }
    open_file_browser_folder(on_everything_backup_folder_chosen, "Choose a Folder for Backup Everything");
}

void restore_menu_patch_bank(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before restoring a bank.");
        return;
    }
    sPendingRestoreIsPerf = false;
    show_bank_confirm("Restore Patch Bank", "Choose which patch bank's backup to restore.", "Next...",
                      "Restore from Bank:", sPendingRestoreBank + 1, NUM_PATCH_BANKS,
                      on_restore_source_bank_picked);
}

void restore_menu_perf_bank(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before restoring a performance bank.");
        return;
    }
    sPendingRestoreIsPerf = true;
    show_bank_confirm("Restore Performance Bank", "Choose which performance bank's backup to restore.", "Next...",
                      "Restore from Bank:", sPendingRestoreBank + 1, NUM_PERF_BANKS,
                      on_restore_source_bank_picked);
}

void restore_menu_synth_settings(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before restoring synth settings.");
        return;
    }
    open_file_browser_folder(on_synth_settings_restore_folder_chosen, "Choose the Backup Folder to Restore Synth Settings From");
}

void restore_menu_everything(void) {
    if (!device_ready()) {
        show_alert("G2 Not Connected", "Connect the G2 and wait for it to come online before restoring everything.");
        return;
    }
    show_confirm("Restore Everything",
                 "This restores every Patch Bank, Performance Bank, and Synth Settings backup found in a folder you choose next, "
                 "overwriting the G2's current contents to match. Any bank with no manifest file in that folder is left untouched "
                 "rather than erased. This cannot be undone.",
                 "Next...", on_restore_everything_confirmed);
}

// notes §15 - which Sampler the browser is choosing for, kept across the trip through the GUI queue
static tModuleKey sSampleTarget;

static void sampler_chosen(const char * path) {
    file_browser_folder(eBrowserPatches);

    if (path == NULL) {
        return;     // cancelled
    }
    tModule * module = get_module(sSampleTarget);

    if ((module == NULL) || (module->type != moduleTypeSampler)) {
        return;     // deleted, or the index reused, while the browser was open
    }

    // notes §15 - read it now, so a file the Sampler cannot play is refused here rather than left silent
    if (nord_sample_get(path, 0) == NULL) {
        show_alert("Choose Sample", "That file could not be read as a sample file - a Nord .nsmp or .nsmp4, or an E-mu Emulator X bank (.exb, with its SamplePool folder beside it). The Sampler keeps the file it had.");
        return;
    }
    undo_begin_patch_edit(sSampleTarget.slot);

    if (!sampler_file_set(sSampleTarget, path)) {
        show_alert("Choose Sample", "Too many Samplers have files - the limit is 32.");
        return;
    }
    undo_commit_patch_edit();
    database_read_lock();    // g2Plugin.c notes §16
    sound_engine_update_from_patch();
    database_read_unlock();
    synthlib_request_redraw();
}

// notes §15 - a bank's preset, from the Sampler's Preset menu; read now, so the face shows a failure at once
void sampler_preset_choose(tModuleKey key, uint32_t preset) {
    tModule * module = get_module(key);

    if ((module == NULL) || (module->type != moduleTypeSampler)) {
        return;
    }
    undo_begin_patch_edit(key.slot);
    sampler_preset_set(key, preset);
    undo_commit_patch_edit();
    (void)nord_sample_get(sampler_file(key), preset);
    database_read_lock();    // g2Plugin.c notes §16
    sound_engine_update_from_patch();
    database_read_unlock();
    synthlib_request_redraw();
}

void sampler_choose_begin(tModuleKey key) {
    tMessageContent msg = {0};

    sSampleTarget = key;
    msg.cmd       = eRspShowOpenSample;
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

void sampler_choose_open(void) {
    file_browser_folder(eBrowserSamples);
    open_file_browser_read(sampler_chosen);
}
