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
// Notes: Docs/code-notes/labelPlacement.c.md - "// notes §k" refers there.

#include <math.h>

#include "sysIncludes.h"
#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "utils.h"
#include "utilsGraphics.h"
#include "globalVars.h"
#include "moduleResourcesAccess.h"
#include "moduleGraphics.h"
#include "renderParams.h"
#include "labelPlacement.h"

#define MAX_CONNECTOR_ROWS    (1024u)
#define MAX_LABELLED          (32u)
#define MAX_OBSTACLES         (160u)
#define TEXT_SPREAD           (1.1)   // text stops shrinking with the face at a small zoom, so it takes more of it
#define STACK_PITCH           (37.0)  // closer than this down a column, no label fits between two sockets
#define SAME_COLUMN           (6.0)
#define ROW_HEIGHT            (20.0)  // a zigzag of two half-rows is one row
#define ROW_REACH             (58.0)  // a mixer's inputs, but not its Chain with them
#define CLEARANCE             (4.0)   // above and below a button
#define TOUCH_AREA            (2.0)   // corners that only touch
#define LEFT_EDGE             (52.0)  // a socket this near the left edge has its label on the right
#define NAME_BAND_WIDTH       (0.55)  // module-layout-rules.md rule 16
#define NAME_BAND_HEIGHT      (17.5)
#define NO_PLACE              (1.0e6)

typedef struct {
    uint32_t   listIndex;
    tRectangle socket;
    double     gap;
    uint32_t   row;
    bool       stacked;
} tLabelled;

typedef struct {
    tLabelled  label[MAX_LABELLED];
    uint32_t   labelCount;
    tRectangle obstacle[MAX_OBSTACLES];
    uint32_t   obstacleCount;
    tRectangle face;
} tFacePlan;

static uint8_t sPlace[MAX_CONNECTOR_ROWS];
static bool    sPlaced[MAX_CONNECTOR_ROWS];    // by the module's first row

bool connector_label_is_dial_link(const char * label) {
    return (label != NULL) && ((strcmp(label, "-") == 0) || (strcmp(label, "--") == 0));
}

double connector_label_gap(tConnectorType baseType) {
    bool canRing = (baseType == connectorTypeAudio) || (baseType == connectorTypeControl);

    return canRing ? (SIGNAL_RING_REACH + 1.0) : 2.0;
}

tRectangle connector_label_rectangle(tRectangle socket, tRectangle face, const char * label, double gap, tLabelLoc place) {
    double     width = get_text_width(label, STANDARD_TEXT_HEIGHT, eNoCache);
    tRectangle text  = {{0.0, socket.coord.y + ((socket.size.h - STANDARD_TEXT_HEIGHT) / 2.0)}, {width, STANDARD_TEXT_HEIGHT}};

    switch (place) {
        case labelLocLeft:
            text.coord.x = socket.coord.x - gap - width;
            break;

        case labelLocRight:
            text.coord.x = socket.coord.x + socket.size.w + gap;
            break;

        case labelLocDown:
        case labelLocUp:
        default:
        {
            double left  = face.coord.x + CAPTION_INSET;
            double right = face.coord.x + face.size.w - CAPTION_INSET - width;

            text.coord.x = fmax(left, fmin(right, socket.coord.x + ((socket.size.w - width) / 2.0)));
            text.coord.y = (place == labelLocDown) ? (socket.coord.y + socket.size.h + gap)
                           : (socket.coord.y - STANDARD_TEXT_HEIGHT - (gap - 2.0));
            break;
        }
    }
    return text;
}

static void add_obstacle(tFacePlan * plan, double x, double y, double w, double h) {
    if (plan->obstacleCount < MAX_OBSTACLES) {
        plan->obstacle[plan->obstacleCount++] = (tRectangle){{
                                                                 x, y
                                                             }, {
                                                                 w, h
                                                             }
        };
    }
}

