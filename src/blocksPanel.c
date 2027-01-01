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
// Notes: Docs/code-notes/blocksPanel.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"

#define GL_SILENCE_DEPRECATION    1
#include <GLFW/glfw3.h>

#pragma clang diagnostic pop

#include <math.h>

#include "sysIncludes.h"
#include "defs.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "types.h"
#include "globalVars.h"
#include "dataBase.h"
#include "utilsGraphics.h"
#include "geometry.h"
#include "utils.h"
#include "graphics.h"
#include "menus.h"
#include "moduleGraphics.h"
#include "moduleResourcesAccess.h"
#include "canvasCoords.h"
#include "splitView.h"
#include "clickRegion.h"
#include "frontPanel.h"
#include "floatingPanels.h"
#include "fileBrowser.h"
#include "alertDialog.h"
#include "misc.h"
#include "blockFile.h"
#include "blockLibrary.h"
#include "blocksPanel.h"
#include "tips.h"

#define PANEL_W              (320.0)
#define PANEL_TITLE_H        (24.0)
#define PANEL_MARGIN         (8.0)
#define TEXT_H               (11.0)
#define FIELD_H              (17.0)
#define ROW_H                (17.0)
#define LIST_ROWS            (13)
#define PREVIEW_H            (84.0)
#define NOTES_LINES          (4)
#define NOTES_LINE_H         (13.0)
#define NOTES_WRAP_MAX       (128)
#define STAR_W               (18.0)
#define SCROLLBAR_ROOM       (12.0)
#define DRAG_THRESHOLD       (4.0)
#define DOUBLE_CLICK_MS      (400.0)
#define SEARCH_SIZE          (64)
#define MAX_ROWS_SHOWN       (2048)
#define MAX_CLOSED_GROUPS    (64)

typedef enum {
    fieldNone,
    fieldSearch,
    fieldTags,
    fieldNotes
} tField;

typedef enum {
    buttonFavourites,
    buttonInsert,
    buttonSave,
    buttonFolder,
    buttonCount
} tPanelButton;

// A row of the list: a group's heading, or a block
typedef struct {
    int32_t  block;     // -1 for a heading
    uint32_t first;     // any block of the group
    uint32_t members;
} tRow;

typedef struct {
    int32_t start;
    int32_t length;
} tLine;

tBlocksPanel        gBlocksPanel;

static tRow         sRows[MAX_ROWS_SHOWN];
static uint32_t     sRowCount;
static double       sScroll;
static bool         sFavouritesOnly;
static char         sClosed[MAX_CLOSED_GROUPS][BLOCK_GROUP_SIZE];
static uint32_t     sClosedCount;

static int32_t      sPicked        = -1;
static tClipboard * sBlock;            // the picked block's modules and cables
static const char * sProblem;          // why it could not be read

static tField       sField;
static uint32_t     sCursor;
static bool         sEdited;
static char         sSearch[SEARCH_SIZE];
static char         sTags[BLOCK_TAGS_SIZE];
static char         sNotes[BLOCK_NOTES_SIZE];

static tRectangle   sFieldRect[fieldNotes + 1];
static tRectangle   sButtonRect[buttonCount];
static tRectangle   sListRect;
static int32_t      sPressedButton = -1;
static bool         sClosePressed;

static struct {
    bool   pressed;
    bool   active;
    tCoord from;
    tCoord coord;
}                   sDrag;
static double       sLastClickMs;
static int32_t      sLastClicked   = -1;

// ---- the list ----

static bool group_closed(const char * group) {
    for (uint32_t i = 0; i < sClosedCount; i++) {
        if (strcmp(sClosed[i], group) == 0) {
            return true;
        }
    }

    return false;
}

static void toggle_group(const char * group) {
    for (uint32_t i = 0; i < sClosedCount; i++) {
        if (strcmp(sClosed[i], group) == 0) {
            sClosedCount--;
            COPY_STRING(sClosed[i], sClosed[sClosedCount]);
            return;
        }
    }

    if (sClosedCount < MAX_CLOSED_GROUPS) {
        COPY_STRING(sClosed[sClosedCount], group);
        sClosedCount++;
    }
}

static bool is_shown(const tBlock * block) {
    return (block->favourite || !sFavouritesOnly) && block_library_matches(block, sSearch);
}

// A closed group stays closed, except while something is being searched for
static void build_rows(void) {
    uint32_t heading = 0;

    sRowCount = 0;

    for (uint32_t i = 0; (i < block_library_count()) && (sRowCount < (MAX_ROWS_SHOWN - 1)); i++) {
        const tBlock * block = block_library_get(i);

        if (!is_shown(block)) {
            continue;
        }

        if ((sRowCount == 0) || (strcmp(block_library_get(sRows[heading].first)->group, block->group) != 0)) {
            heading            = sRowCount;
            sRows[sRowCount++] = (tRow){
                -1, i, 0
            };
        }
        sRows[heading].members++;

        if ((sSearch[0] != '\0') || !group_closed(block->group)) {
            sRows[sRowCount++] = (tRow){
                (int32_t)i, i, 0
            };
        }
    }
}

