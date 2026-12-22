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
// Notes: Docs/code-notes/blockFile.c.md - "// notes §k" refers there.

// notes §1

#include "sysIncludes.h"
#include "defs.h"
#include "types.h"
#include "globalVars.h"
#include "dataBase.h"
#include "protocol.h"
#include "patchWrite.h"
#include "slotSets.h"
#include "selection.h"
#include "msgQueue.h"
#include "misc.h"
#include "fileBrowser.h"
#include "alertDialog.h"
#include "graphics.h"
#include "undo.h"
#include "nordSample.h"
#include "blockFile.h"
#include "blocksPanel.h"

#define BLOCK_SLOT             (0)            // the slot a block is held in, in its own document
#define BLOCK_MAX_FILE_SIZE    (4 * 1024 * 1024)

// Where Insert Block was asked for, kept while the browser is open
typedef struct {
    uint32_t slot;
    uint32_t location;
    uint32_t column;
    uint32_t row;
} tBlockTarget;

static tBlockTarget sTarget;

// notes §2 - what a block takes from the patch it is saved from
typedef struct {
    tModule          modules[MAX_NUM_MODULES];
    uint32_t         moduleCount;
    tCable           cables[MAX_NUM_CABLES];
    uint32_t         cableCount;
    tModule          settings[MAX_NUM_MODULES];
    uint32_t         settingCount;
    tSamplerFile     samples[MAX_SAMPLER_FILES];
    uint32_t         sampleCount;
    tPatchDescr      descr;
    tKnobArray       knobs;
    tControllerArray controllers;
    uint32_t         controllerCount;
} tBlockSource;

static bool selection_has(uint32_t location, uint32_t index) {
    return is_selected((tModuleKey){(uint32_t)gSlot, location, index});
}

static void take_modules(tBlockSource * source, uint32_t slot, uint32_t location) {
    uint32_t minColumn = UINT32_MAX;
    uint32_t minRow    = UINT32_MAX;

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        const tModule * module  = get_module_slot(slot, location, i);

        if ((module != NULL) && module->active && selection_has(location, i)) {
            source->modules[source->moduleCount++] = *module;
            minColumn                              = (module->column < minColumn) ? module->column : minColumn;
            minRow                                 = (module->row < minRow) ? module->row : minRow;
        }
        const tModule * setting = get_module_slot(slot, (uint32_t)locationMorph, i);

        if ((setting != NULL) && setting->active) {
            source->settings[source->settingCount++] = *setting;
        }
    }

    for (uint32_t i = 0; i < source->moduleCount; i++) {
        source->modules[i].column -= minColumn;
        source->modules[i].row    -= minRow;
    }
}

static void take_assignments(tBlockSource * source, uint32_t slot, uint32_t location) {
    for (uint32_t i = 0; i < MAX_NUM_KNOBS; i++) {
        const tKnob * knob = &gKnobArray[slot].knob[i];

        if (knob->assigned && ((knob->location == (uint32_t)locationMorph) || ((knob->location == location) && selection_has(location, knob->moduleIndex)))) {
            source->knobs.knob[i] = *knob;
        }
    }

    for (uint32_t i = 0; (i < gControllerCount[slot]) && (i < MAX_NUM_CONTROLLERS); i++) {
        const tController * controller = &gControllerArray[slot].controller[i];

        if ((controller->location == (uint32_t)locationMorph) || ((controller->location == location) && selection_has(location, controller->moduleIndex))) {
            source->controllers.controller[source->controllerCount++] = *controller;
        }
    }
}

static void take_selection(tBlockSource * source, uint32_t slot, uint32_t location) {
    take_modules(source, slot, location);
    take_assignments(source, slot, location);
    source->descr = gPatchDescr[slot];

    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        const tCable * cable = get_cable_slot(slot, location, i);

        if (  (cable != NULL) && cable->active && selection_has(location, cable->key.moduleFromIndex)
           && selection_has(location, cable->key.moduleToIndex)) {
            source->cables[source->cableCount++] = *cable;
        }
    }

    for (uint32_t i = 0; i < MAX_SAMPLER_FILES; i++) {
        const tSamplerFile * sample = &gSamplerFile[i];

        if (sample->used && (sample->key.slot == slot) && (sample->key.location == location) && selection_has(location, sample->key.index)) {
            source->samples[source->sampleCount++] = *sample;
        }
    }
}