static void add_caption(tFacePlan * plan, const char * text, double middle, double bottom) {
    if ((text != NULL) && (text[0] != '\0')) {
        double width = get_text_width(text, STANDARD_TEXT_HEIGHT, eNoCache) * TEXT_SPREAD;

        add_obstacle(plan, middle - (width / 2.0), bottom - STANDARD_TEXT_HEIGHT, width, STANDARD_TEXT_HEIGHT);
    }
}

// A button or a dial with the lines of text over it
static void add_control(tFacePlan * plan, tRectangle at, double xPercent, tParamType type, uint32_t range, const char ** strMap, const char * caption) {
    double middle = at.coord.x + (at.size.w / 2.0);
    double top    = at.coord.y;

    switch (type) {
        case paramTypeToggle:
        case paramTypeMenu:
        case paramTypeEnable:
        case paramTypePush:
        {
            double width = (strMap != NULL) ? largest_text_width(range, strMap, STANDARD_BUTTON_TEXT_HEIGHT, eNoCache) : at.size.w;

            middle = at.coord.x + (width / 2.0);
            width  = fmax(width + (2.0 * MODULE_BUTTON_GROW), MODULE_BUTTON_MIN_WIDTH);
            top   -= MODULE_BUTTON_GROW;
            add_obstacle(plan, middle - (width / 2.0), top - CLEARANCE, width, STANDARD_BUTTON_TEXT_HEIGHT + (2.0 * (MODULE_BUTTON_GROW + CLEARANCE)));
            add_caption(plan, caption, middle, top);
            break;
        }
        case paramTypeRadioEdit:
        {
            tRectangle group = radio_group_bounds(at.coord, range, xPercent);

            add_obstacle(plan, group.coord.x, group.coord.y, group.size.w, group.size.h);
            break;
        }
        case paramTypeBypass:
        case paramTypeSlider:
        case paramTypeCustomData:
            add_obstacle(plan, at.coord.x, at.coord.y, at.size.w, at.size.h);
            break;

        default:
            add_obstacle(plan, at.coord.x, top, at.size.w, at.size.w);
            add_caption(plan, "-00.0", middle, top);
            add_caption(plan, caption, middle, top - STANDARD_TEXT_HEIGHT);
            break;
    }
}

static void gather_obstacles(tFacePlan * plan, tModule * module) {
    add_obstacle(plan, plan->face.coord.x, plan->face.coord.y, plan->face.size.w * NAME_BAND_WIDTH, NAME_BAND_HEIGHT);

    uint32_t index = 0;

    for (uint32_t i = 0; i < array_size_param_location_list(); i++) {
        const tParamLocation * p = &paramLocationList[i];

        if ((p->moduleType == module->type) && !param_drawn_by_graph(module->type, index++)) {
            tRectangle at = centre_on_drawn_height(p->rectangle, p->anchor, param_drawn_height(p->rectangle, p->type));

            add_control(plan, adjust_rectangle(plan->face, at, p->anchor, module), p->rectangle.coord.x, p->type, p->range, p->strMap, p->label);
        }
    }

    for (uint32_t i = 0; i < array_size_mode_location_list(); i++) {
        const tModeLocation * m = &modeLocationList[i];

        if (m->moduleType == module->type) {
            tRectangle at = centre_on_drawn_height(m->rectangle, m->anchor, mode_drawn_height(m->rectangle, m->type));

            add_control(plan, adjust_rectangle(plan->face, at, m->anchor, module), m->rectangle.coord.x, m->type, m->range, m->strMap, m->label);
        }
    }

    for (uint32_t i = 0; i < array_size_led_location_list(); i++) {
        if (ledLocationList[i].moduleType == module->type) {
            tRectangle led = adjust_rectangle(plan->face, ledLocationList[i].rectangle, ledLocationList[i].anchor, module);

            add_obstacle(plan, led.coord.x, led.coord.y, led.size.w, led.size.h);
        }
    }

    for (uint32_t i = 0; i < array_size_volume_location_list(); i++) {
        if (volumeLocationList[i].moduleType == module->type) {
            tRectangle meter = adjust_rectangle(plan->face, volumeLocationList[i].rectangle, volumeLocationList[i].anchor, module);

            add_obstacle(plan, meter.coord.x, meter.coord.y, meter.size.w, meter.size.h);
        }
    }

    for (uint32_t i = 0; i < array_size_display_location_list(); i++) {
        if (displayLocationList[i].moduleType == module->type) {
            tRectangle box = adjust_rectangle(plan->face, displayLocationList[i].rectangle, displayLocationList[i].anchor, module);

            add_obstacle(plan, box.coord.x, box.coord.y, box.size.w, box.size.h);
        }
    }

    for (uint32_t i = 0; i < array_size_label_location_list(); i++) {
        if (labelLocationList[i].moduleType == module->type) {
            tRectangle text = adjust_rectangle(plan->face, labelLocationList[i].rectangle, labelLocationList[i].anchor, module);

            add_obstacle(plan, text.coord.x, text.coord.y, get_text_width(labelLocationList[i].text, STANDARD_TEXT_HEIGHT, eNoCache), STANDARD_TEXT_HEIGHT);
        }
    }

    const tGraphLocation * graph = NULL;

    for (uint32_t n = 0; (graph = find_graph_location_nth(module->type, n)) != NULL; n++) {
        tRectangle box = adjust_rectangle(plan->face, graph->rectangle, graph->anchor, module);

        add_obstacle(plan, box.coord.x, box.coord.y, box.size.w, box.size.h);
    }
}