static double clamp_scroll(double value, double limit) {
    return fmax(0.0, fmin(value, limit));
}

static double scroll_limit(void) {
    return (sRowCount > LIST_ROWS) ? (double)(sRowCount - LIST_ROWS) : 0.0;
}

static void scroll_to_picked(void) {
    build_rows();

    for (uint32_t r = 0; r < sRowCount; r++) {
        if (sRows[r].block == sPicked) {
            if (((double)r < sScroll) || ((double)r >= (sScroll + LIST_ROWS))) {
                sScroll = (double)r - (LIST_ROWS / 2.0);
            }
            break;
        }
    }

    sScroll = clamp_scroll(sScroll, scroll_limit());
}

// ---- the picked block ----

static void save_details(void) {
    const char * problem = NULL;

    if (sEdited && (sPicked >= 0)) {
        problem = block_library_set_notes((uint32_t)sPicked, sTags, sNotes);
    }
    sEdited = false;

    if (problem != NULL) {
        show_alert("Building Blocks", problem);
    }
}

static void show_details(void) {
    const tBlock * block = (sPicked >= 0) ? block_library_get((uint32_t)sPicked) : NULL;

    COPY_STRING(sTags, (block != NULL) ? block->tags : "");
    COPY_STRING(sNotes, (block != NULL) ? block->notes : "");
    sEdited = false;
}

void blocks_panel_end_typing(void) {
    if (sField == fieldNone) {
        return;
    }
    sField = fieldNone;
    save_details();
    synthlib_request_redraw();
}

static void pick(int32_t index) {
    blocks_panel_end_typing();
    sPicked  = index;
    sProblem = NULL;
    free(sBlock);
    sBlock   = NULL;

    if (index >= 0) {
        sBlock   = (tClipboard *)calloc(1, sizeof(*sBlock));
        sProblem = (sBlock != NULL) ? block_load(block_library_get((uint32_t)index)->path, sBlock) : "There is not enough memory.";

        if (sProblem != NULL) {
            free(sBlock);
            sBlock = NULL;
        }
    }
    show_details();
    synthlib_request_redraw();
}

static void rescan(const char * keep) {
    char path[FILE_PATH_SIZE] = {0};

    blocks_panel_end_typing();

    if (keep != NULL) {
        COPY_STRING(path, keep);
    } else if (sPicked >= 0) {
        COPY_STRING(path, block_library_get((uint32_t)sPicked)->path);
    }
    block_library_scan();
    pick(block_library_find(path));
    scroll_to_picked();
}

// It starts at the right, clear of the patch it is dragged onto
static void place_at_right(void) {
    gBlocksPanel.panel.rect.coord = (tCoord){
        (get_render_width() / gGlobalGuiScale) - PANEL_W - 30.0, module_area().coord.y + 10.0
    };
    gBlocksPanel.panel.placed     = true;
}

void open_blocks_panel(void) {
    if (!gBlocksPanel.panel.placed) {
        place_at_right();
    }
    gBlocksPanel.active = true;
    rescan(NULL);
}

void close_blocks_panel(void) {
    blocks_panel_end_typing();
    gBlocksPanel.active = false;
    sDrag.pressed       = false;
    sDrag.active        = false;
    synthlib_request_redraw();
}

void blocks_panel_show(const char * path) {
    if (!gBlocksPanel.active) {
        return;
    }
    sSearch[0]      = '\0';
    sFavouritesOnly = false;
    rescan(path);
}

static void place(tCoord coord) {
    uint32_t     column  = 0;
    uint32_t     row     = 0;

    if ((sBlock == NULL) || front_panel_active() || (split_view_pane_at(coord) < 0)) {
        return;
    }
    (void)split_view_focus_at(coord);
    convert_mouse_coord_to_module_column_row(&column, &row, coord);
    const char * problem = block_place(sBlock, (uint32_t)gSlot, (uint32_t)gLocation, column, row);

    if (problem != NULL) {
        show_alert("Insert Block", problem);
    }
}

// Below the selected module, or at the top left of an area with nothing selected
static void place_below_selection(void) {
    const tModule * focus   = (gSelection.count > 0) ? get_module(gSelection.keys[0]) : NULL;
    uint32_t        column  = (focus != NULL) ? focus->column : 0u;
    uint32_t        row     = (focus != NULL) ? (focus->row + gModuleProperties[focus->type].height) : 0u;

    if ((sBlock == NULL) || front_panel_active()) {
        return;
    }
    const char *    problem = block_place(sBlock, (uint32_t)gSlot, (uint32_t)gLocation, column, row);

    if (problem != NULL) {
        show_alert("Insert Block", problem);
    }
}