// Into the current document, which is the block's own
static void put_source(tBlockSource * source) {
    init_patch(BLOCK_SLOT);
    gPatchDescr[BLOCK_SLOT]      = source->descr;
    gKnobArray[BLOCK_SLOT]       = source->knobs;
    gControllerArray[BLOCK_SLOT] = source->controllers;
    gControllerCount[BLOCK_SLOT] = source->controllerCount;

    for (uint32_t i = 0; i < source->settingCount; i++) {
        source->settings[i].key.slot = BLOCK_SLOT;
        write_module(source->settings[i].key, &source->settings[i]);
    }

    for (uint32_t i = 0; i < source->moduleCount; i++) {
        source->modules[i].key.slot = BLOCK_SLOT;
        write_module(source->modules[i].key, &source->modules[i]);
    }

    for (uint32_t i = 0; i < source->cableCount; i++) {
        source->cables[i].key.slot = BLOCK_SLOT;
        write_cable(source->cables[i].key, &source->cables[i]);
    }

    for (uint32_t i = 0; i < source->sampleCount; i++) {
        source->samples[i].key.slot = BLOCK_SLOT;
        (void)sampler_file_set(source->samples[i].key, source->samples[i].path);
        sampler_preset_set(source->samples[i].key, source->samples[i].preset);
    }
}

const char * block_save(const char * path) {
    tG2Document *  own                      = g2_document_current();
    tG2Document *  held                     = NULL;
    tBlockSource * source                   = NULL;
    char           extended[FILE_PATH_SIZE] = {0};
    int            written                  = EXIT_FAILURE;

    if ((path == NULL) || (path[0] == '\0')) {
        return "No file was named.";
    }

    if (gSelection.count == 0) {
        return "Select the modules the block should hold first.";
    }
    source = (tBlockSource *)calloc(1, sizeof(*source));
    held   = g2_document_create();

    if ((source != NULL) && (held != NULL)) {
        database_read_lock();
        take_selection(source, (uint32_t)gSlot, gSelection.keys[0].location);
        database_read_unlock();

        g2_document_select(held);
        put_source(source);
        written = write_database_to_file(patch_save_path(BLOCK_SLOT, path, extended, sizeof(extended)), BLOCK_SLOT);
        g2_document_select(own);
    }
    g2_document_destroy(held);
    free(source);
    return (written == EXIT_SUCCESS) ? NULL : "The file could not be written.";
}

static uint8_t * read_file(const char * path, int64_t * size) {
    FILE *    file = fopen(path, "rb");
    uint8_t * buff = NULL;
    long      len  = 0;

    if (file == NULL) {
        return NULL;
    }

    if ((fseek(file, 0, SEEK_END) == 0) && ((len = ftell(file)) > 0) && (len <= BLOCK_MAX_FILE_SIZE) && (fseek(file, 0, SEEK_SET) == 0)) {
        buff = (uint8_t *)malloc((size_t)len);

        if ((buff != NULL) && (fread(buff, 1, (size_t)len, file) != (size_t)len)) {
            free(buff);
            buff = NULL;
        }
    }
    fclose(file);
    *size = len;
    return buff;
}

static uint32_t area_module_count(uint32_t slot, uint32_t location) {
    uint32_t count = 0;

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        const tModule * module = get_module_slot(slot, location, i);

        count += ((module != NULL) && module->active) ? 1u : 0u;
    }

    return count;
}

// The current document is the block's own: everything in one area of the file, as a paste takes it. notes §3
static const char * take_block(uint8_t * buff, int64_t size, tClipboard * out) {
    int64_t body = 0;
    uint8_t type = 0;

    if (!file_image_body(buff, size, &body, &type)) {
        return "That file could not be read as a patch.";
    }

    if (type != 0) {
        return "That is a performance. A block is a single patch file.";
    }

    if (parse_patch(BLOCK_SLOT, buff + body, (int)((size - body) - 2)) != EXIT_SUCCESS) {
        return "That file could not be read as a patch.";
    }
    protocol_upgrade_patch(BLOCK_SLOT, buff[body - 2]);
    engine_only_header_apply(BLOCK_SLOT, buff, (size_t)body);

    gSlot     = BLOCK_SLOT;
    gLocation = (area_module_count(BLOCK_SLOT, (uint32_t)locationVa) > 0) ? (uint32_t)locationVa : (uint32_t)locationFx;
    selection_select_all();
    snapshot_selection(out);
    return (out->moduleCount > 0) ? NULL : "There are no modules in that file.";
}

