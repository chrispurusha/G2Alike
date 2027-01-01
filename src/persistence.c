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
// Notes: Docs/code-notes/persistence.c.md - "// notes §k" refers there.

// Window/zoom/dial-mode/last-browsed-folder settings persistence — goes through SynthLib's
// prefs.h (a plain "key=value" text file under a per-OS standard config directory) instead of
// NSUserDefaults, so none of this needs Objective-C/Cocoa any more.

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "misc.h"
#include "soundEngine.h"
#include "tooltip.h"
#include "programBanks.h"
#include "defs.h"
#include "types.h"
#include "globalVars.h"
#include "graphics.h"
#include "utilsGraphics.h"
#include "fileBrowser.h"
#include "prefs.h"
#include "synthlibPersistence.h"

// notes §1
static char     sRecent[RECENT_FILES_MAX][FILE_PATH_SIZE];
static uint32_t sRecentCount;

static void recent_files_save(void) {
    char key[32] = {0};

    for (uint32_t i = 0; i < RECENT_FILES_MAX; i++) {
        snprintf(key, sizeof(key), "recentFile%u", i);
        // The empty string for slots past the end, so a list that SHRANK (cleared, or an entry
        // dropped) does not leave older longer entries behind to be read back on the next run.
        prefs_set_string(key, (i < sRecentCount) ? sRecent[i] : "");
    }
}

void recent_files_load(void) {
    char key[32] = {0};

    sRecentCount = 0;

    for (uint32_t i = 0; i < RECENT_FILES_MAX; i++) {
        snprintf(key, sizeof(key), "recentFile%u", i);
        const char * path = prefs_get_string(key, NULL);

        if ((path == NULL) || (path[0] == '\0')) {
            continue;
        }
        COPY_STRING(sRecent[sRecentCount], path);
        sRecentCount++;
    }
}

// Newly opened goes to the front. An entry already in the list MOVES rather than duplicating, which
// is what makes the list read as "what I have been working on" instead of a raw open log.
void recent_files_add(const char * path) {
    uint32_t existing = RECENT_FILES_MAX;

    if ((path == NULL) || (path[0] == '\0')) {
        return;
    }

    for (uint32_t i = 0; i < sRecentCount; i++) {
        if (strcmp(sRecent[i], path) == 0) {
            existing = i;
            break;
        }
    }

    if (existing == 0) {
        return;                                  // already at the front: nothing to do, nothing to write
    }

    if (existing < sRecentCount) {
        for (uint32_t i = existing; i > 0; i--) {
            COPY_STRING(sRecent[i], sRecent[i - 1]);
        }
    } else {
        if (sRecentCount < RECENT_FILES_MAX) {
            sRecentCount++;
        }

        for (uint32_t i = sRecentCount - 1; i > 0; i--) {
            COPY_STRING(sRecent[i], sRecent[i - 1]);
        }
    }
    COPY_STRING(sRecent[0], path);
    recent_files_save();
}

uint32_t recent_files_count(void) {
    return sRecentCount;
}

const char * recent_files_path(uint32_t index) {
    return (index < sRecentCount) ? sRecent[index] : NULL;
}

// Just the filename, for the menu label. Returns a pointer INTO the stored path, so it stays valid
// exactly as long as the entry does — which is longer than the menu is open.
const char * recent_files_display_name(uint32_t index) {
    const char * path  = recent_files_path(index);

    if (path == NULL) {
        return NULL;
    }
    const char * slash = strrchr(path, '/');

    return (slash != NULL) ? (slash + 1) : path;
}

void recent_files_clear(void) {
    sRecentCount = 0;
    memset(sRecent, 0, sizeof(sRecent));
    recent_files_save();
}

// Each canvas area's own - splitView.c notes §14
static const char *const kZoomPref[] = {"zoomFactor", "zoomFactorFx"};

void save_zoom_factors(void) {
    uint32_t prev = module_pane();

    for (uint32_t pane = 0; pane < 2; pane++) {
        set_module_pane(pane);
        prefs_set_double(kZoomPref[pane], get_zoom_factor());
    }

    set_module_pane(prev);
}

