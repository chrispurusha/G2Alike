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
// Notes: Docs/code-notes/topbarRender.c.md - "// notes §k" refers there.

// notes §1

#include <math.h>

// defs.h carries this application's palette and layout values
// TOP_BAR_HEIGHT on it. Including them the other way round leaves every RGB_* undefined.
#include "defs.h"
#include "synthlibDefs.h"
#include "sysIncludes.h"
#include "synthlibTypes.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "types.h"
#include "globalVars.h"
#include "dataBase.h"
#include "moduleResourcesAccess.h"
#include "paramCurves.h"
#include "topbarResourcesAccess.h"
#include "utils.h"
#include "graphics.h"
#include "topbarRender.h"
#include "frontPanel.h"
#include "palette.h"
#include "patchWrite.h"
#include "soundEngine.h"
#include "tips.h"

#define RESOURCE_FULL_PERCENT    (100.0)   // a resource at this share of the DSP is full
#define LEVELS_X                 (152.0)   // notes §7
#define LEVELS_Y                 (4.0)
#define LEVELS_W                 (84.0)
#define LEVELS_H                 (26.0)
#define LEVELS_COLOUR            {0.40, 0.95, 0.60}

// notes §9 - the bar's three rows and its groups
#define ROW_1_Y                  (7.0 + MENU_BAR_HEIGHT)
#define ROW_2_Y                  (34.0 + MENU_BAR_HEIGHT)
#define ROW_3_Y                  (61.0 + MENU_BAR_HEIGHT)
#define COLUMN_LABEL_Y           (4.0 + MENU_BAR_HEIGHT)   // over a dial, as the morph groups' names
#define COLUMN_LABEL_INSET       (3.0)
#define ROW_LABEL_DROP           (2.0)                     // a label beside a button, level with its text
#define ONLINE_X                 (20.0)
#define NOT_G2_X                 (382.0)
#define SELECT_LABEL_X           (252.0)
#define LOAD_LABEL_X             (449.0)
#define LOAD_CYCLES_X            (468.0)
#define LOAD_MEMORY_X            (514.0)
#define VIEW_LABEL_X             (572.0)
#define DIVIDER_TOP              (6.0 + MENU_BAR_HEIGHT)
#define DIVIDER_HEIGHT           (TOP_BAR_HEIGHT - 12.0)

static const double      gDividerX[] = {242.0, 442.0, 562.0, 690.0, 820.0};

static tSynthLibLevels * gTopBarLevels;

void top_bar_set_levels(tSynthLibLevels * levels) {
    gTopBarLevels = levels;
}