// ---- drawing ----

static void draw_text(double x, double y, double room, const char * text, tRgb colour) {
    char   shown[BLOCK_GROUP_SIZE] = {0};
    size_t length                  = 0;

    COPY_STRING(shown, text);
    length = strlen(shown);

    // render_text() does not clip
    while ((length > 1u) && (get_text_width(shown, TEXT_H, eNoCache) > room)) {
        shown[--length] = '\0';
    }
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{x, y}, {room, TEXT_H}}, shown);
}

static void draw_star(double x, double y, double size, tRgb colour) {
    static const double kCos[5] = {0.0, 0.9511, 0.5878, -0.5878, -0.9511};
    static const double kSin[5] = {-1.0, -0.3090, 0.8090, 0.8090, -0.3090};
    double              r       = size / 2.0;
    double              inner   = r * 0.45;

    set_rgb_colour(colour);

    for (uint32_t i = 0; i < 5u; i++) {
        uint32_t n = (i + 3u) % 5u;              // the dent opposite this point, and the one beside it
        uint32_t m = (i + 2u) % 5u;
        tCoord   a = {
            -kCos[n] * inner, -kSin[n] * inner
        };
        tCoord   b = {
            -kCos[m] * inner, -kSin[m] * inner
        };
        tCoord   p = {
            kCos[i] * r, kSin[i] * r
        };

        render_triangle(mainArea, (tTriangle){{x, y}, a, p});
        render_triangle(mainArea, (tTriangle){{x, y}, p, b});
    }
}

static void draw_well(tRectangle rect, bool lit) {
    set_rgb_colour(lit ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BLACK);
    render_rectangle(mainArea, rect);
    set_rgb_colour((tRgb){0.16, 0.16, 0.16});
    render_rectangle(mainArea, (tRectangle){{rect.coord.x + 1.0, rect.coord.y + 1.0}, {rect.size.w - 2.0, rect.size.h - 2.0}});
}

static void draw_caret(double x, double y) {
    set_rgb_colour((tRgb)RGB_WHITE);
    render_rectangle(mainArea, (tRectangle){{x, y}, {1.0, TEXT_H + 1.0}});
}

// The end of a long text is shown rather than its start, so the caret stays in view
static void draw_line_field(tField field, tRectangle rect, const char * text, const char * hint) {
    bool         typing                  = (sField == field);
    double       room                    = rect.size.w - 10.0;
    char         before[BLOCK_TAGS_SIZE] = {0};
    const char * from                    = text;

    sFieldRect[field] = rect;
    draw_well(rect, typing);

    if ((text[0] == '\0') && !typing) {
        draw_text(rect.coord.x + 5.0, rect.coord.y + 3.0, room, hint, (tRgb)RGB_GREY_5);
        return;
    }

    if (typing) {
        snprintf(before, sizeof(before), "%.*s", (int)sCursor, text);

        while ((get_text_width(before + (from - text), TEXT_H, eNoCache) > room) && (*from != '\0')) {
            from++;
        }
    }
    draw_text(rect.coord.x + 5.0, rect.coord.y + 3.0, room, from, (tRgb)RGB_GREY_9);

    if (typing) {
        double width = (sCursor > (uint32_t)(from - text)) ? get_text_width(before + (from - text), TEXT_H, eNoCache) : 0.0;

        draw_caret(rect.coord.x + 5.0 + width, rect.coord.y + 3.0);
    }
}

// Wrapped at spaces; every character belongs to one line, so the caret always has a place
static uint32_t wrap_notes(double room, tLine * lines, uint32_t max) {
    uint32_t count = 0;
    int32_t  start = 0;
    int32_t  size  = (int32_t)strlen(sNotes);

    while (count < max) {
        int32_t end   = start;
        int32_t space = -1;
        double  width = 0.0;

        while ((end < size) && (sNotes[end] != '\n')) {
            width += get_char_width(sNotes[end], TEXT_H);

            if ((width > room) && (end > start)) {
                break;
            }
            space  = (sNotes[end] == ' ') ? end : space;
            end++;
        }

        if ((end < size) && (sNotes[end] != '\n') && (space >= start)) {
            end = space + 1;
        }
        lines[count++] = (tLine){
            start, end - start
        };

        if (end >= size) {
            break;
        }
        start          = (sNotes[end] == '\n') ? (end + 1) : end;
    }
    return count;
}

static uint32_t caret_line(const tLine * lines, uint32_t count) {
    uint32_t line = 0;

    for (uint32_t i = 0; i < count; i++) {
        line = (lines[i].start <= (int32_t)sCursor) ? i : line;
    }

    return line;
}