static void gather_sockets(tFacePlan * plan, tModule * module) {
    for (uint32_t i = 0; i < array_size_connector_location_list(); i++) {
        const tConnectorLocation * c      = &connectorLocationList[i];

        if (c->moduleType != module->type) {
            continue;
        }
        tRectangle                 socket = adjust_rectangle(plan->face, c->rectangle, c->anchor, module);
        double                     gap    = connector_label_gap(c->type);
        double                     reach  = gap - 2.0;

        socket.size.h = socket.size.w;
        add_obstacle(plan, socket.coord.x - reach, socket.coord.y - reach, socket.size.w + (2.0 * reach), socket.size.h + (2.0 * reach));

        if ((c->label != NULL) && !connector_label_is_dial_link(c->label) && (plan->labelCount < MAX_LABELLED)) {
            tLabelled * l = &plan->label[plan->labelCount];

            *l = (tLabelled){
                .listIndex = i, .socket = socket, .gap = gap, .row = plan->labelCount
            };
            plan->labelCount++;
        }
    }
}

// Neighbours in a row share a number; two labelled sockets close together down a column are a stack
static void find_rows_and_stacks(tFacePlan * plan) {
    for (uint32_t a = 0; a < plan->labelCount; a++) {
        for (uint32_t b = 0; b < a; b++) {
            double dx = fabs(plan->label[a].socket.coord.x - plan->label[b].socket.coord.x);
            double dy = fabs(plan->label[a].socket.coord.y - plan->label[b].socket.coord.y);

            if ((dx < SAME_COLUMN) && (dy < STACK_PITCH)) {
                plan->label[a].stacked = true;
                plan->label[b].stacked = true;
            } else if ((dx >= SAME_COLUMN) && (dx < ROW_REACH) && (dy < ROW_HEIGHT)) {
                uint32_t from = plan->label[a].row;

                for (uint32_t c = 0; c < plan->labelCount; c++) {
                    if (plan->label[c].row == from) {
                        plan->label[c].row = plan->label[b].row;
                    }
                }
            }
        }
    }
}