static void render_label(double x, double y, const char * text) {
    set_rgb_colour((tRgb)RGB_BLACK);
    render_text(mainArea, (tRectangle){{x, y}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, text);
}

// notes §9 - a dial with its name and value over it, drawn as a morph group's is
static void render_topbar_dial(tTopbarControlId id, const char * label, const char * value, uint32_t position, uint32_t range) {
    tCoord at = topbar_control_def(id)->coord;

    render_label(at.x - COLUMN_LABEL_INSET, COLUMN_LABEL_Y, label);
    gTopbarControls[id].rectangle = render_dial_with_text(mainArea, (tRectangle){at, {TOPBAR_DIAL_SIZE, TOPBAR_DIAL_SIZE}}, NULL, value,
                                                          STANDARD_TEXT_HEIGHT, position, range, 0, (tRgb)RGB_GREY_3);
}

// A groove: a dark line with a light one beside it
static void render_dividers(void) {
    for (uint32_t i = 0; i < ARRAY_SIZE(gDividerX); i++) {
        set_rgb_colour((tRgb)RGB_GREY_3);
        render_rectangle(mainArea, (tRectangle){{gDividerX[i], DIVIDER_TOP}, {1.0, DIVIDER_HEIGHT}});
        set_rgb_colour((tRgb)RGB_GREY_7);
        render_rectangle(mainArea, (tRectangle){{gDividerX[i] + 1.0, DIVIDER_TOP}, {1.0, DIVIDER_HEIGHT}});
    }
}

// *INDENT-OFF*
static const struct {
    tTopbarControlId first, last;
    const char *     name;       // NULL: what the button says
    const char *     help;
} kTopBarTips[] = {
    {topbarPaletteId,           topbarPaletteId,           NULL,            "Shows or hides the bar of modules below, to drag onto the patch."},
    {topbarFrontPanelId,        topbarFrontPanelId,        "Front panel",   "Shows the front panel of the keyboard in place of the modules, with its knobs, buttons and displays."},
    {topbarSignalLampsId,       topbarSignalLampsId,       "I/O lamps",     "Lights each jack on the modules by the signal passing through it."},
    {topbarPrevId,              topbarPrevId,              "Previous",      "Loads the file before this one in its folder."},
    {topbarNextId,              topbarNextId,              "Next",          "Loads the file after this one in its folder."},
    {topbarLoadId,              topbarLoadId,              NULL,            "Loads a patch or performance."},
    {topbarSlotAId,             topbarSlotDId,             "Slot",          "One of the four patches held at once. Click to see and edit this one; in a performance all four can play together."},
    {topbarVariation1Id,        topbarVariation8Id,        "Variation",     "One of eight sets of the patch's settings. Shift-click marks it, and edits then go to every marked one. Right-click copies it to another."},
    {topbarVariationInitId,     topbarVariationInitId,     "Init variation","A ninth set of settings, a plain starting point to go back to or to copy from."},
    {topbarPatchNameId,         topbarPatchNameId,         "Patch name",    "Click to type a new name. Return keeps it."},
    {topbarPatchTypeId,         topbarPatchTypeId,         "Patch type",    "The category the patch is filed under, such as bass or pad. It does not change the sound."},
    {topbarMonoPolyId,          topbarMonoPolyId,          "Voice mode",    "Poly plays chords. Mono plays one note at a time, and Legato does too, but without starting the envelopes again while keys overlap."},
    {topbarVoiceCountId,        topbarVoiceCountId,        NULL,            NULL},
    {topbarClockRunStopId,      topbarClockRunStopId,      "Master clock",  "Starts and stops the master clock that sequencers, LFOs and delays can follow. The R key does the same."},
    {topbarTempoDialId,         topbarTempoDialId,         NULL,            NULL},
    {topbarPatchVolumeId,       topbarPatchVolumeId,       NULL,            NULL},
    {topbarPerfModeId,          topbarPerfModeId,          "Mode",          "Patch mode plays the selected slot. Performance mode plays up to four slots together, layered or split across the keyboard."},
    {topbarPerfNameId,          topbarPerfNameId,          "Performance name","Click to type a new name. Return keeps it."},
    {topbarHideAllCablesId,     topbarHideAllCablesId,     "Hide cables",   "Hides every cable, leaving the modules clear to read. They still carry their signals."},
    {topbarTransparentCablesId, topbarTransparentCablesId, "Dim cables",    "Draws the cables see-through, so the controls beneath can be read."},
};
// *INDENT-ON*

// notes §10
static void voice_count_tip(void) {
    uint32_t asked = (gPatchDescr[gSlot].monoPoly == monoPolyPoly) ? ((uint32_t)gPatchDescr[gSlot].voiceCount + 1u) : 1u;
    uint32_t limit = sound_engine_voice_limit();
    uint32_t fits  = device_ready() ? gAssignedVoices[gSlot] : sound_engine_patch_voices(gSlot);
    char     value[8];
    char     what[256];
    size_t   used  = 0;

    snprintf(value, sizeof(value), "%u", (unsigned)asked);
    used = (size_t)snprintf(what, sizeof(what), "How many notes the patch asks to play at once.");

    if ((fits > 0u) && (fits < asked)) {
        used += (size_t)snprintf(what + used, sizeof(what) - used, device_ready() ? " Red: the G2 had room for %u." : " A G2 would have room for about %u.", (unsigned)fits);
    }

    if ((limit > 0u) && (limit < asked)) {
        snprintf(what + used, sizeof(what) - used, " This computer plays %u, its limit in Synth Settings.", (unsigned)limit);
    }
    tip_valued(gTopbarControls[topbarVoiceCountId].rectangle, "Voices", value, what);
}

static void top_bar_tips(void) {
    static const char * kCable[cableColourMax] = {"Red", "Blue", "Yellow", "Orange", "Green", "Purple", "White"};
    static const char * kUsual[cableColourMax] = {
        " Red usually carries audio.",                 " Blue usually carries control signals.", " Yellow usually carries logic signals.",
        " Orange usually carries fast logic signals.", "",                                       "", ""
    };
    char                name[40];
    char                what[160];

    for (uint32_t t = 0; t < ARRAY_SIZE(kTopBarTips); t++) {
        for (int i = (int)kTopBarTips[t].first; (kTopBarTips[t].help != NULL) && (i <= (int)kTopBarTips[t].last); i++) {
            const char * text = topbar_control_def((tTopbarControlId)i)->text;

            if (kTopBarTips[t].first != kTopBarTips[t].last) {
                snprintf(name, sizeof(name), "%s %s", kTopBarTips[t].name, text);
            } else {
                snprintf(name, sizeof(name), "%s", (kTopBarTips[t].name != NULL) ? kTopBarTips[t].name : text);
            }

            if ((i != (int)topbarPerfNameId) || (gGlobalSettings.perfMode == 1)) {
                tip_at(gTopbarControls[i].rectangle, name, kTopBarTips[t].help);
            }
        }
    }

    snprintf(name, sizeof(name), "%u BPM", gGlobalSettings.masterClock);
    tip_valued(gTopbarControls[topbarTempoDialId].rectangle, "Clock", name, "The master clock's tempo, for everything in the patch that is set to follow it.");
    voice_count_tip();
    tip_at(gTopbarControls[topbarPatchVolumeId].rectangle, "Patch volume", "How loud the whole patch is. Each variation keeps its own.");

    for (int c = 0; c < (int)cableColourMax; c++) {
        snprintf(name, sizeof(name), "%s cables", kCable[c]);
        snprintf(what, sizeof(what), "Shows or hides the cables of this colour. They carry their signals either way.%s", kUsual[c]);
        tip_at(gTopbarControls[(int)topbarCableColourToggle0Id + c].rectangle, name, what);
    }
}

void render_top_bar(void) {
    tRectangle  rectangle                           = {0};
    char        patchNameCopy[CLAVIA_NAME_SIZE + 1] = {0};
    char        buff[32]                            = {0};
    tCommsState commsState                          = gCommsState;
    char *      commsStateText                      = NULL;
    tRgb        commsStateColour                    = (tRgb)RGB_RED_7;
    tRgb        buttonBackgroundColour              = (tRgb)RGB_BACKGROUND_GREY;
    uint32_t    slot                                = gSlot;
    uint32_t    variation                           = gPatchDescr[slot].activeVariation;
    int         voiceCount                          = 0;
    bool        clockRunning                        = gGlobalSettings.masterClockRunning;
    uint64_t    txTime                              = gUsbTxTime;
    uint64_t    rxTime                              = gUsbRxTime;
    uint64_t    nowMs                               = (uint64_t)get_time_ms();
    bool        txActive                            = (txTime != 0) && ((nowMs - txTime) < COMMS_LAMP_MS);
    bool        rxActive                            = (rxTime != 0) && ((nowMs - rxTime) < COMMS_LAMP_MS);

    // Full width now. The strip on the right used to be reserved for the vertical scrollbar, which
    // ran the whole window height; the per-pane bars start at their pane's top edge, which is below
    // this, so nothing lives up here any more.
    tRectangle  bar                                 = {{0.0, MENU_BAR_HEIGHT}, {get_render_width() / gGlobalGuiScale, TOP_BAR_HEIGHT}};

    tip_cover(bar);
    render_bar_shaded(mainArea, bar, (tRgb)RGB_TOPBAR_GREY);   // notes §8

    // notes §7
    if ((gTopBarLevels != NULL) && sound_engine_active()) {
        synthlib_levels_draw((tRectangle){{LEVELS_X, LEVELS_Y + MENU_BAR_HEIGHT}, {LEVELS_W, LEVELS_H}}, gTopBarLevels, (tRgb)LEVELS_COLOUR);
    }
    render_dividers();
    render_label(SELECT_LABEL_X, ROW_1_Y + ROW_LABEL_DROP, "Slot");
    render_label(SELECT_LABEL_X, ROW_2_Y + ROW_LABEL_DROP, "Variation");
    render_label(SELECT_LABEL_X, ROW_3_Y + ROW_LABEL_DROP, "Voices");
    render_label(VIEW_LABEL_X, ROW_2_Y + ROW_LABEL_DROP, "Cables");

    COPY_STRING(patchNameCopy, gGlobalSettings.slot[slot].patchName);

    //patch_name_get(slot, patchNameCopy, sizeof(patchNameCopy));

    if (patchNameCopy[0] == '\0') {
        COPY_STRING(patchNameCopy, "---");
    }
    //set_rgb_colour((tRgb)RGB_BLACK);
    //render_text(mainArea, (tRectangle){{80, 43}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, "Patch Name");

    if (gPatchNameEdit.active && gPatchNameEdit.slot == slot) {
        // Show edit buffer with cursor at cursorPos
        char     displayBuf[CLAVIA_NAME_SIZE + 2] = {0};
        uint32_t cp                               = gPatchNameEdit.cursorPos;
        memcpy(displayBuf, gPatchNameEdit.buffer, cp);
        displayBuf[cp]                               = '|';
        memcpy(&displayBuf[cp + 1], &gPatchNameEdit.buffer[cp], strlen(gPatchNameEdit.buffer) - cp + 1);

        gTopbarControls[topbarPatchNameId].rectangle = draw_button(mainArea, (tRectangle){topbar_control_def(topbarPatchNameId)->coord, {get_text_width(LONGEST_PATCH_NAME, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, displayBuf, (tRgb)RGB_WHITE);
    } else {
        tRgb col = gTopbarControls[topbarPatchNameId].isPressed ? (tRgb)RGB_GREY_7 : (tRgb)RGB_BACKGROUND_GREY;
        gTopbarControls[topbarPatchNameId].rectangle = draw_button(mainArea, (tRectangle){topbar_control_def(topbarPatchNameId)->coord, {get_text_width(LONGEST_PATCH_NAME, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, patchNameCopy, col);
    }
    {
        const tTopbarControlDef * def = topbar_control_def(topbarPatchTypeId);
        tRgb                      col = gTopbarControls[topbarPatchTypeId].isPressed ? (tRgb)RGB_GREY_7 : (tRgb)RGB_BACKGROUND_GREY;
        gTopbarControls[topbarPatchTypeId].rectangle = draw_button(mainArea, (tRectangle){def->coord, {get_text_width("Sequencer", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, (char *)patchTypeStrMap[(gPatchDescr[slot].category < patchTypeUserMax) ? gPatchDescr[slot].category : 0], col);
    }
    {
        const tTopbarControlDef * def = topbar_control_def(topbarMonoPolyId);
        tRgb                      col = gTopbarControls[topbarMonoPolyId].isPressed ? (tRgb)RGB_GREY_7 : (tRgb)RGB_BACKGROUND_GREY;
        gTopbarControls[topbarMonoPolyId].rectangle = draw_button(mainArea, (tRectangle){def->coord, {get_text_width("Legato", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, (char *)monoPolyStrMap[(gPatchDescr[slot].monoPoly < monoPolyMax) ? gPatchDescr[slot].monoPoly : 0], col);
    }

    if (gPatchDescr[slot].monoPoly == monoPolyPoly) {
        voiceCount = gPatchDescr[slot].voiceCount + 1;
    } else {
        voiceCount = 1;
    }

    if ((gAssignedVoices[slot] == 0) || (gAssignedVoices[slot] == voiceCount)) {
        buttonBackgroundColour = (tRgb)RGB_BACKGROUND_GREY;
    } else {
        buttonBackgroundColour = (tRgb)RGB_RED_5;
    }

    // notes §10
    if ((sound_engine_voice_limit() > 0u) && ((uint32_t)voiceCount > sound_engine_voice_limit()) && (gAssignedVoices[slot] == 0)) {
        buttonBackgroundColour = (tRgb)RGB_ORANGE_2;
    }
    snprintf(buff, sizeof(buff), "%u", voiceCount);
    gTopbarControls[topbarVoiceCountId].rectangle = draw_button(mainArea, (tRectangle){topbar_control_def(topbarVoiceCountId)->coord, {get_text_width("XX", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, buff, buttonBackgroundColour);

    {
        tModuleKey volKey = {slot, (uint32_t)locationMorph, patchModuleVolume};
        tModule *  module = get_module(volKey);

        if (module != NULL) {
            // COMPUTED, not looked up - patch_volume_db() reproduces all 128 readings of the
            // printed scale, and the synth drops the decimal once the attenuation reaches 10 dB.
            double volumeDb = patch_volume_db((double)module->param[variation][VOLUME_LEVEL].value);

            snprintf(buff, sizeof(buff), (volumeDb <= -10.0) ? "%.0fdB" : "%.1fdB", volumeDb);
            render_topbar_dial(topbarPatchVolumeId, "Volume", buff, module->param[variation][VOLUME_LEVEL].value, 128);
        }
    }

    for (int i = 0; i < TOPBAR_STANDARD_BUTTON_COUNT; i++) {
        const tTopbarControlDef * def = topbar_control_def((tTopbarControlId)i);

        if (((i == (int)topbarPaletteId) || (i == (int)topbarSignalLampsId)) && front_panel_active()) {
            gTopbarControls[i].rectangle = (tRectangle){{
                                                            0.0, 0.0
                                                        }, {
                                                            0.0, 0.0
                                                        }
            };                                                                     // nothing to click
            continue;
        }
        rectangle = (tRectangle){
            def->coord, {
                get_text_width(def->text, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT
            }
        };

        switch (def->anchor) {
            case anchorTopRight:
            {
                rectangle.coord.x = (get_render_width() / gGlobalGuiScale) + def->coord.x;
                break;
            }
            default:
            {
                break;
            }
        }

        if (gTopbarControls[i].isPressed) {
            buttonBackgroundColour = (tRgb)RGB_GREY_7;
        } else {
            buttonBackgroundColour = gTopbarControls[i].colour;
        }

        // notes §2
        if (i == (int)topbarPaletteId) {
            buttonBackgroundColour = gTopbarControls[i].isPressed ? (tRgb)RGB_GREY_7
                                     : (palette_is_open() ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);
        }

        if (i == (int)topbarFrontPanelId) {
            buttonBackgroundColour = gTopbarControls[i].isPressed ? (tRgb)RGB_GREY_7
                                     : (front_panel_active() ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);
        }

        if (i == (int)topbarSignalLampsId) {
            buttonBackgroundColour = gTopbarControls[i].isPressed ? (tRgb)RGB_GREY_7
                                     : (gSignalMetersHidden ? (tRgb)RGB_BACKGROUND_GREY : (tRgb)RGB_GREEN_ON);
        }
        bool isVariation = (i >= (int)topbarVariation1Id) && (i <= (int)topbarVariationInitId);
        bool isLinked    = isVariation && variation_is_linked(slot, (uint32_t)i - (uint32_t)topbarVariation1Id);

        // notes §5 - from the slot's own variation, whoever changed it (a click, the G2, the engine's CtrlSend)
        if (isVariation && !gTopbarControls[i].isPressed) {
            buttonBackgroundColour = (((uint32_t)i - (uint32_t)topbarVariation1Id) == gPatchDescr[slot].activeVariation)
                                     ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY;
        }

        // notes §5 - and so with the slots
        if ((i >= (int)topbarSlotAId) && (i <= (int)topbarSlotDId) && !gTopbarControls[i].isPressed) {
            buttonBackgroundColour = (((uint32_t)i - (uint32_t)topbarSlotAId) == slot) ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY;
        }

        if ((i == (int)topbarPrevId) || (i == (int)topbarNextId)) {
            grow_next_button(16.0, 1.0);
        }

        if (isLinked && !gTopbarControls[i].isPressed) {
            bool isSelected = (((uint32_t)i - (uint32_t)topbarVariation1Id) == gPatchDescr[slot].activeVariation);

            gTopbarControls[i].rectangle = draw_button_split(mainArea, rectangle, def->text,
                                                             isSelected ? buttonBackgroundColour : (tRgb)RGB_ORANGE_2,
                                                             (tRgb)RGB_ORANGE_2);
        } else {
            gTopbarControls[i].rectangle = draw_button(mainArea, rectangle, def->text, buttonBackgroundColour);
        }
    }

#ifndef SYNTHLIB_PLUGIN_BUILD    // the plug-in has no G2 to be on or off line with
    commsStateColour = (tRgb)RGB_BACKGROUND_GREY;

    // The connection, not the load sequence — see gDeviceConnected in globalVars.h.
    switch (gDeviceConnected ? eCommsOnLine : commsState) {
        case eCommsOnLine:
            commsStateText   = "Online";
            commsStateColour = (tRgb)RGB_GREEN_7;
            break;
        default:
            commsStateText   = "Offline";
            break;
    }
    set_rgb_colour(commsStateColour);

    double onlineX = ONLINE_X;
    double onlineY = ROW_1_Y;
    double onlineW = get_text_width("Offline", STANDARD_BUTTON_TEXT_HEIGHT, eCache);

    // Tx (top) / Rx (bottom) activity as two blank boxes stacked to the right of Online, each roughly
    // half its height with a gap between, so Rx's bottom lines up with Online's bottom.
    double txrxGap = 3.0;
    double boxH    = (STANDARD_BUTTON_TEXT_HEIGHT - txrxGap) / 2.0;
    double boxW    = boxH; // square
    double txrxX   = onlineX + onlineW + 6.0;

    rectangle = (tRectangle){{
                                 onlineX, onlineY
                             }, {
                                 onlineW, STANDARD_BUTTON_TEXT_HEIGHT
                             }
    };
    (void)draw_button(mainArea, rectangle, commsStateText, commsStateColour);
    tip_at(rectangle, commsStateText, "Online while a G2 is connected over USB: edits then go to it at once. Offline, patches are edited and played here.");
    tip_at((tRectangle){{txrxX, onlineY}, {boxW, boxH}}, "Sending", "Lights while data goes to the G2.");
    tip_at((tRectangle){{txrxX, onlineY + boxH + txrxGap}, {boxW, boxH}}, "Receiving", "Lights while data comes from the G2.");
    draw_button(mainArea, (tRectangle){{txrxX, onlineY}, {boxW, boxH}}, "", txActive ? (tRgb)RGB_GREEN_7 : (tRgb)RGB_BACKGROUND_GREY);
    draw_button(mainArea, (tRectangle){{txrxX, onlineY + boxH + txrxGap}, {boxW, boxH}}, "", rxActive ? (tRgb)RGB_GREEN_7 : (tRgb)RGB_BACKGROUND_GREY);
#else
    (void)commsState;
    (void)commsStateText;
    (void)commsStateColour;
    (void)txActive;
    (void)rxActive;
#endif // SYNTHLIB_PLUGIN_BUILD

    // notes §3

    for (int i = 0; i < cableColourMax; i++) {
        bool                      visible  = gPatchDescr[slot].visible[i];
        tTopbarControlId          toggleId = (tTopbarControlId)((int)topbarCableColourToggle0Id + i);
        tRgb                      colour   = gTopbarControls[toggleId].isPressed ? (tRgb)RGB_GREY_7 : gCableColourMap[i];
        const tTopbarControlDef * def      = topbar_control_def(toggleId);

        gTopbarControls[toggleId].rectangle = draw_button(mainArea, (tRectangle){def->coord, {get_text_width("X", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                          visible ? "X" : " ", colour);
    }

    bool hideAll = gCablesHideAll;
    bool transp  = gCablesTransparent;

    {
        const tTopbarControlDef * def = topbar_control_def(topbarHideAllCablesId);
        tRgb                      col = gTopbarControls[topbarHideAllCablesId].isPressed ? (tRgb)RGB_GREY_7 : (hideAll ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);
        gTopbarControls[topbarHideAllCablesId].rectangle = draw_button(mainArea,
                                                                       (tRectangle){def->coord, {get_text_width(def->text, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                                       def->text, col);
    }
    {
        const tTopbarControlDef * def = topbar_control_def(topbarTransparentCablesId);
        tRgb                      col = gTopbarControls[topbarTransparentCablesId].isPressed ? (tRgb)RGB_GREY_7 : (transp ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);
        gTopbarControls[topbarTransparentCablesId].rectangle = draw_button(mainArea,
                                                                           (tRectangle){def->coord, {get_text_width(def->text, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                                           def->text, col);
    }

    snprintf(buff, sizeof(buff), "%u BPM", gGlobalSettings.masterClock);
    render_topbar_dial(topbarTempoDialId, "Clock", buff, gGlobalSettings.masterClock >= 30 ? gGlobalSettings.masterClock - 30 : 0, 211);
    {
        tRgb clockCol = gTopbarControls[topbarClockRunStopId].isPressed ? (tRgb)RGB_GREY_7 : (clockRunning ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_BACKGROUND_GREY);
        gTopbarControls[topbarClockRunStopId].rectangle = draw_button(mainArea, (tRectangle){topbar_control_def(topbarClockRunStopId)->coord, {get_text_width("Stopped", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}}, (char *)(clockRunning ? "Running" : "Stopped"), clockCol);
    }

    if (gGlobalSettings.perfMode == 1) {
        snprintf(buff, sizeof(buff), "Perf Mode");
    } else {
        snprintf(buff, sizeof(buff), "Patch Mode");
    }
    {
        tRgb perfModeCol = gTopbarControls[topbarPerfModeId].isPressed ? (tRgb)RGB_GREY_7 : (tRgb)RGB_BACKGROUND_GREY;
        gTopbarControls[topbarPerfModeId].rectangle = draw_button(mainArea,
                                                                  (tRectangle){topbar_control_def(topbarPerfModeId)->coord, {get_text_width("Patch Mode", STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                                  buff, perfModeCol);
    }

    if (gGlobalSettings.perfMode == 1) {
        char perfNameDisplay[CLAVIA_NAME_SIZE + 2] = {0};

        if (gPerfNameEdit.active) {
            uint32_t cp = gPerfNameEdit.cursorPos;
            memcpy(perfNameDisplay, gPerfNameEdit.buffer, cp);
            perfNameDisplay[cp]                         = '|';
            memcpy(&perfNameDisplay[cp + 1], &gPerfNameEdit.buffer[cp], strlen(gPerfNameEdit.buffer) - cp + 1);
            gTopbarControls[topbarPerfNameId].rectangle = draw_button(mainArea,
                                                                      (tRectangle){topbar_control_def(topbarPerfNameId)->coord, {get_text_width(LONGEST_PATCH_NAME, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                                      perfNameDisplay, (tRgb)RGB_WHITE);
        } else {
            tRgb perfNameCol = gTopbarControls[topbarPerfNameId].isPressed ? (tRgb)RGB_GREY_7 : (tRgb)RGB_BACKGROUND_GREY;
            // Under the name lock, as in moduleGraphics.c: the USB thread can be writing perfName
            // while this draws it. The ternary is evaluated once — COPY_STRING resolves both
            // operands into locals before taking the lock (see defs.h).
            COPY_STRING(perfNameDisplay, gGlobalSettings.perfName[0] ? gGlobalSettings.perfName : "---");
            gTopbarControls[topbarPerfNameId].rectangle = draw_button(mainArea,
                                                                      (tRectangle){topbar_control_def(topbarPerfNameId)->coord, {get_text_width(LONGEST_PATCH_NAME, STANDARD_BUTTON_TEXT_HEIGHT, eCache), STANDARD_BUTTON_TEXT_HEIGHT}},
                                                                      perfNameDisplay, perfNameCol);
        }
    }
    // notes §6 - while any slot holds what the G2 cannot play, say so
    {
        bool engineOnly = false;

        for (uint32_t s = 0; (s < MAX_SLOTS) && (engineOnly == false); s++) {
            engineOnly = slot_shows_not_g2(s);
        }

        if (engineOnly) {
            set_rgb_colour((tRgb)RGB_RED_7);
            render_text(mainArea, (tRectangle){{NOT_G2_X, ROW_1_Y + ROW_LABEL_DROP}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, "Not G2");
            tip_at((tRectangle){{NOT_G2_X, ROW_1_Y + ROW_LABEL_DROP}, {get_text_width("Not G2", STANDARD_TEXT_HEIGHT, eCache), STANDARD_TEXT_HEIGHT}}, "Not G2",
                   "Something here, such as a Sampler or a high output number, plays only in this program. The G2 is sent the rest of the patch without it.");
            set_rgb_colour((tRgb)RGB_BLACK);
        }
    }
    {
        double       valW      = get_text_width("XX.X%", STANDARD_BUTTON_TEXT_HEIGHT, eCache);

        render_label(LOAD_CYCLES_X, ROW_1_Y + ROW_LABEL_DROP, "Cycles");
        render_label(LOAD_MEMORY_X, ROW_1_Y + ROW_LABEL_DROP, "Mem");
        render_label(LOAD_LABEL_X, ROW_2_Y + ROW_LABEL_DROP, "VA");
        render_label(LOAD_LABEL_X, ROW_3_Y + ROW_LABEL_DROP, "FX");

        // notes §11 - a share of one DSP: the G2's own figures, or with no G2 the same sums done here
        bool         reported  = device_ready();
        double       values[4] = {
            gResourceAlloc[slot].cycles[locationVa], gResourceAlloc[slot].cycles[locationFx],
            gResourceAlloc[slot].mem[locationVa],    gResourceAlloc[slot].mem[locationFx]
        };

        if (reported == false) {
            sound_engine_patch_load(slot, (uint32_t)locationVa, &values[0], &values[2]);
            sound_engine_patch_load(slot, (uint32_t)locationFx, &values[1], &values[3]);
        }
        const tCoord at[4]     = {{LOAD_CYCLES_X, ROW_2_Y}, {LOAD_CYCLES_X, ROW_3_Y}, {LOAD_MEMORY_X, ROW_2_Y}, {LOAD_MEMORY_X, ROW_3_Y}};

        for (uint32_t r = 0; r < 4u; r++) {
            static const char * kLoad[4] = {"Cycles, Voice Area", "Cycles, FX Area", "Memory, Voice Area", "Memory, FX Area"};

            snprintf(buff, sizeof(buff), (values[r] < 99.95) ? "%.1f%%" : "%.0f%%", values[r]);
            tip_valued((tRectangle){at[r], {valW, STANDARD_BUTTON_TEXT_HEIGHT}}, kLoad[r], buff,
                       reported ? ((r < 2u) ? "How much of the G2's processing power the patch takes. At 100% or more it turns red, and the patch does not fit."
                                            : "How much of the G2's memory the patch takes. At 100% or more it turns red, and the patch does not fit.")
                                : ((r < 2u) ? "How much of a G2's processing power the patch would take, worked out here. Over 100% it still plays on this computer, but not on a G2."
                                            : "How much of a G2's memory the patch would take, worked out here. Over 100% it still plays on this computer, but not on a G2."));
            draw_button(mainArea, (tRectangle){at[r], {valW, STANDARD_BUTTON_TEXT_HEIGHT}}, buff,
                        (values[r] >= RESOURCE_FULL_PERCENT) ? (tRgb)RGB_RED_5 : (tRgb)RGB_BACKGROUND_GREY);
        }
    }
    top_bar_tips();
}

// notes §4
uint32_t comms_lamp_state(void) {
    uint64_t nowMs = (uint64_t)get_time_ms();
    uint64_t tx    = gUsbTxTime;
    uint64_t rx    = gUsbRxTime;
    uint32_t state = 0;

    if ((tx != 0) && ((nowMs - tx) < COMMS_LAMP_MS)) {
        state |= 1u;
    }

    if ((rx != 0) && ((nowMs - rx) < COMMS_LAMP_MS)) {
        state |= 2u;
    }
    return state;
}

// Is either activity lamp currently lit? Used only by do_graphics_loop() to decide how long to
// wait: while one is lit the loop needs to come back when it is due to expire, so the lamp can be
// drawn going out. When neither is lit there is nothing to time and the loop can sleep properly.
bool comms_lamps_lit(void) {
    return comms_lamp_state() != 0;
}