static uint32_t first_note_line(const tLine * lines, uint32_t count) {
    uint32_t line = (sField == fieldNotes) ? caret_line(lines, count) : 0u;

    return (line >= NOTES_LINES) ? (line - NOTES_LINES + 1u) : 0u;
}

static void draw_notes_field(tRectangle rect) {
    tLine    lines[NOTES_WRAP_MAX] = {0};
    bool     typing                = (sField == fieldNotes);
    uint32_t count                 = wrap_notes(rect.size.w - 12.0, lines, NOTES_WRAP_MAX);
    uint32_t first                 = first_note_line(lines, count);

    sFieldRect[fieldNotes] = rect;
    draw_well(rect, typing);

    if ((sNotes[0] == '\0') && !typing) {
        draw_text(rect.coord.x + 5.0, rect.coord.y + 3.0, rect.size.w - 10.0, "Notes", (tRgb)RGB_GREY_5);
        return;
    }

    for (uint32_t i = first; (i < count) && (i < (first + NOTES_LINES)); i++) {
        char   text[BLOCK_GROUP_SIZE] = {0};
        double y                      = rect.coord.y + 3.0 + (NOTES_LINE_H * (double)(i - first));

        snprintf(text, sizeof(text), "%.*s", lines[i].length, sNotes + lines[i].start);
        draw_text(rect.coord.x + 5.0, y, rect.size.w - 10.0, text, (tRgb)RGB_GREY_9);

        if (typing && (i == caret_line(lines, count))) {
            snprintf(text, sizeof(text), "%.*s", (int)sCursor - lines[i].start, sNotes + lines[i].start);
            draw_caret(rect.coord.x + 5.0 + ((text[0] != '\0') ? get_text_width(text, TEXT_H, eNoCache) : 0.0), y);
        }
    }
}

static void draw_row(const tRow * row, tRectangle rect) {
    const tBlock * block = block_library_get(row->first);
    double         y     = rect.coord.y + 3.0;
    double         right = rect.coord.x + rect.size.w;

    if (row->block < 0) {
        char text[BLOCK_GROUP_SIZE + 16] = {0};

        snprintf(text, sizeof(text), "%s  %s", ((sSearch[0] == '\0') && group_closed(block->group)) ? "+" : "-",
                 (block->group[0] != '\0') ? block->group : "Saved");
        set_rgb_colour((tRgb)RGB_GREY_3);
        render_rectangle(mainArea, (tRectangle){rect.coord, {rect.size.w, rect.size.h - 1.0}});
        draw_text(rect.coord.x + 5.0, y, rect.size.w - 40.0, text, (tRgb)RGB_WHITE);
        snprintf(text, sizeof(text), "%u", row->members);
        draw_text(right - 26.0, y, 24.0, text, (tRgb)RGB_GREY_7);
        return;
    }

    if (row->block == sPicked) {
        set_rgb_colour((tRgb)RGB_CONTEXT_MENU_GREEN);
        render_rectangle(mainArea, (tRectangle){rect.coord, {rect.size.w, rect.size.h - 1.0}});
    }
    draw_text(rect.coord.x + 16.0, y, rect.size.w - 16.0 - STAR_W, block->name, block->readable ? (tRgb)RGB_GREY_9 : (tRgb)RGB_GREY_5);
    draw_star(right - (STAR_W / 2.0), rect.coord.y + (ROW_H / 2.0) - 0.5, 10.0,
              block->favourite ? (tRgb){1.0, 0.8, 0.2}
                                                       : (tRgb){0.36, 0.36, 0.36});
}

static void draw_list(void) {
    static const char *const kNoFolder = "Choose the folder your blocks are kept in";

    set_rgb_colour((tRgb)RGB_BLACK);
    render_rectangle(mainArea, (tRectangle){{sListRect.coord.x - 1.0, sListRect.coord.y - 1.0}, {sListRect.size.w + 2.0, sListRect.size.h + 2.0}});
    set_rgb_colour((tRgb){0.16, 0.16, 0.16});
    render_rectangle(mainArea, sListRect);

    if (sRowCount == 0) {
        draw_text(sListRect.coord.x + 8.0, sListRect.coord.y + 8.0, sListRect.size.w - 16.0,
                  (blocks_folder()[0] == '\0') ? kNoFolder
                  : ((block_library_count() == 0) ? "No blocks in this folder yet" : "Nothing matches"), (tRgb)RGB_GREY_7);
        return;
    }
    sScroll = clamp_scroll(sScroll, scroll_limit());

    for (uint32_t r = 0; r < LIST_ROWS; r++) {
        uint32_t index = (uint32_t)sScroll + r;

        if (index < sRowCount) {
            draw_row(&sRows[index], (tRectangle){{sListRect.coord.x, sListRect.coord.y + (ROW_H * (double)r)},
                                                 {sListRect.size.w - SCROLLBAR_ROOM, ROW_H}
                     });
        }
    }

    render_list_scrollbar(sListRect, (int32_t)sRowCount, LIST_ROWS, sScroll);
}