// How much of the face's other contents a label would cover there
static double covered(const tFacePlan * plan, const tLabelled * l, tLabelLoc place) {
    tRectangle text  = connector_label_rectangle(l->socket, plan->face, connectorLocationList[l->listIndex].label, l->gap, place);
    double     total = 0.0;

    if (  (text.coord.y < plan->face.coord.y) || (text.coord.x < plan->face.coord.x)
       || ((text.coord.x + text.size.w) > (plan->face.coord.x + plan->face.size.w))
       || ((text.coord.y + text.size.h) > (plan->face.coord.y + plan->face.size.h))) {
        return NO_PLACE;
    }

    for (uint32_t i = 0; i < plan->obstacleCount; i++) {
        const tRectangle * o = &plan->obstacle[i];
        double             w = fmin(text.coord.x + text.size.w, o->coord.x + o->size.w) - fmax(text.coord.x, o->coord.x);
        double             h = fmin(text.coord.y + text.size.h, o->coord.y + o->size.h) - fmax(text.coord.y, o->coord.y);

        if ((w > 0.0) && (h > 0.0)) {
            total += w * h;
        }
    }

    return (total < TOUCH_AREA) ? 0.0 : total;
}

// Places a row's labels one after another, each clear of those before it, and says how much they cover between them
static double try_row(tFacePlan * plan, uint32_t row, tLabelLoc how) {
    double total = 0.0;

    for (uint32_t i = 0; i < plan->labelCount; i++) {
        tLabelled * l     = &plan->label[i];
        tLabelLoc   place = how;

        if (l->row != row) {
            continue;
        }

        if (how == labelLocLeft) {    // beside: to its left, but to its right at the left edge, unless the other side is clearer
            bool      atEdge = l->socket.coord.x < LEFT_EDGE;
            tLabelLoc usual  = atEdge ? labelLocRight : labelLocLeft;
            tLabelLoc other  = atEdge ? labelLocLeft : labelLocRight;

            place = (covered(plan, l, usual) <= covered(plan, l, other)) ? usual : other;
        } else if (l->stacked == true) {
            total += NO_PLACE;
        }
        total               += covered(plan, l, place);
        sPlace[l->listIndex] = (uint8_t)place;

        tRectangle  text  = connector_label_rectangle(l->socket, plan->face, connectorLocationList[l->listIndex].label, l->gap, place);

        add_obstacle(plan, text.coord.x, text.coord.y, text.size.w, text.size.h);
    }

    return total;
}

static void place_row(tFacePlan * plan, uint32_t row) {
    static const tLabelLoc kOrder[] = {labelLocUp, labelLocLeft, labelLocDown};
    uint32_t               before   = plan->obstacleCount;
    tLabelLoc              best     = labelLocUp;
    double                 least    = 0.0;

    for (uint32_t i = 0; i < ARRAY_SIZE(kOrder); i++) {
        double total = try_row(plan, row, kOrder[i]);

        plan->obstacleCount = before;

        if ((i == 0u) || (total < least)) {
            least = total;
            best  = kOrder[i];
        }
    }

    (void)try_row(plan, row, best);
}

// notes §1
static void place_labels(tModule * module, tRectangle face) {
    static tFacePlan plan;

    plan = (tFacePlan){
        .face = {{
                     0.0, 0.0
                 }, face.size}
    };
    gather_obstacles(&plan, module);
    gather_sockets(&plan, module);
    find_rows_and_stacks(&plan);

    for (uint32_t row = 0; row < plan.labelCount; row++) {
        place_row(&plan, row);
    }
}

tLabelLoc connector_label_place(tModule * module, tRectangle face, uint32_t listIndex) {
    uint32_t first = listIndex;

    while ((first > 0u) && (connectorLocationList[first - 1u].moduleType == module->type)) {
        first--;
    }

    if ((listIndex >= MAX_CONNECTOR_ROWS) || (first >= MAX_CONNECTOR_ROWS)) {
        return labelLocUp;
    }

    if (sPlaced[first] == false) {
        place_labels(module, face);
        sPlaced[first] = true;
    }
    return (tLabelLoc)sPlace[listIndex];
}