// The last folder browsed lives in the APPLICATION's settings file, for the plug-in too, so either
// opens where the other left off. The wheel speeds do the same.
#define G2ALIKE_PREFS_APP_NAME     "G2Alike"
#define PREF_WHEEL_SCROLL_SPEED    "wheelScrollSpeed"
#define PREF_WHEEL_ZOOM_SPEED      "wheelZoomSpeed"
#define PREF_KNOB_STYLE            "knobStyle"
#define PREF_TOOLTIPS              "tooltips"
#define PREF_VOICE_LIMIT           "maxVoices"

// Read once and cached: the wheel asks on every notch
static uint32_t wheel_speed(const char * key, uint32_t * cache) {
    if (*cache == 0u) {
        const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, key, NULL);
        long         level = (saved != NULL) ? strtol(saved, NULL, 10) : (long)WHEEL_SPEED_LEVELS;

        *cache = ((level < 1) || (level > (long)WHEEL_SPEED_LEVELS)) ? WHEEL_SPEED_LEVELS : (uint32_t)level;
    }
    return *cache;
}

static void save_wheel_speed(const char * key, uint32_t * cache, uint32_t level) {
    char text[8] = {0};

    *cache = ((level < 1u) || (level > WHEEL_SPEED_LEVELS)) ? WHEEL_SPEED_LEVELS : level;
    snprintf(text, sizeof(text), "%u", *cache);
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, key, text);
}

static uint32_t sWheelScrollSpeed;
static uint32_t sWheelZoomSpeed;

uint32_t wheel_scroll_speed(void) {
    return wheel_speed(PREF_WHEEL_SCROLL_SPEED, &sWheelScrollSpeed);
}

uint32_t wheel_zoom_speed(void) {
    return wheel_speed(PREF_WHEEL_ZOOM_SPEED, &sWheelZoomSpeed);
}

void save_wheel_scroll_speed(uint32_t level) {
    save_wheel_speed(PREF_WHEEL_SCROLL_SPEED, &sWheelScrollSpeed, level);
}

void save_wheel_zoom_speed(uint32_t level) {
    save_wheel_speed(PREF_WHEEL_ZOOM_SPEED, &sWheelZoomSpeed, level);
}

void save_look(tDialLook look) {
    char text[8];

    snprintf(text, sizeof(text), "%d", (int)look);
    set_dial_look(look);
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, PREF_KNOB_STYLE, text);
}

static void load_knob_style(void) {
    const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_KNOB_STYLE, NULL);

    set_widget_text_centred(true);
    set_dial_look((saved != NULL) ? dial_look_from_saved(strtol(saved, NULL, 10)) : eDialLookShaded);
}

// notes §3
void save_tooltips(bool on) {
    tooltip_turn(on);
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, PREF_TOOLTIPS, on ? "1" : "0");
}

static void load_tooltips(void) {
    const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_TOOLTIPS, NULL);

    tooltip_turn((saved == NULL) || (strtol(saved, NULL, 10) != 0));
}

// notes §3a
void save_voice_limit(uint32_t voices) {
    char text[8];

    snprintf(text, sizeof(text), "%u", (unsigned)voices);
    sound_engine_set_voice_limit(voices);
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, PREF_VOICE_LIMIT, text);
}

static void load_voice_limit(void) {
    const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_VOICE_LIMIT, NULL);

    sound_engine_set_voice_limit((saved != NULL) ? (uint32_t)strtoul(saved, NULL, 10) : 0u);
}
#define PREF_BROWSER_DIRECTORY    "fileBrowserLastDirectory"

// The sample browser keeps its own folder, so choosing a sample does not move where patches open. Until
// one has been chosen it starts in Nord Sound Manager's sample folder, where Nord sample files collect.
#define PREF_SAMPLE_DIRECTORY    "sampleBrowserLastDirectory"

// Blocks (blockFile.c) keep theirs too; it starts where patches open.
#define PREF_BLOCK_DIRECTORY     "blockBrowserLastDirectory"

// The folder the blocks panel lists (blockLibrary.c notes §1). Empty until one is chosen, or a block is first saved.
#define PREF_BLOCKS_FOLDER       "blocksFolder"

static tBrowserFolder sFolder;

const char * blocks_folder(void) {
    static char folder[FILE_PATH_SIZE] = {0};

    COPY_STRING(folder, prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_BLOCKS_FOLDER, ""));
    return folder;
}