// The block's shape: each module to scale in its own colour, named where the name can be read
static void draw_preview(tRectangle rect) {
    double columns = 1.0;
    double rows    = 1.0;

    draw_well(rect, false);

    if (sBlock == NULL) {
        draw_text(rect.coord.x + 8.0, rect.coord.y + 8.0, rect.size.w - 16.0,
                  (sProblem != NULL) ? sProblem : "Pick a block, then drag it onto the patch", (tRgb)RGB_GREY_7);
        return;
    }

    for (uint32_t i = 0; i < sBlock->moduleCount; i++) {
        const tClipboardModule * module = &sBlock->modules[i];

        columns = fmax(columns, (double)module->dColumn + 1.0);
        rows    = fmax(rows, (double)module->dRow + (double)gModuleProperties[module->type].height);
    }

    double unitH   = fmin(13.0, (rect.size.h - 6.0) / rows);
    double unitW   = fmin(150.0, (rect.size.w - 6.0) / columns);
    double left    = rect.coord.x + ((rect.size.w - (unitW * columns)) / 2.0);
    double top     = rect.coord.y + ((rect.size.h - (unitH * rows)) / 2.0);

    for (uint32_t i = 0; i < sBlock->moduleCount; i++) {
        const tClipboardModule * module = &sBlock->modules[i];
        double                   height = unitH * (double)gModuleProperties[module->type].height;
        tRectangle               face   = {
            {left + (unitW * (double)module->dColumn) + 1.0, top + (unitH * (double)module->dRow) + 0.5}, {unitW - 2.0, height - 1.0}
        };

        set_rgb_colour(gModuleColourMap[module->colour % array_size_module_colour_map()]);
        render_rectangle(mainArea, face);

        if ((height >= 11.5) && (unitW >= 40.0)) {
            draw_text(face.coord.x + 4.0, face.coord.y + ((height - TEXT_H) / 2.0) - 0.5, unitW - 8.0,
                      (module->name[0] != '\0') ? module->name : gModuleProperties[module->type].name, (tRgb)RGB_BLACK);
        }
    }
}

static void draw_panel_button(tPanelButton button, double x, double y, const char * text, bool lit, bool enabled) {
    tRgb face = (sPressedButton == (int32_t)button) ? (tRgb)RGB_GREY_7 : (lit ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);

    sButtonRect[button] = draw_button(mainArea, (tRectangle){{x, y}, {get_text_width(text, TEXT_H, eNoCache), TEXT_H}}, text,
                                      enabled ? face : (tRgb)RGB_GREY_5);
}

// notes §1 - the real faces, where they would land, as the palette's own ghost (palette.c notes §9)
static void draw_ghost(void) {
    static const tRectangle none   = {{0.0, 0.0}, {0.0, 0.0}};
    int32_t                 pane   = split_view_pane_at(sDrag.coord);
    uint32_t                column = 0;
    uint32_t                row    = 0;

    if ((pane < 0) || (sBlock == NULL) || front_panel_active() || floating_panels_under(sDrag.coord)) {
        return;
    }
    (void)split_view_focus_at(sDrag.coord);
    convert_mouse_coord_to_module_column_row(&column, &row, sDrag.coord);
    module_pane_clip_begin();
    set_click_region_clip(&none);

    for (uint32_t i = 0; i < sBlock->moduleCount; i++) {
        const tClipboardModule * from  = &sBlock->modules[i];
        tModule                  ghost = {0};

        module_prototype(from->type, &ghost);
        ghost.key    = (tModuleKey){
            (uint32_t)gSlot, (uint32_t)gLocation, 0
        };
        ghost.colour = from->colour;
        ghost.upRate = from->upRate;
        ghost.column = column + (uint32_t)from->dColumn;
        ghost.row    = row + (uint32_t)from->dRow;
        COPY_STRING(ghost.name, from->name);

        for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
            for (uint32_t p = 0; p < module_param_count(from->type); p++) {
                ghost.param[v][p].value = from->param[v][p].value;
            }
        }

        for (uint32_t m = 0; m < module_mode_count(from->type); m++) {
            ghost.mode[m].value = from->mode[m];
        }

        render_module(&ghost);
    }

    module_pane_clip_end();
}