const char * block_load(const char * path, tClipboard * out) {
    tG2Document * own     = g2_document_current();
    tG2Document * held    = NULL;
    const char *  problem = "There is not enough memory.";
    int64_t       size    = 0;
    uint8_t *     buff    = ((path != NULL) && (path[0] != '\0')) ? read_file(path, &size) : NULL;

    if (buff == NULL) {
        return "That file could not be opened.";
    }
    held = g2_document_create();

    if (held != NULL) {
        g2_document_select(held);
        problem = take_block(buff, size, out);
        g2_document_select(own);
    }
    g2_document_destroy(held);
    free(buff);
    return problem;
}

const char * block_place(const tClipboard * block, uint32_t slot, uint32_t location, uint32_t column, uint32_t row) {
    if (slot != (uint32_t)gSlot) {
        return "Another slot was selected in the meantime. Nothing was inserted.";
    }

    // Index 0 is never used, so an area holds one fewer than the table has
    if ((area_module_count(slot, location) + block->moduleCount) > (MAX_NUM_MODULES - 1)) {
        return "There is no room for that many more modules in this area.";
    }
    gLocation = location;
    paste_with_undo(block, slot, location, column, row);
    return NULL;
}

const char * block_insert(const char * path, uint32_t slot, uint32_t location, uint32_t column, uint32_t row) {
    tClipboard * block   = (tClipboard *)calloc(1, sizeof(*block));
    const char * problem = (block != NULL) ? block_load(path, block) : "There is not enough memory.";

    if (problem == NULL) {
        problem = block_place(block, slot, location, column, row);
    }
    free(block);
    return problem;
}

static void post_to_gui(uint32_t cmd) {
    tMessageContent msg = {0};

    msg.cmd = cmd;
    msg_send(&gToGuiThread, &msg);
    wake_glfw();
}

void block_save_begin(void) {
    post_to_gui(eRspShowSaveBlock);
}

void block_insert_begin(uint32_t column, uint32_t row) {
    sTarget = (tBlockTarget){
        (uint32_t)gSlot, (uint32_t)gLocation, column, row
    };
    post_to_gui(eRspShowInsertBlock);
}

static void save_chosen(const char * path) {
    const char * problem = NULL;

    file_browser_folder(eBrowserPatches);

    if (path == NULL) {
        return;     // cancelled
    }
    problem = block_save(path);

    if (problem != NULL) {
        show_alert("Save as Block", problem);
    } else {
        blocks_folder_from_file(path);
        blocks_panel_show(path);
    }
}

static void insert_chosen(const char * path) {
    const char * problem = NULL;

    file_browser_folder(eBrowserPatches);

    if (path == NULL) {
        return;     // cancelled
    }
    problem = block_insert(path, sTarget.slot, sTarget.location, sTarget.column, sTarget.row);

    if (problem != NULL) {
        show_alert("Insert Block", problem);
    }
}

// The file is offered the name of the block's first module, top left
void block_save_open(void) {
    char            name[CLAVIA_NAME_SIZE + 6] = {0};     // name, extension, null
    const tModule * first                      = NULL;

    for (uint32_t i = 0; i < gSelection.count; i++) {
        const tModule * module = get_module(gSelection.keys[i]);

        if ((module != NULL) && ((first == NULL) || (module->column < first->column) || ((module->column == first->column) && (module->row < first->row)))) {
            first = module;
        }
    }

    if (first == NULL) {
        return;
    }
    snprintf(name, sizeof(name), "%s.pch2", (first->name[0] != '\0') ? first->name : "Block");

    for (char * c = name; *c != '\0'; c++) {
        *c = (strchr("/\\:*?\"<>|", *c) != NULL) ? '-' : *c;
    }

    file_browser_folder(eBrowserBlocks);
    open_file_browser_write(save_chosen, name);
}

void block_insert_open(void) {
    file_browser_folder(eBrowserBlocks);
    open_file_browser_read(insert_chosen);
}