void save_blocks_folder(const char * path) {
    char   folder[FILE_PATH_SIZE] = {0};
    size_t length                 = 0;

    COPY_STRING(folder, path);
    length = strlen(folder);

    while ((length > 1u) && (folder[length - 1u] == '/')) {
        folder[--length] = '\0';
    }
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, PREF_BLOCKS_FOLDER, folder);
}

#define PREF_PROGRAM_BANKS_FOLDER    "programBanksFolder"

// Kept for the MIDI thread, which must not read the prefs file
static char sProgramBanksFolder[FILE_PATH_SIZE];

const char * program_banks_folder(void) {
    return sProgramBanksFolder;
}

void load_program_banks_folder(void) {
    COPY_STRING(sProgramBanksFolder, prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_PROGRAM_BANKS_FOLDER, ""));
    program_banks_read();
}

void save_program_banks_folder(const char * path) {
    char folder[FILE_PATH_SIZE] = {0};

    COPY_STRING(folder, path);
    COPY_STRING(sProgramBanksFolder, folder);
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, PREF_PROGRAM_BANKS_FOLDER, folder);
}

void blocks_folder_from_file(const char * path) {
    char   folder[FILE_PATH_SIZE] = {0};
    char * slash                  = NULL;

    COPY_STRING(folder, path);
    slash = strrchr(folder, '/');

    if ((blocks_folder()[0] == '\0') && (slash != NULL) && (slash != folder)) {
        *slash = '\0';
        save_blocks_folder(folder);
    }
}

void save_file_browser_directory(const char * path) {
    if (path == NULL) {
        return;
    }
    prefs_set_string_in(G2ALIKE_PREFS_APP_NAME, (sFolder == eBrowserSamples) ? PREF_SAMPLE_DIRECTORY
                         : ((sFolder == eBrowserBlocks) ? PREF_BLOCK_DIRECTORY : PREF_BROWSER_DIRECTORY), path);
}

void file_browser_folder(tBrowserFolder folder) {
    sFolder = folder;
}

static const char * shared_file_browser_directory(void) {
    if (sFolder == eBrowserBlocks) {
        const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_BLOCK_DIRECTORY, NULL);

        if ((saved != NULL) || (blocks_folder()[0] != '\0')) {
            return (saved != NULL) ? saved : blocks_folder();
        }
    }

    if (sFolder == eBrowserSamples) {
        static char  nordFolder[1024];
        const char * saved = prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_SAMPLE_DIRECTORY, NULL);
        const char * home  = getenv("HOME");

        if (saved != NULL) {
            return saved;
        }
        snprintf(nordFolder, sizeof(nordFolder), "%s/Library/Application Support/Nord Sound Manager/Cache/Data",
                 (home != NULL) ? home : "");
        return nordFolder;
    }
    return prefs_get_string_from(G2ALIKE_PREFS_APP_NAME, PREF_BROWSER_DIRECTORY, NULL);
}

// Restores window/zoom/dial-mode/last-browsed-folder state saved from a previous run. Called once
// at startup from setup_main_menu() (misc.mm) — prefs_init() must run before this (also there),
// so the settings file is loaded before any of these get_* calls.
void load_saved_settings(void) {
    synthlib_load_window_and_dial_mode(TARGET_FRAME_BUFF_WIDTH, TARGET_FRAME_BUFF_HEIGHT);

    double   savedZoom = prefs_get_double(kZoomPref[0], -1.0);   // the FX area takes it too until it has its own
    uint32_t prev      = module_pane();

    for (uint32_t pane = 0; pane < 2; pane++) {
        savedZoom = prefs_get_double(kZoomPref[pane], savedZoom);

        if (savedZoom >= 0.24) {
            set_module_pane(pane);
            set_zoom_factor(savedZoom, (tCoord){0.0, 0.0});
        }
    }

    set_module_pane(prev);
    load_knob_style();
    load_tooltips();
    load_voice_limit();
    set_file_browser_start_directory_provider(shared_file_browser_directory);
    set_file_browser_directory_changed_callback(save_file_browser_directory);
    recent_files_load();
    load_program_banks_folder();
}