void render_blocks_panel(void) {
    if (!gBlocksPanel.active) {
        return;
    }

    if (sDrag.active) {
        draw_ghost();
    }
    double     listH  = ROW_H * LIST_ROWS;
    double     notesH = (NOTES_LINE_H * NOTES_LINES) + 6.0;
    double     height = PANEL_TITLE_H + (PANEL_MARGIN * 7.0) + (FIELD_H * 3.0) + listH + PREVIEW_H + notesH;
    tRectangle box    = floating_panel_place(&gBlocksPanel.panel, PANEL_W, height);
    double     x      = box.coord.x + PANEL_MARGIN;
    double     y      = box.coord.y + PANEL_TITLE_H + PANEL_MARGIN;
    double     width  = PANEL_W - (PANEL_MARGIN * 2.0);
    double     favW   = get_text_width("Favourites", TEXT_H, eNoCache) + 8.0;

    gBlocksPanel.panel.titleBarRect = draw_panel_chrome(mainArea, box, PANEL_TITLE_H, "Building Blocks");
    gBlocksPanel.panel.closeRect    = draw_panel_close_button(mainArea, box, sClosePressed);

    draw_line_field(fieldSearch, (tRectangle){{x, y}, {width - favW - 4.0, FIELD_H}}, sSearch, "Search names, groups, tags and notes");
    draw_panel_button(buttonFavourites, x + width - favW + 2.0, y + 2.0, "Favourites", sFavouritesOnly, true);
    y                              += FIELD_H + PANEL_MARGIN;

    build_rows();
    sListRect                       = (tRectangle){{
                                                       x, y
                                                   }, {
                                                       width, listH
                                                   }
    };
    draw_list();
    y                              += listH + PANEL_MARGIN;

    draw_preview((tRectangle){{x, y}, {width, PREVIEW_H}});
    y                              += PREVIEW_H + PANEL_MARGIN;
    draw_line_field(fieldTags, (tRectangle){{x, y}, {width, FIELD_H}}, sTags, "Tags, separated by commas");
    y                              += FIELD_H + PANEL_MARGIN;
    draw_notes_field((tRectangle){{x, y}, {width, notesH}});
    y                              += notesH + PANEL_MARGIN;

    draw_panel_button(buttonInsert, x, y, "Insert", false, sBlock != NULL);
    draw_panel_button(buttonSave, x + 50.0, y, "Save Selection...", false, gSelection.count > 0);
    draw_panel_button(buttonFolder, x + width - get_text_width("Folder...", TEXT_H, eNoCache) - 5.0, y, "Folder...", false, true);
    tip_at(sFieldRect[fieldSearch], "Search", "Type part of a name, group, tag or note to list only the blocks that have it.");
    tip_at(sButtonRect[buttonFavourites], "Favourites", "Lists only the blocks marked with a star.");
    tip_at(sListRect, "Blocks", "Groups of modules saved for use again. Drag one onto the patch, or double-click it. The star at the right marks a favourite.");
    tip_at(sFieldRect[fieldTags], "Tags", "Words to find the selected block by. They are saved with it.");
    tip_at(sFieldRect[fieldNotes], "Notes", "What the selected block is for and how to use it. Saved with it.");
    tip_at(sButtonRect[buttonInsert], "Insert", "Adds the selected block's modules and cables to the patch.");
    tip_at(sButtonRect[buttonSave], "Save Selection", "Saves the modules selected in the patch, and the cables between them, as a new block.");
    tip_at(sButtonRect[buttonFolder], "Folder", "Chooses the folder that the blocks are kept in.");
}

// ---- the mouse ----

static const tRow * row_at(tCoord coord) {
    uint32_t index = 0;

    if (!within_rectangle(coord, sListRect) || (coord.x >= (sListRect.coord.x + sListRect.size.w - SCROLLBAR_ROOM))) {
        return NULL;
    }
    index = (uint32_t)sScroll + (uint32_t)((coord.y - sListRect.coord.y) / ROW_H);
    return (index < sRowCount) ? &sRows[index] : NULL;
}

static uint32_t cursor_in(const char * text, uint32_t length, double x) {
    double   width = 0.0;
    uint32_t i     = 0;

    for (i = 0; i < length; i++) {
        double step = get_char_width(text[i], TEXT_H);

        if (x < (width + (step / 2.0))) {
            break;
        }
        width += step;
    }

    return i;
}

static void start_typing(tField field, tCoord coord) {
    tCoord at = {
        coord.x - sFieldRect[field].coord.x - 5.0, coord.y - sFieldRect[field].coord.y - 3.0
    };

    if ((field != fieldSearch) && (sPicked < 0)) {
        return;
    }

    if (field == fieldNotes) {
        tLine    lines[NOTES_WRAP_MAX] = {0};
        uint32_t count                 = wrap_notes(sFieldRect[field].size.w - 12.0, lines, NOTES_WRAP_MAX);
        uint32_t line                  = first_note_line(lines, count) + (uint32_t)(fmax(at.y, 0.0) / NOTES_LINE_H);

        line    = (line < count) ? line : (count - 1u);
        sCursor = (uint32_t)lines[line].start + cursor_in(sNotes + lines[line].start, (uint32_t)lines[line].length, at.x);
    } else {
        const char * text = (field == fieldSearch) ? sSearch : sTags;

        sCursor = cursor_in(text, (uint32_t)strlen(text), at.x);
    }

    // From one field of a block to its other: one save when both are left
    if ((sField == fieldSearch) || (field == fieldSearch)) {
        blocks_panel_end_typing();
    }
    sField = field;
}

static void press_row(const tRow * row, tCoord coord) {
    double  now   = get_time_ms();

    if (row->block < 0) {
        toggle_group(block_library_get(row->first)->group);
        return;
    }

    if (coord.x >= (sListRect.coord.x + sListRect.size.w - SCROLLBAR_ROOM - STAR_W)) {
        const char * problem = block_library_set_favourite((uint32_t)row->block, !block_library_get((uint32_t)row->block)->favourite);

        if (problem != NULL) {
            show_alert("Building Blocks", problem);
        }
        return;
    }
    int32_t block = row->block;

    if ((block == sLastClicked) && ((now - sLastClickMs) < DOUBLE_CLICK_MS)) {
        sLastClicked = -1;
        place_below_selection();
        return;
    }
    sLastClicked  = block;
    sLastClickMs  = now;

    if (block != sPicked) {
        pick(block);
    }
    sDrag.pressed = (sBlock != NULL);
    sDrag.active  = false;
    sDrag.from    = coord;
    sDrag.coord   = coord;
}

static void press(tCoord coord) {
    for (int32_t f = fieldSearch; f <= fieldNotes; f++) {
        if (within_rectangle(coord, sFieldRect[f])) {
            start_typing((tField)f, coord);
            return;
        }
    }

    blocks_panel_end_typing();

    for (int32_t b = 0; b < buttonCount; b++) {
        if (within_rectangle(coord, sButtonRect[b])) {
            sPressedButton = b;
            return;
        }
    }

    if (list_scrollbar_mouse_down(sListRect, (int32_t)sRowCount, LIST_ROWS, sScroll, coord)) {
        return;
    }
    const tRow * row = row_at(coord);

    if (row != NULL) {
        press_row(row, coord);
    }
}

static void folder_chosen(const char * path) {
    file_browser_folder(eBrowserPatches);

    if (path != NULL) {
        save_blocks_folder(path);
        sClosedCount = 0;
        sScroll      = 0.0;
        rescan("");
    }
}

static void act(tPanelButton button) {
    switch (button) {
        case buttonFavourites:
            sFavouritesOnly = !sFavouritesOnly;
            break;

        case buttonInsert:
            place_below_selection();
            break;

        case buttonSave:

            if (gSelection.count > 0) {
                block_save_begin();
            }
            break;

        case buttonFolder:
            file_browser_folder(eBrowserBlocks);
            open_file_browser_folder(folder_chosen, "Choose the Blocks Folder");
            break;

        default:
            break;
    }
}

bool handle_blocks_panel_mouse(tCoord coord, tMouseButton mouseButton) {
    if (!gBlocksPanel.active) {
        return false;
    }

    switch (floating_panel_mouse(&gBlocksPanel.panel, coord, mouseButton, sClosePressed || (sPressedButton >= 0) || list_scrollbar_dragging())) {
        case eFloatingPanelPassThrough:
            return false;

        case eFloatingPanelConsumed:
            return true;

        case eFloatingPanelContent:
        default:
            break;
    }

    if (mouseButton == mouseButtonLeftDown) {
        if (within_rectangle(coord, gBlocksPanel.panel.closeRect)) {
            sClosePressed = true;
        } else {
            press(coord);
        }
    } else if (mouseButton == mouseButtonLeftUp) {
        int32_t button = sPressedButton;
        bool    closed = sClosePressed && within_rectangle(coord, gBlocksPanel.panel.closeRect);

        sPressedButton = -1;
        sClosePressed  = false;

        if (list_scrollbar_dragging()) {
            list_scrollbar_mouse_up();
        }

        if (closed) {
            close_blocks_panel();
        } else if ((button >= 0) && within_rectangle(coord, sButtonRect[button])) {
            act((tPanelButton)button);
        }
    }
    synthlib_request_redraw();
    return true;
}

// notes §2
bool blocks_panel_drag(tCoord coord) {
    if (!gBlocksPanel.active) {
        return false;
    }

    if (list_scrollbar_dragging() && !file_browser_active()) {
        sScroll = clamp_scroll(list_scrollbar_mouse_drag(coord), scroll_limit());
        synthlib_request_redraw();
        return true;
    }

    if (!sDrag.pressed) {
        return false;
    }
    sDrag.coord  = coord;
    sDrag.active = sDrag.active || (hypot(coord.x - sDrag.from.x, coord.y - sDrag.from.y) > DRAG_THRESHOLD);
    synthlib_request_redraw();
    return true;
}

bool blocks_panel_release(tCoord coord) {
    bool wasActive = sDrag.active;

    if (!sDrag.pressed) {
        return false;
    }
    sDrag.pressed = false;
    sDrag.active  = false;
    synthlib_request_redraw();

    if (wasActive) {
        sLastClicked = -1;

        if (!floating_panels_under(coord)) {
            place(coord);
        }
    }
    return true;
}

void blocks_panel_abandon_drag(void) {
    if (sDrag.pressed) {
        sDrag.pressed = false;
        sDrag.active  = false;
        synthlib_request_redraw();
    }
}

bool blocks_panel_scroll(tCoord coord, double yDelta) {
    if (!gBlocksPanel.active || !within_rectangle(coord, sListRect)) {
        return false;
    }
    sScroll = clamp_scroll(sScroll - yDelta, scroll_limit());
    synthlib_request_redraw();
    return true;
}

// ---- the keyboard, notes §3 ----

bool blocks_panel_typing(void) {
    return gBlocksPanel.active && (sField != fieldNone);
}

static char * field_text(size_t * size) {
    switch (sField) {
        case fieldSearch:
            *size = sizeof(sSearch);
            return sSearch;

        case fieldTags:
            *size = sizeof(sTags);
            return sTags;

        default:
            *size = sizeof(sNotes);
            return sNotes;
    }
}

static void field_changed(void) {
    if (sField == fieldSearch) {
        sScroll = 0.0;
    } else {
        sEdited = true;
    }
    synthlib_request_redraw();
}

static void insert_char(char value) {
    size_t size   = 0;
    char * text   = field_text(&size);
    size_t length = strlen(text);

    if ((length + 1u) >= size) {
        return;
    }
    memmove(text + sCursor + 1u, text + sCursor, length - sCursor + 1u);
    text[sCursor++] = value;
    field_changed();
}

bool blocks_panel_char(unsigned int value) {
    if (!blocks_panel_typing()) {
        return false;
    }

    // A tags line ends at its bracket in the file
    if ((value >= 0x20u) && (value <= 0x7Eu) && !((sField == fieldTags) && (value == ']'))) {
        insert_char((char)value);
    }
    return true;
}

static void move_caret_line(int32_t by) {
    tLine    lines[NOTES_WRAP_MAX] = {0};
    uint32_t count                 = wrap_notes(sFieldRect[fieldNotes].size.w - 12.0, lines, NOTES_WRAP_MAX);
    uint32_t line                  = caret_line(lines, count);
    int32_t  column                = (int32_t)sCursor - lines[line].start;

    if (((by < 0) && (line == 0u)) || ((by > 0) && ((line + 1u) >= count))) {
        return;
    }
    line   += (uint32_t)by;
    sCursor = (uint32_t)(lines[line].start + ((column < lines[line].length) ? column : lines[line].length));
}

bool handle_blocks_panel_key(int key, int mods, int action) {
    size_t size   = 0;
    char * text   = NULL;
    size_t length = 0;

    (void)mods;

    if (!gBlocksPanel.active || (action == GLFW_RELEASE)) {
        return false;
    }

    if (sField == fieldNone) {
        if (key != GLFW_KEY_ESCAPE) {
            return false;
        }
        close_blocks_panel();
        return true;
    }
    text   = field_text(&size);
    length = strlen(text);

    switch (key) {
        case GLFW_KEY_ESCAPE:

            if (sField == fieldSearch) {
                sSearch[0] = '\0';
            } else {
                show_details();      // as it was
            }
            blocks_panel_end_typing();
            break;

        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:

            if (sField == fieldNotes) {
                insert_char('\n');
            } else {
                blocks_panel_end_typing();
            }
            break;

        case GLFW_KEY_BACKSPACE:

            if (sCursor > 0u) {
                memmove(text + sCursor - 1u, text + sCursor, length - sCursor + 1u);
                sCursor--;
                field_changed();
            }
            break;

        case GLFW_KEY_DELETE:

            if (sCursor < length) {
                memmove(text + sCursor, text + sCursor + 1u, length - sCursor);
                field_changed();
            }
            break;

        case GLFW_KEY_LEFT:
            sCursor -= (sCursor > 0u) ? 1u : 0u;
            break;

        case GLFW_KEY_RIGHT:
            sCursor += (sCursor < length) ? 1u : 0u;
            break;

        case GLFW_KEY_HOME:
            sCursor  = 0u;
            break;

        case GLFW_KEY_END:
            sCursor  = (uint32_t)length;
            break;

        case GLFW_KEY_UP:
        case GLFW_KEY_DOWN:

            if (sField == fieldNotes) {
                move_caret_line((key == GLFW_KEY_UP) ? -1 : 1);
            }
            break;

        default:
            break;     // letters arrive as characters; nothing else is a shortcut while typing
    }
    synthlib_request_redraw();
    return true;
}
