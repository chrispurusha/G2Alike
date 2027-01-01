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
// Notes: Docs/code-notes/frontPanel.c.md - "// notes §k" refers there.

// notes §1

#ifdef __cplusplus
extern "C" {
#endif

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <strings.h>
#include "defs.h"           // this application's values for the shared defs
#include "frontPanel.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "types.h"
#include "dataBase.h"
#include "globalVars.h"
#include "menus.h"
#include "misc.h"
#include "perfSettingsResources.h"
#include "moduleGraphics.h"
#include "moduleResourcesAccess.h"
#include "paramCurves.h"
#include "paramPages.h"
#include "protocol.h"
#include "renderParams.h"
#include "undo.h"
#include "utilsGraphics.h"
#include "clickRegion.h"
#include "geometry.h"
#include "inputState.h"
#include "utils.h"
#include "prefs.h"
#include "canvasDrag.h"
#include "palette.h"
#include "selection.h"
#include "mouseTopbar.h"
#include "msgQueue.h"
#include "slotSets.h"
#include "soundEngine.h"
#include "virtualKeyboard.h"
#include "tips.h"

// notes §14 - the layout, in units of the instrument's own panel, scaled to the area
#define FP_WIDE               (6680.0)    // the whole instrument, 37 keys at their own width
#define FP_NARROW             (4910.0)    // as little as its controls take, the keys squeezed under them
#define FP_TALL               (2300.0)    // down to the foot of the wheels; the keys may run off the bottom
#define FP_SMALLEST           (0.1837)    // the scale below which it is narrowed instead
#define FP_LABEL              (41.0)      // printed text
#define FP_BUTTON_W           (160.0)
#define FP_BUTTON_H           (76.0)
#define FP_LED                (17.0)      // a radius
#define FP_RING               (132.0)     // the LED ring's housing, a radius
#define FP_CAP                (68.0)
#define FP_DIAL               (196.0)
#define FP_RING_LEDS          (15)
#define FP_RING_HALF          (140.0)     // degrees from its top to either end
#define FP_DISPLAY_W          (590.0)     // with its bezel
#define FP_DISPLAY_H          (206.0)
#define FP_BEZEL              (13.0)
#define FP_DISPLAY_LINES      (3)
#define FP_DOUBLE_PRESS_MS    (400.0)
#define FP_MESSAGE_MS         (1800.0)
#define FP_STICK_TRAVEL       (100.0)     // each way
#define FP_WHEEL_TRAVEL       (420.0)
#define FP_DIAL_STEP          (9.0)       // of the pointer, for a step of the rotary dial
#define FP_KEYS               (37)
#define FP_KEYS_FIRST         (48)        // the leftmost, a C, with Octave Shift in the middle
#define FP_KEYS_WHITE         (22)
#define FP_KEYS_LEFT          (1091.0)
#define FP_KEYS_TOP           (1359.0)
#define FP_KEY_W              (251.4)
#define FP_KEY_LONG           (5.95)      // white key widths
#define FP_POSITIONS          (NUM_KNOBS_PER_BANK)

// notes §13
static const tRgb        kCasingColour                    = {0.86, 0.16, 0.19};
static const tRgb        kCasingLight                     = {0.91, 0.28, 0.29};
static const tRgb        kCasingDark                      = {0.66, 0.11, 0.15};
static const tRgb        kFrameColour                     = {0.20, 0.21, 0.29}; // the navy surround
static const tRgb        kPanelColour                     = {0.53, 0.57, 0.62}; // the control area
static const tRgb        kStripColour                     = {0.45, 0.49, 0.54}; // the darker strips on it
static const tRgb        kMorphColour                     = {0.92, 0.66, 0.31}; // where a morph takes a knob
static const tRgb        kStoreColour                     = {0.90, 0.24, 0.20};
static const tRgb        kShiftColour                     = {0.74, 0.74, 0.76};
static const tRgb        kBezelColour                     = {0.07, 0.07, 0.08};
static const tRgb        kDisplayColour                   = {0.57, 0.80, 0.09}; // the LCDs
static const tRgb        kLedLit                          = {1.00, 0.29, 0.21};
static const tRgb        kLedOff                          = {0.30, 0.09, 0.09};
static const tRgb        kSegmentOff                      = {0.31, 0.31, 0.32};
static const tRgb        kButtonColour                    = {0.165, 0.165, 0.175};
static const tRgb        kPanelText                       = {0.17, 0.18, 0.27}; // printed in the frame's navy, or in white
static const tRgb        kWheelColour                     = {0.62, 0.62, 0.64};
static const tRgb        kStickColour                     = {0.86, 0.58, 0.30};

static const char *const kRowLabel[NUM_PARAM_PAGES]       = {"A", "B", "C", "D", "E"};
static const char *const kRowName[NUM_PARAM_PAGES]        = {"Osc", "LFO", "Env", "Filter", "Effect"};
static double            sScale = 1.0, sLeft = 0.0, sTop = 0.0;  // notes §14 - set as each frame begins

static const char *const kColumnLabel[NUM_BANKS_PER_PAGE] = {"1", "2", "3"};
static const char *const kSlotLabel[MAX_SLOTS]            = {"A", "B", "C", "D"};

// ─── Patch settings ──────────────────────────────────────────────────────────

// notes §4
typedef enum {
    eSettingModule = 0,     // a hidden locationMorph module's param, in the active variation (notes §4)
    eSettingClock,
    eSettingClockRun,
    eSettingVoices,
    eSettingMonoPoly,
} tSettingKind;

typedef struct {
    tSettingKind        kind;
    uint32_t            moduleIndex;
    uint32_t            param;
    uint32_t            minimum;
    uint32_t            count;        // values from minimum
    const char *const * names;        // one per value, or NULL to use the format
    const char *        format;       // printf of (value + offset)
    int32_t             offset;
} tSetting;

typedef struct {
    const char * title;
    tSetting     knob;
    tSetting     button;
} tSettingPair;

static const char *const  kOffOn[]                = {"Off", "On"};
static const char *const  kStopRun[]              = {"Stop", "Run"};
static const char *const  kArpRate[]              = {"1/8", "1/8T", "1/16", "1/16T"};
static const char *const  kArpDir[]               = {"Up", "Down", "Up+Dn", "Random"};
static const char *const  kArpRange[]             = {"1 Oct", "2 Oct", "3 Oct", "4 Oct"};
static const char *const  kVibSource[]            = {"Off", "AfTouch", "Wheel"};
static const char *const  kGlideMode[]            = {"Off", "Normal", "Auto"};
static const char *const  kVolumeMute[]           = {"Muted", "On"};

// notes §5
static const tSettingPair kSettings[FP_POSITIONS] = {
    {
        "Master Clock",{eSettingClock,                                          0,             0, 30, 211, NULL,                       "%d BPM",  0},
        {
            eSettingClockRun, 0, 0, 0, 2, kStopRun, NULL, 0
        }
    },
    {
        "Voices",{eSettingVoices,                                         0,             0,  0,  32, NULL,                       "%d",      1},
        {
            eSettingMonoPoly, 0, 0, 0, monoPolyMax, monoPolyStrMap, NULL, 0
        }
    },
    {
        "Arpeggiator",{eSettingModule,                    patchModuleArpeggiator, ARP_SPEED,      0,   4, kArpRate,                   NULL,      0},
        {
            eSettingModule, patchModuleArpeggiator, ARP_ON_OFF, 0, 2, kOffOn, NULL, 0
        }
    },
    {
        "Arp Dir/Range",{eSettingModule,                    patchModuleArpeggiator, ARP_DIRECTION,  0,   4, kArpDir,                    NULL,      0},
        {
            eSettingModule, patchModuleArpeggiator, ARP_OCTAVES, 0, 4, kArpRange, NULL, 0
        }
    },
    {
        "Vibrato",{eSettingModule,                    patchModuleVibrato,     VIBRATO_DEPTH,  0, 101, NULL,                       "%d cnt",  0},
        {
            eSettingModule, patchModuleVibrato, VIBRATO_MOD, 0, 3, kVibSource, NULL, 0
        }
    },
    {
        "Glide",{eSettingModule,                    patchModuleGlide,       GLIDE_SPEED,    0, 128, patch_settings_glideStrMap, NULL,      0},
        {
            eSettingModule, patchModuleGlide, GLIDE_TYPE, 0, 3, kGlideMode, NULL, 0
        }
    },
    {
        "Bend",{eSettingModule,                    patchModuleBend,        BEND_RANGE,     0,  24, NULL,                       "%d semi", 1},
        {
            eSettingModule, patchModuleBend, BEND_ON_OFF, 0, 2, kOffOn, NULL, 0
        }
    },
    {
        "Patch Level",{eSettingModule,                    patchModuleVolume,      VOLUME_LEVEL,   0, 128, NULL,                       NULL,      0},
        {
            eSettingModule, patchModuleVolume, VOLUME_MUTE, 0, 2, kVolumeMute, NULL, 0
        }
    },
};

// The OCTAVE SHIFT buttons' - notes §14
static const tSetting     kOctaveShift = {eSettingModule, patchModuleSustain, OCTAVE_SHIFT, 0, 5, NULL, NULL, 0};

static tModule * setting_module(const tSetting * setting, uint32_t slot) {
    return get_module_slot(slot, (uint32_t)locationMorph, setting->moduleIndex);
}

// Patch settings are per variation (sound-engine-reference §63a): the one being played
static uint32_t setting_variation(const tSetting * setting, uint32_t slot) {
    (void)setting;

    return patch_settings_variation(slot);
}

static uint32_t setting_value(const tSetting * setting, uint32_t slot) {
    switch (setting->kind) {
        case eSettingClock:     return gGlobalSettings.masterClock;

        case eSettingClockRun:  return gGlobalSettings.masterClockRunning;

        case eSettingVoices:    return gPatchDescr[slot].voiceCount;

        case eSettingMonoPoly:  return gPatchDescr[slot].monoPoly;

        default:
        {
            tModule * module = setting_module(setting, slot);

            return (module != NULL) ? module->param[setting_variation(setting, slot)][setting->param].value : setting->minimum;
        }
    }
}

// Sets it locally and sends it; the undo is the caller's, once per gesture
static void setting_set(const tSetting * setting, uint32_t slot, uint32_t value) {
    switch (setting->kind) {
        case eSettingClock:
            gGlobalSettings.masterClock        = (uint8_t)value;
            send_master_clock_bpm(value);
            break;

        case eSettingClockRun:
            gGlobalSettings.masterClockRunning = (uint8_t)value;
            send_master_clock_run(value);
            break;

        case eSettingVoices:
            gPatchDescr[slot].voiceCount       = (uint8_t)value;
            send_patch_descr_update(slot);
            break;

        case eSettingMonoPoly:
            gPatchDescr[slot].monoPoly         = (uint8_t)value;
            send_patch_descr_update(slot);
            break;

        case eSettingModule:
        default:
        {
            tModule * module    = setting_module(setting, slot);
            uint32_t  variation = setting_variation(setting, slot);

            if (module == NULL) {
                return;
            }
            set_param_value(module, variation, setting->param, (uint8_t)value);

            send_param_value(slot, module->key, setting->param, variation, value);
            break;
        }
    }
}

static void setting_push_undo(const tSetting * setting, uint32_t slot, uint32_t oldValue, uint32_t newValue) {
    if (oldValue == newValue) {
        return;
    }

    switch (setting->kind) {
        case eSettingVoices:
            undo_push_patch_descr(slot, UNDO_PATCH_DESCR_VOICE_COUNT, (uint8_t)oldValue, (uint8_t)newValue);
            break;

        case eSettingMonoPoly:
            undo_push_patch_descr(slot, UNDO_PATCH_DESCR_MONO_POLY, (uint8_t)oldValue, (uint8_t)newValue);
            break;

        case eSettingModule:
        {
            tModuleKey key = {slot, (uint32_t)locationMorph, setting->moduleIndex};

            undo_push_param_change(key, setting->param, setting_variation(setting, slot), oldValue, newValue);
            break;
        }

        case eSettingClock:
            undo_push_tempo((uint8_t)oldValue, (uint8_t)newValue);
            break;

        default:
            break;     // the clock's Run/Stop is a transport, not an edit
    }
}

static void setting_text(const tSetting * setting, uint32_t value, char * out, size_t outSize) {
    uint32_t index = (value >= setting->minimum) ? (value - setting->minimum) : 0u;

    if (index >= setting->count) {
        index = setting->count - 1u;
    }

    if (setting->names != NULL) {
        snprintf(out, outSize, "%s", setting->names[index]);
    } else if (setting->format != NULL) {
        snprintf(out, outSize, setting->format, (int)value + setting->offset);
    } else {
        // only the patch Level has neither
        double db = patch_volume_db((double)value);

        snprintf(out, outSize, (db <= -10.0) ? "%.0f dB" : "%.1f dB", db);
    }
}

// ─── State ───────────────────────────────────────────────────────────────────

// notes §9 - one drag for both kinds of panel knob: a patch setting, or an assigned parameter that
// the canvas does not drag (a switch or a list), which the G2's knob steps through
typedef struct {
    bool        active;
    bool        isParam;
    bool        moved;
    uint32_t    position;
    uint32_t    slot;
    tKnobTarget target;       // isParam
    uint32_t    variation;    // isParam
    uint32_t    minimum;
    uint32_t    count;
    uint32_t    startValue;
    double      unitAccum;
    tRectangle  rect;
} tPanelDrag;

static tPanelDrag sDrag;
static double     sLastSettingsPress = 0.0;

// notes §15 - the performance controls: played, not edited, so none of it is undone
typedef enum {
    ePlayStick = 0,
    ePlayWheel,
    ePlayGlobalWheel1,
    ePlayGlobalWheel2,
    ePlayCtrlPedal,
    ePlaySustain,
    ePlayDial,              // the rotary dial, by steps
} tPlayControl;

typedef struct {
    bool         active;
    tPlayControl control;
    int32_t      steps;      // ePlayDial: taken so far
    tCoord       start;
    double       startValue;
} tPlayDrag;

static tPlayDrag sPlay;

// notes §16 - where a panel button was pressed, until it is let go
#define NOT_HELD    ((tCoord){-1.0, -1.0})
static tCoord    sHeldAt = {-1.0, -1.0};

static void button_held(tCoord coord, eClickPhase phase) {
    sHeldAt = (phase == eClickPress) ? coord : NOT_HELD;
    synthlib_request_redraw();
}

// The panel's plain buttons, one handler for all
typedef enum {
    ePanelSlot = 0,
    ePanelVariation,
    ePanelMorph,
    ePanelPerfMode,
    ePanelOctave,           // index 0 down, 1 up
    ePanelSystem,
    ePanelPatch,
    ePanelStore,
    ePanelNavigate,         // index: how far through the files, plus 100
    ePanelLoad,
    ePanelSplit,
    ePanelHold,
    ePanelCopy,
    ePanelShift,
    ePanelNothing,          // the instrument's, with nothing here for it to do
} tPanelAction;

typedef struct {
    tPanelAction action;
    uint32_t     index;
} tPanelButtonCtx;

// The click-region user data: stable addresses, one per control
static uint32_t   sKnobCtx[FP_POSITIONS];
static uint32_t   sButtonCtx[FP_POSITIONS];
static uint32_t   sRowCtx[NUM_PARAM_PAGES];
static uint32_t   sColumnCtx[NUM_BANKS_PER_PAGE];
static tRectangle sButtonRect[FP_POSITIONS];

bool front_panel_active(void) {
    return gFrontPanelMode;
}

void front_panel_set_active(bool on) {
    if (on && !gFrontPanelMode) {
        selection_clear();    // notes §6
        stop_dragging();
    }
    bool changed = (gFrontPanelMode != on);
    gFrontPanelMode = on;

    if (changed) {
        palette_visibility_changed();
    }
    synthlib_request_redraw();
}

void front_panel_toggle(void) {
    front_panel_set_active(!gFrontPanelMode);
#ifndef SYNTHLIB_PLUGIN_BUILD
    prefs_set_int(PREF_KEY_FRONT_PANEL, gFrontPanelMode ? 1 : 0);
#endif
}

void front_panel_load_preference(void) {
    gFrontPanelMode = (prefs_get_int(PREF_KEY_FRONT_PANEL, 0) != 0);
}

static uint32_t view_pages_index(void) {
    return (gFrontPanelView == eFrontPanelGlobal) ? 1u : 0u;
}

static uint32_t knob_index(uint32_t position) {
    uint32_t pages = view_pages_index();

    return (((gFrontPanelPage[pages] * NUM_BANKS_PER_PAGE) + gFrontPanelBank[pages]) * NUM_KNOBS_PER_BANK) + position;
}

static tKnobTarget position_target(uint32_t position) {
    return param_pages_knob_target(gFrontPanelView == eFrontPanelGlobal, (uint32_t)gSlot % MAX_SLOTS, knob_index(position));
}

// The G2 puts a button assignment on the button under the knob - notes §2
static bool position_is_button(uint32_t position) {
    uint32_t index = knob_index(position);

    if (gFrontPanelView == eFrontPanelGlobal) {
        return gGlobalKnobArray[index].isLed != 0u;
    }
    return gKnobArray[(uint32_t)gSlot % MAX_SLOTS].knob[index].isLed != 0u;
}

// ─── Click handlers ──────────────────────────────────────────────────────────

static uint32_t drag_value(void) {
    if (sDrag.isParam) {
        tModule * module = get_module(sDrag.target.key);

        return (module != NULL) ? module->param[sDrag.variation][sDrag.target.paramIndex].value : 0u;
    }
    return setting_value(&kSettings[sDrag.position].knob, sDrag.slot);
}

static void drag_set(uint32_t value) {
    if (!sDrag.isParam) {
        setting_set(&kSettings[sDrag.position].knob, sDrag.slot, value);
        return;
    }
    tModule * module = get_module(sDrag.target.key);

    if (module == NULL) {
        return;
    }
    set_param_value(module, sDrag.variation, sDrag.target.paramIndex, (uint8_t)value);
    send_param_value(sDrag.target.key.slot, sDrag.target.key, sDrag.target.paramIndex, sDrag.variation, value);
}

// The undo for the whole gesture; a parameter knob pressed and released without moving acts as a
// click on its canvas widget would (notes §9)
static void finish_drag(bool clicked, tCoord coord) {
    if (!sDrag.active) {
        return;
    }
    sDrag.active = false;

    if (sDrag.isParam) {
        if (sDrag.moved) {
            undo_push_param_change(sDrag.target.key, sDrag.target.paramIndex, sDrag.variation, sDrag.startValue, drag_value());
            send_param_value_to_links(sDrag.target.key.slot, sDrag.target.key, sDrag.target.paramIndex, sDrag.variation, drag_value());
        } else if (clicked) {
            (void)param_pages_release_target(&sDrag.target, coord);
        }
        return;
    }
    setting_push_undo(&kSettings[sDrag.position].knob, sDrag.slot, sDrag.startValue, drag_value());
}

static void begin_drag(void) {
    sDrag.active     = true;
    sDrag.moved      = false;
    sDrag.unitAccum  = 0.0;
    sDrag.startValue = drag_value();
    click_region_capture_rect(&sDrag.rect);

    if (synthlib_dial_mode() != eDialModeRotary) {
        canvas_drag_begin();
    }
}

static void param_knob_click(tCoord coord, eClickPhase phase, void * userData) {
    uint32_t position = *(const uint32_t *)userData;

    if (phase == eClickPress) {
        sDrag.isParam   = true;
        sDrag.position  = position;
        sDrag.target    = position_target(position);

        if (!sDrag.target.assigned) {
            return;
        }
        sDrag.variation = gPatchDescr[sDrag.target.key.slot].activeVariation;
        sDrag.minimum   = 0u;
        sDrag.count     = paramLocationList[sDrag.target.paramRef].range;
        begin_drag();
    } else if ((phase == eClickRelease) || (phase == eClickReleaseOutside)) {
        finish_drag(phase == eClickRelease, coord);
    }
    synthlib_request_redraw();
}

static void setting_knob_click(tCoord coord, eClickPhase phase, void * userData) {
    uint32_t position = *(const uint32_t *)userData;
    uint32_t slot     = (uint32_t)gSlot % MAX_SLOTS;

    if (phase == eClickPress) {
        sDrag.isParam  = false;
        sDrag.position = position;
        sDrag.slot     = slot;
        sDrag.minimum  = kSettings[position].knob.minimum;
        sDrag.count    = kSettings[position].knob.count;
        begin_drag();
    } else if ((phase == eClickRelease) || (phase == eClickReleaseOutside)) {
        finish_drag(false, coord);
    }
    synthlib_request_redraw();
}

static void position_button_click(tCoord coord, eClickPhase phase, void * userData) {
    uint32_t position = *(const uint32_t *)userData;

    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }

    if (gFrontPanelView == eFrontPanelSettings) {
        const tSetting * setting = &kSettings[position].button;
        uint32_t         slot    = (uint32_t)gSlot % MAX_SLOTS;
        uint32_t         old     = setting_value(setting, slot);
        uint32_t         next    = setting->minimum + (((old - setting->minimum) + 1u) % setting->count);

        setting_set(setting, slot, next);
        setting_push_undo(setting, slot, old, next);
    } else {
        tKnobTarget target = position_target(position);

        if (target.assigned && position_is_button(position)) {
            (void)param_pages_release_target(&target, coord);
        }
    }
    synthlib_request_redraw();
}

// notes §3
static void settings_button_click(tCoord coord, eClickPhase phase, void * userData) {
    (void)userData;

    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }
    double now         = get_time_ms();
    bool   doublePress = (now - sLastSettingsPress) < FP_DOUBLE_PRESS_MS;

    sLastSettingsPress = now;

    if (shift_modifier_held() || doublePress) {
        gFrontPanelView = (gFrontPanelView == eFrontPanelGlobal) ? eFrontPanelPages : eFrontPanelGlobal;
    } else {
        gFrontPanelView = (gFrontPanelView == eFrontPanelPages) ? eFrontPanelSettings : eFrontPanelPages;
    }
    synthlib_request_redraw();
}

// A page button leaves Patch Settings for the pages, as on the G2
static void row_click(tCoord coord, eClickPhase phase, void * userData) {
    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }

    if (gFrontPanelView == eFrontPanelSettings) {
        gFrontPanelView = eFrontPanelPages;
    }
    gFrontPanelPage[view_pages_index()] = *(const uint32_t *)userData;
    synthlib_request_redraw();
}

static void column_click(tCoord coord, eClickPhase phase, void * userData) {
    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }

    if (gFrontPanelView == eFrontPanelSettings) {
        gFrontPanelView = eFrontPanelPages;
    }
    gFrontPanelBank[view_pages_index()] = *(const uint32_t *)userData;
    synthlib_request_redraw();
}

bool front_panel_morph_editing(void) {
    return front_panel_active() && gFrontPanelMorph && gFrontPanelMorphEdit;
}

// ─── Performance controls ────────────────────────────────────────────────────

#define MORPH_GROUP_WHEEL         (0)
#define MORPH_GROUP_SUSTAIN       (4)
#define MORPH_GROUP_CTRL_PEDAL    (5)

// Read back from the engine, so a control moved over MIDI or by the host shows here too
static double play_value(tPlayControl control) {
    switch (control) {
        case ePlayStick:         return sound_engine_pitch_bend_position();

        case ePlayWheel:         return sound_engine_morph_position(MORPH_GROUP_WHEEL);

        case ePlayGlobalWheel1:  return sound_engine_global_wheel_position(0u);

        case ePlayGlobalWheel2:  return sound_engine_global_wheel_position(1u);

        case ePlayCtrlPedal:     return sound_engine_morph_position(MORPH_GROUP_CTRL_PEDAL);

        case ePlayDial:          return 0.0;

        case ePlaySustain:
        default:                 return sound_engine_morph_position(MORPH_GROUP_SUSTAIN);
    }
}

static void play_set(tPlayControl control, double value) {
    value = fmax((control == ePlayStick) ? -1.0 : 0.0, fmin(1.0, value));

    switch (control) {
        case ePlayStick:
            (void)sound_engine_pitch_bend(value);
            break;

        case ePlayWheel:
            (void)sound_engine_set_morph(MORPH_GROUP_WHEEL, value);
            break;

        case ePlayGlobalWheel1:
            sound_engine_global_wheel(0u, value);
            break;

        case ePlayGlobalWheel2:
            sound_engine_global_wheel(1u, value);
            break;

        case ePlayCtrlPedal:
            (void)sound_engine_set_morph(MORPH_GROUP_CTRL_PEDAL, value);
            break;

        case ePlaySustain:
        default:
            (void)sound_engine_set_morph(MORPH_GROUP_SUSTAIN, value);
            break;
    }
    synthlib_request_redraw();   // the frame folds the new position into the engine's snapshot
}

static void play_release(void) {
    if (!sPlay.active) {
        return;
    }
    sPlay.active = false;

    if (sPlay.control == ePlayStick) {
        play_set(ePlayStick, 0.0);   // sprung
    }
}

static void play_click(tCoord coord, eClickPhase phase, void * userData) {
    tPlayControl control = *(const tPlayControl *)userData;

    if (control == ePlaySustain) {
        button_held(coord, phase);
    }

    if (phase == eClickPress) {
        if (control == ePlaySustain) {   // a mouse cannot hold it down and play as well: a click latches it
            play_set(control, (play_value(control) >= 0.5) ? 0.0 : 1.0);
            return;
        }
        sPlay = (tPlayDrag){
            true, control, 0, coord, play_value(control)
        };
    } else if ((phase == eClickRelease) || (phase == eClickReleaseOutside)) {
        play_release();
    }
}

static void pick_move(int32_t steps);

static bool play_motion(tCoord coord) {
    if (!sPlay.active) {
        return false;
    }

    if (sPlay.control == ePlayDial) {
        int32_t steps = (int32_t)(((coord.x - sPlay.start.x) + (sPlay.start.y - coord.y)) / FP_DIAL_STEP);

        if (steps != sPlay.steps) {
            pick_move(steps - sPlay.steps);
            sPlay.steps = steps;
        }
        return true;
    }
    double moved = (sPlay.control == ePlayStick) ? ((coord.x - sPlay.start.x) / (FP_STICK_TRAVEL * sScale))
                   : ((sPlay.control == ePlayWheel) ? ((sPlay.start.y - coord.y) / (FP_WHEEL_TRAVEL * sScale))
                                                    : ((coord.x - sPlay.start.x) / (FP_WHEEL_TRAVEL * sScale)));   // these lie across

    play_set(sPlay.control, sPlay.startValue + moved);
    return true;
}

// notes §18 - the keys, one at a time under the mouse
static tRectangle sKeyRect[FP_KEYS];
static uint32_t   sKeysDrawn = 0;
static int32_t    sKeyHeld   = -1;
static bool       sKeyDown   = false;   // ...by the mouse, not by KB Hold

static bool key_is_black(uint32_t key) {
    static const bool black[12] = {false, true, false, true, false, false, true, false, true, false, true, false};

    return black[(key + FP_KEYS_FIRST) % 12u];
}

static int32_t key_at(tCoord coord) {
    for (uint32_t pass = 0; pass < 2u; pass++) {   // the black ones lie on top
        for (uint32_t i = 0; i < sKeysDrawn; i++) {
            if ((key_is_black(i) == (pass == 0u)) && within_rectangle(coord, sKeyRect[i])) {
                return (int32_t)i;
            }
        }
    }

    return -1;
}

static int32_t octave_shift(void) {
    return gSynthSettings.globalShiftActive ? (int32_t)gSynthSettings.globalOctaveShift : ((int32_t)setting_value(&kOctaveShift, (uint32_t)gSlot % MAX_SLOTS) - 2);
}

static void key_play(int32_t key) {
    if (key == sKeyHeld) {
        return;
    }
    sKeyHeld = key;
    virtual_keyboard_play((key < 0) ? -1 : (key + FP_KEYS_FIRST + (octave_shift() * 12)));
    synthlib_request_redraw();
}

static void keys_click(tCoord coord, eClickPhase phase, void * userData) {
    (void)userData;

    if (phase == eClickPress) {
        key_play(key_at(coord));
        sKeyDown = true;
    } else {
        sKeyDown = false;

        if (!gFrontPanelHold) {
            key_play(-1);
        }
    }
}

// notes §17 - on the Global pages a variation is chosen for every enabled slot
static void select_variation_all_slots(uint32_t variation) {
    uint32_t selected = (uint32_t)gSlot % MAX_SLOTS;

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        if ((slot == selected) || (gGlobalSettings.slot[slot].enabled == 0u)) {
            continue;
        }
        tMessageContent message = {0};

        gPatchDescr[slot].activeVariation = variation;
        message.cmd                       = eMsgCmdSelectVariation;
        message.slot                      = slot;
        message.variationData.variation   = variation;
        msg_send(&gToUsbThread, &message);
    }

    topbar_select_variation(variation);
}

// notes §19 - a line on the main display, for a moment
static char   sMessage[40]  = {0};
static double sMessageUntil = 0.0;

static void say(const char * text) {
    COPY_STRING(sMessage, text);
    sMessageUntil = get_time_ms() + FP_MESSAGE_MS;
}

static bool perf_mode(void) {
    return gGlobalSettings.perfMode != 0;
}

// notes §20 - the file next to the one the dial stands at, in its folder and of the mode's kind
static const char * picked_path(void) {
    const char * saved = file_menu_saved_path(perf_mode());

    return (gFrontPanelPick[0] != '\0') ? gFrontPanelPick : ((saved != NULL) ? saved : ((recent_files_count() > 0u) ? recent_files_path(0) : ""));
}

static bool pick_step(int32_t direction) {
    char next[FILE_PATH_SIZE] = {0};

    if (!file_menu_next_file(picked_path(), perf_mode(), direction, false, next)) {
        return false;
    }
    COPY_STRING(gFrontPanelPick, next);
    return true;
}

static void pick_move(int32_t steps) {
    for (int32_t i = 0; i < abs(steps); i++) {
        if (!pick_step((steps < 0) ? -1 : 1)) {
            if (picked_path()[0] == '\0') {
                say("Load Patch opens a file");
            }
            break;
        }
    }

    synthlib_request_redraw();
}

static void pick_load(void) {
    if (gFrontPanelPick[0] == '\0') {
        file_menu_open_patch();
        return;
    }
    file_menu_open_path(gFrontPanelPick);
    gFrontPanelPick[0] = '\0';
}

// notes §21 - slots A and B below the split point, C and D from it up
static const uint32_t kSplitKey[]   = {5u, 12u, 17u, 24u};
static const double   kSplitWhite[] = {3.0, 7.0, 10.0, 14.0};
#define FP_SPLITS    (4u)

static uint32_t split_point(void) {
    for (uint32_t i = 0; i < FP_SPLITS; i++) {
        if (gPerfSettings.keyboardRange && (gPerfSettings.slot[2].rangeLower == (FP_KEYS_FIRST + kSplitKey[i])) && (gPerfSettings.slot[0].rangeUpper + 1u == gPerfSettings.slot[2].rangeLower)) {
            return i;
        }
    }

    return FP_SPLITS;
}

static void split_set(uint32_t point) {
    uint8_t was = gPerfSettings.keyboardRange;

    if (!perf_mode()) {
        say("Performance mode only");
        return;
    }

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        bool    upper = (slot >= 2u);
        uint8_t note  = (point < FP_SPLITS) ? (uint8_t)(FP_KEYS_FIRST + kSplitKey[point]) : 0u;

        gPerfSettings.slot[slot].rangeLower = (upper && (point < FP_SPLITS)) ? note : 0u;
        gPerfSettings.slot[slot].rangeUpper = (!upper && (point < FP_SPLITS)) ? (uint8_t)(note - 1u) : 127u;
    }

    gPerfSettings.keyboardRange = (point < FP_SPLITS) ? 1u : 0u;
    send_perf_settings_msg();

    if (was != gPerfSettings.keyboardRange) {
        undo_push_perf_setting(UNDO_PERF_KEYBOARD_RANGE, 0, was, gPerfSettings.keyboardRange);
    }
}

static void hold_toggle(uint32_t slot) {
    uint8_t was = gPerfSettings.slot[slot].holdEnabled;

    gFrontPanelHold                      = !gFrontPanelHold;
    gPerfSettings.slot[slot].holdEnabled = gFrontPanelHold ? 1u : 0u;
    send_perf_settings_msg();
    undo_push_perf_setting(UNDO_PERF_SLOT_HOLD, (int32_t)slot, was, gPerfSettings.slot[slot].holdEnabled);

    if (!gFrontPanelHold) {
        key_play(-1);
    }
}

static void panic(void) {
    key_play(-1);
    virtual_keyboard_play(-1);

    for (int32_t note = 0; note < 128; note++) {
        sound_engine_note(note, 0, false);
    }

    say("All notes off");
}

static void global_octave(int32_t direction) {
    int32_t next = gSynthSettings.globalOctaveShift + direction;

    gSynthSettings.globalOctaveShift = (int8_t)((next < -2) ? -2 : ((next > 2) ? 2 : next));
    send_synth_settings_msg();
}

static void slot_active_toggle(uint32_t slot) {
    kPSSlotToggles[0].act((int)slot);
}

static void panel_button_click(tCoord coord, eClickPhase phase, void * userData) {
    const tPanelButtonCtx * ctx   = (const tPanelButtonCtx *)userData;
    uint32_t                slot  = (uint32_t)gSlot % MAX_SLOTS;

    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }
    bool                    shift = gFrontPanelShift || shift_modifier_held();
    bool                    copy  = gFrontPanelCopy;

    gFrontPanelShift = (ctx->action == ePanelShift) ? !gFrontPanelShift : false;
    gFrontPanelCopy  = false;

    switch (ctx->action) {
        case ePanelSlot:

            if (shift) {
                slot_active_toggle(ctx->index);
            } else {
                topbar_select_slot(ctx->index);
            }
            break;

        case ePanelSystem:

            if (shift) {
                say("Not in G2Alike");
            } else {
                settings_menu_open_synth();
            }
            break;

        case ePanelPatch:

            if (shift) {
                say("Not in G2Alike");
            } else {
                settings_menu_open_patch();
            }
            break;

        case ePanelStore:

            if (!shift && file_menu_have_saved_path(perf_mode())) {
                file_menu_save_patch_to_current_path(perf_mode());
                say("Stored");
            } else {
                file_menu_save_patch(perf_mode());
            }
            break;

        case ePanelNavigate:
            pick_move((int32_t)ctx->index - 100);
            break;

        case ePanelLoad:
            pick_load();
            break;

        case ePanelSplit:
        {
            uint32_t at = split_point();

            split_set((shift && (at < FP_SPLITS)) ? ((at + 1u) % FP_SPLITS) : ((at < FP_SPLITS) ? FP_SPLITS : 1u));
            break;
        }
        case ePanelHold:

            if (shift) {
                panic();
            } else {
                hold_toggle(slot);
            }
            break;

        case ePanelCopy:

            if (shift) {
                say("Not in G2Alike");
            } else {
                gFrontPanelCopy = !copy;
            }
            break;

        case ePanelShift:
            break;

        case ePanelNothing:
            say("Not in G2Alike");
            break;

        case ePanelVariation:

            if (copy) {
                if (ctx->index != gPatchDescr[slot].activeVariation) {
                    copy_variation(gPatchDescr[slot].activeVariation, ctx->index);
                }
                say("Variation copied");
            } else if (gFrontPanelMorph) {   // notes §17
                gFrontPanelMorphEdit = !(gFrontPanelMorphEdit && (gMorphGroupFocus == ctx->index));
                gMorphGroupFocus     = ctx->index;
            } else if (gFrontPanelView == eFrontPanelGlobal) {
                select_variation_all_slots(ctx->index);
            } else {
                topbar_select_variation(ctx->index);
            }
            break;

        case ePanelMorph:
            gFrontPanelMorph     = !gFrontPanelMorph;
            gFrontPanelMorphEdit = false;
            break;

        case ePanelPerfMode:
            perf_mode_set(gGlobalSettings.perfMode == 0);
            break;

        case ePanelOctave:
        {
            if (shift && (ctx->index == 0u)) {   // the whole keyboard instead of the slot
                gSynthSettings.globalShiftActive = !gSynthSettings.globalShiftActive;
                send_synth_settings_msg();
                break;
            }

            if (gSynthSettings.globalShiftActive) {
                global_octave((ctx->index == 0u) ? -1 : 1);
                break;
            }
            uint32_t old  = setting_value(&kOctaveShift, slot);
            uint32_t next = (ctx->index == 0u) ? ((old > 0u) ? (old - 1u) : 0u) : (uint32_t)fmin(old + 1.0, kOctaveShift.count - 1.0);

            if (next != old) {
                setting_set(&kOctaveShift, slot, next);
                setting_push_undo(&kOctaveShift, slot, old, next);
            }
            break;
        }
        default:
            break;
    }
    synthlib_request_redraw();
}

// ─── Drag ────────────────────────────────────────────────────────────────────

bool front_panel_drag_motion(tCoord coord, double rawX, double rawY) {
    if (play_motion(coord)) {
        return true;
    }

    if (sKeyDown) {
        int32_t key = key_at(coord);

        key_play((key >= 0) ? key : sKeyHeld);
        return true;
    }

    if (!sDrag.active) {
        return false;
    }
    int32_t index  = (int32_t)drag_value() - (int32_t)sDrag.minimum;
    double  pixels = 0.0;

    if (synthlib_dial_mode() == eDialModeRotary) {
        index = (int32_t)angle_to_value(calculate_mouse_angle(coord, sDrag.rect), sDrag.count);
    } else {
        if (synthlib_dial_mode() == eDialModeHorizontal) {
            pixels     = rawX - gDragPrevX;
            gDragPrevX = rawX;
        } else {
            pixels     = gDragPrevY - rawY;
            gDragPrevY = rawY;
        }
        sDrag.unitAccum += pixels * (double)sDrag.count / dial_drag_pixels_for_full_range(sDrag.count);

        int32_t step = (int32_t)sDrag.unitAccum;

        sDrag.unitAccum -= (double)step;
        index           += step;
    }

    if (index < 0) {
        index = 0;
    }

    if (index >= (int32_t)sDrag.count) {
        index = (int32_t)sDrag.count - 1;
    }
    uint32_t value = sDrag.minimum + (uint32_t)index;

    if (value != drag_value()) {
        drag_set(value);
        sDrag.moved = true;
    }
    synthlib_request_redraw();
    return true;
}

void front_panel_drag_cancel(void) {
    if (sKeyDown) {
        key_play(-1);
        sKeyDown = false;
    }
    play_release();
    finish_drag(false, (tCoord){0.0, 0.0});
}

// ─── Right click ─────────────────────────────────────────────────────────────

bool front_panel_right_click(tCoord coord) {
    const tCanvasWidget * widget = canvas_widget_at(coord);

    if ((widget != NULL) && (widget->kind == eCanvasWidgetParam)) {
        open_param_context_menu(coord, widget->key, canvas_widget_index(widget));
        return true;
    }

    if (gFrontPanelView != eFrontPanelSettings) {
        for (uint32_t position = 0; position < FP_POSITIONS; position++) {
            if (within_rectangle(coord, sButtonRect[position])) {
                tKnobTarget target = position_target(position);

                if (target.assigned) {
                    open_param_context_menu(coord, target.key, target.paramIndex);
                }
                break;
            }
        }
    }
    return true;
}

// ─── Rendering ───────────────────────────────────────────────────────────────

// Units of the panel to the canvas - notes §14
static double at_x(double x) {
    return sLeft + (x * sScale);
}

static double at_y(double y) {
    return sTop + (y * sScale);
}

static tRectangle area(double x, double y, double w, double h) {
    return (tRectangle){{
                            at_x(x), at_y(y)
                        }, {
                            w * sScale, h * sScale
                        }
    };
}

static void fit_text(char * dst, size_t dstSize, const char * src, double height, double maxWidth) {
    size_t length = strlen(src);

    if (length >= dstSize) {
        length = dstSize - 1;
    }
    memcpy(dst, src, length);
    dst[length] = '\0';

    while ((length > 0) && (get_text_width(dst, height, eNoCache) > maxWidth)) {
        length--;
        dst[length] = '\0';
    }
}

// Printed on the panel: x its middle, or its left or right edge (lean 0.5, 0, 1); y its middle. Smaller where it would pass `wide`
static void printed(double x, double y, double lean, double wide, const char * text, tRgb colour) {
    double h = FP_LABEL * sScale;
    double w = get_text_width(text, h, eNoCache);

    if (w > (wide * sScale)) {
        h *= (wide * sScale) / w;
        w  = wide * sScale;
    }
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{at_x(x) - (w * lean), at_y(y) - (h / 2.0)}, {BLANK_SIZE, h}}, text);
}

static void disc(double x, double y, double radius, tRgb colour) {
    set_rgb_colour(colour);
    render_circle_part(mainArea, (tCoord){x, y}, radius, 28, 0, 28);
}

static tRgb mixed(tRgb a, tRgb b, double t) {
    return (tRgb){
        a.red + ((b.red - a.red) * t), a.green + ((b.green - a.green) * t), a.blue + ((b.blue - a.blue) * t)
    };
}

static void rounded(tRectangle r, tRgb c) {
    render_panel_overlay(mainArea, r, (tRgba){c.red, c.green, c.blue, 1.0});
}

static void block(double x, double y, double w, double h, tRgb c) {
    set_rgb_colour(c);
    render_rectangle(mainArea, (tRectangle){{x, y}, {w, h}});
}

static void plate(double left, double top, double right, double bottom, tRgb c) {
    rounded(area(left, top, right - left, bottom - top), c);
}

static void line(double x1, double y1, double x2, double y2, double wide, tRgb c) {
    set_rgb_colour(c);
    render_line(mainArea, (tCoord){at_x(x1), at_y(y1)}, (tCoord){at_x(x2), at_y(y2)}, fmax(0.8, wide * sScale));
}

static void panel_led(double x, double y, bool lit) {
    double r = FP_LED * sScale;

    x = at_x(x);
    y = at_y(y);

    if (lit) {
        set_rgba_colour((tRgba){kLedLit.red, kLedLit.green, kLedLit.blue, 0.35});
        render_circle_part(mainArea, (tCoord){x, y}, r * 1.6, 28, 0, 28);
    }
    disc(x, y, r * 1.1, kBezelColour);
    disc(x, y, r * 0.86, lit ? kLedLit : kLedOff);

    if (lit) {
        disc(x - (r * 0.2), y - (r * 0.22), r * 0.35, (tRgb){1.0, 0.70, 0.62});
    }
}

// A long rubber cap in a square slot, unlabelled: what it does is printed beside it and its LED says the rest - notes §12
static tRectangle panel_button(double x, double y, bool upright, tRgb colour, bool down) {
    double     w = upright ? FP_BUTTON_H : FP_BUTTON_W, h = upright ? FP_BUTTON_W : FP_BUTTON_H;
    tRectangle rect  = area(x, y, w, h);
    bool       held  = down || within_rectangle(sHeldAt, rect);   // notes §16
    double     depth = held ? 1.0 : 0.0;
    double     r = FP_BUTTON_H * 0.36 * sScale, run = (FP_BUTTON_W * 0.44 * sScale) - r;
    double     x0 = rect.coord.x + (rect.size.w / 2.0), y0 = rect.coord.y + (rect.size.h / 2.0) + (0.4 * depth);
    double     alongX = upright ? 0.0 : run, alongY = upright ? run : 0.0;
    tRgb       edge[3];

    edge[0] = (tRgb)RGB_BLACK;
    edge[1] = mixed(colour, (tRgb)RGB_WHITE, held ? 0.0 : 0.62);
    edge[2] = mixed(mixed(colour, (tRgb)RGB_WHITE, 0.07), (tRgb)RGB_BLACK, 0.25 * depth);
    block(rect.coord.x, rect.coord.y, rect.size.w, rect.size.h, mixed(colour, (tRgb)RGB_BLACK, 0.35));

    for (int k = 0; k < 3; k++) {   // its shadow, its lit edge, its face
        double off  = ((k == 0) ? (7.0 * (1.0 - depth)) : ((k == 1) ? (-3.0 * (1.0 - depth)) : 0.0)) * sScale;
        double size = r - ((k == 2) ? (5.0 * sScale) : 0.0);

        disc(x0 + off - alongX, y0 + off - alongY, size, edge[k]);
        disc(x0 + off + alongX, y0 + off + alongY, size, edge[k]);
        block(x0 + off - (upright ? size : run), y0 + off - (upright ? run : size), 2.0 * (upright ? size : run), 2.0 * (upright ? run : size), edge[k]);
    }

    return rect;
}

// *INDENT-OFF*
static const struct { tPanelAction action; const char * name; const char * help; } kActionTips[] = {
    {ePanelSystem,    "System",            "Opens the settings of the whole instrument: MIDI channels, tuning and pedals."},
    {ePanelPatch,     "Patch",             "Opens the settings of the patch: arpeggiator, vibrato, glide and bend."},
    {ePanelStore,     "Store",             "Saves the patch or performance to its file. With Shift it asks for a new name."},
    {ePanelNothing,   "Display Mode",      "Does nothing in this program."},
    {ePanelNavigate,  "Navigator",         "Steps through the files in the folder, by one or by ten."},
    {ePanelLoad,      "Load",              "Loads the file that the navigator has come to."},
    {ePanelPerfMode,  "Performance mode",  "Plays the selected slot alone, or up to four slots together."},
    {ePanelSlot,      "Slot",              "Selects this slot, to see and edit its patch. With Shift it turns the slot on or off in a performance."},
    {ePanelSplit,     "KB Split",          "Gives slots A and B the keys below the split and C and D those above. With Shift it moves the split. Performance mode only."},
    {ePanelOctave,    "Octave Shift",      "Moves the keyboard down or up an octave. Shift with the left one makes it move every slot together."},
    {ePanelHold,      "KB Hold",           "Keeps notes sounding after the keys are let go. With Shift it stops every note."},
    {ePanelCopy,      "Copy",              "Press it, then a variation, to copy the one being played there."},
    {ePanelShift,     "Shift",             "Gives the next button its second function, printed below it in blue."},
    {ePanelVariation, "Variation",         "Chooses one of the patch's eight sets of settings. While Morph is lit it chooses a morph group instead."},
    {ePanelMorph,     "Morph",             "Turns the variation buttons into the eight morph groups, for setting how far each one moves the knobs."},
};
// *INDENT-ON*

static void action_tip(tRectangle rect, tPanelAction action, uint32_t index) {
    char name[32];

    for (uint32_t i = 0; i < ARRAY_SIZE(kActionTips); i++) {
        if (kActionTips[i].action != action) {
            continue;
        }

        if (action == ePanelSlot) {
            snprintf(name, sizeof(name), "%s %s", kActionTips[i].name, kSlotLabel[index % MAX_SLOTS]);
        } else if (action == ePanelVariation) {
            snprintf(name, sizeof(name), "%s %u", gFrontPanelMorph ? "Morph group" : kActionTips[i].name, index + 1u);
        } else {
            snprintf(name, sizeof(name), "%s", kActionTips[i].name);
        }
        tip_at(rect, name, kActionTips[i].help);
    }
}

static void action_button(double x, double y, bool upright, tPanelAction action, uint32_t index) {
    tPanelButtonCtx ctx    = {action, index};
    tRgb            colour = (action == ePanelStore) ? kStoreColour : ((action == ePanelShift) ? kShiftColour : kButtonColour);
    bool            down   = ((action == ePanelShift) && gFrontPanelShift) || ((action == ePanelCopy) && gFrontPanelCopy);

    tRectangle      rect   = panel_button(x, y, upright, colour, down);

    register_click_region_copy(rect, eClickLayerPanel, panel_button_click, &ctx, sizeof(ctx));
    action_tip(rect, action, index);
}

// A black cap, lit from the upper left; its place and size on the canvas
static void knob_cap(double x, double y, double r) {
    disc(x + (r * 0.1), y + (r * 0.16), r * 1.06, mixed(kButtonColour, (tRgb)RGB_BLACK, 0.65));
    disc(x, y, r, mixed(kButtonColour, (tRgb)RGB_BLACK, 0.55));
    disc(x - (r * 0.03), y - (r * 0.04), r * 0.95, mixed(kButtonColour, (tRgb)RGB_WHITE, 0.22));
    disc(x, y, r * 0.88, kButtonColour);

    for (int k = 1; k <= 7; k++) {
        double part = k / 7.0;

        disc(x - (r * 0.16 * part), y - (r * 0.18 * part), r * (0.74 - (0.5 * part)), mixed(kButtonColour, (tRgb)RGB_WHITE, 0.16 * part));
    }
}

// The ring of LEDs round a knob and its cap: one lit for where it stands, and a second for where a morph takes it; none
// when `lit` is false. Drawn over the canvas's own dial, which is what the pointer turns - notes §13
static void knob_ring(double x, double y, bool lit, double fraction, double morphed) {
    int    at[2] = {
        lit ? (int)lround(fmax(0.0,                       fmin(1.0, fraction)) * (FP_RING_LEDS - 1)) : -1,
        (lit && (morphed >= 0.0)) ? (int)lround(fmin(1.0, morphed) * (FP_RING_LEDS - 1)) : -1
    };
    double ring  = FP_RING * sScale;

    for (int k = 0; k < 2; k++) {   // flat at its foot
        double edge = ring + ((k == 0) ? 0.8 : 0.0);
        double dx = edge * sin(FP_RING_HALF * M_PI / 180.0), dy = -edge * cos(FP_RING_HALF * M_PI / 180.0);

        set_rgb_colour((k == 0) ? (tRgb)RGB_BLACK : kButtonColour);
        render_circle_part_angle(mainArea, (tCoord){x, y}, edge, 360.0 - FP_RING_HALF, FP_RING_HALF, 48);
        render_triangle(mainArea, (tTriangle){{x, y}, {dx, dy}, {-dx, dy}});
    }

    for (int i = 0; i < FP_RING_LEDS; i++) {
        double angle = (((2.0 * FP_RING_HALF * i) / (FP_RING_LEDS - 1)) - FP_RING_HALF) * M_PI / 180.0;
        bool   here  = (i == at[0]) || (i == at[1]);
        double in = ring * 0.63, out = ring * 0.90;

        set_rgb_colour((i == at[0]) ? kLedLit : ((i == at[1]) ? kMorphColour : kSegmentOff));
        render_line(mainArea, (tCoord){x + (in * sin(angle)), y - (in * cos(angle))}, (tCoord){x + (out * sin(angle)), y - (out * cos(angle))}, ring * (here ? 0.18 : 0.145));
    }

    knob_cap(x, y, FP_CAP * sScale);
}

static double knob_fraction(uint32_t value, uint32_t range) {
    return (range > 1u) ? fmin((double)value / (double)(range - 1u), 1.0) : 0.0;
}

// Where the morph group in hand takes it, or -1 where it does not
static double morphed_fraction(const tKnobTarget * target, uint32_t variation, uint32_t value) {
    uint32_t range = paramLocationList[target->paramRef].range;
    int32_t  reach = (int8_t)target->module->param[variation][target->paramIndex].morphRange[gMorphGroupFocus % NUM_MORPHS];

    return (reach != 0) ? fmax(0.0, knob_fraction((uint32_t)fmax(0.0, (double)value + reach), range)) : -1.0;
}

static void lcd(double x, double y) {
    block(at_x(x), at_y(y), FP_DISPLAY_W * sScale, FP_DISPLAY_H * sScale, kBezelColour);
    block(at_x(x + FP_BEZEL), at_y(y + FP_BEZEL), (FP_DISPLAY_W - (2.0 * FP_BEZEL)) * sScale, (FP_DISPLAY_H - (2.0 * FP_BEZEL)) * sScale, kDisplayColour);
}

// A line of a display whose top is y; lean 0.5 centres it on x, 0 starts it there. Cut to the width it has - notes §11
static void display_line(double x, double y, uint32_t row, double lean, double width, const char * text) {
    char   fitted[64] = {0};
    double pitch      = (FP_DISPLAY_H - (2.0 * FP_BEZEL)) / FP_DISPLAY_LINES;
    double h          = pitch * 0.94 * sScale;

    fit_text(fitted, sizeof(fitted), text, h, width * sScale);
    set_rgb_colour((tRgb)RGB_BLACK);
    render_text(mainArea, (tRectangle){{at_x(x) - (get_text_width(fitted, h, eNoCache) * lean), at_y(y + FP_BEZEL + (pitch * row))}, {BLANK_SIZE, h}}, fitted);
}

// The value's name where the parameter has a list of them, else the number
static void param_value_name(const tKnobTarget * target, uint32_t value, char * out, size_t outSize) {
    const tParamLocation * location = &paramLocationList[target->paramRef];

    if ((location->strMap != NULL) && (value < array_size_str_map(location->strMap))) {
        snprintf(out, outSize, "%s", location->strMap[value]);
    } else {
        snprintf(out, outSize, "%u", (unsigned)value);
    }
}

// The kinds the canvas drags as a dial, and which render_param_common() draws as one
static bool canvas_drags(const tKnobTarget * target) {
    switch (paramLocationList[target->paramRef].type) {
        case paramTypeToggle:
        case paramTypeMenu:
        case paramTypeCustomData:
        case paramTypeBypass:
        case paramTypeEnable:
        case paramTypePush:
        case paramTypeRadioEdit:
            return false;

        default:
            return !param_drawn_by_graph(target->module->type, target->paramIndex);
    }
}

// ─── A knob, its two LEDs and its button ─────────────────────────────────────

#define FP_KNOB_Y      (586.0)
#define FP_COLUMN_W    (276.0)   // of a display, under each of its two knobs

static const double kKnobX[FP_POSITIONS]         = {1807.0, 2122.0, 2509.0, 2824.0, 3211.0, 3527.0, 3913.0, 4228.0};
static const double kKnobButtonX[FP_POSITIONS]   = {1723.0, 2042.0, 2424.0, 2743.0, 3129.0, 3448.0, 3838.0, 4153.0};
static const double kDisplayX[FP_POSITIONS / 2u] = {1669.0, 2366.0, 3069.0, 3778.0};
#define FP_DISPLAY_Y    (158.0)

static double column_x(uint32_t position) {
    return kDisplayX[position / 2u] + (FP_DISPLAY_W / 2.0) + (((position % 2u) == 0u) ? -141.0 : 141.0);
}

static void position_button(uint32_t position, bool lit) {
    double middle = kKnobButtonX[position] + (FP_BUTTON_W / 2.0);

    panel_led(middle, 728.0, false);
    panel_led(middle, 786.0, lit);
    sButtonRect[position] = panel_button(kKnobButtonX[position], 828.0, false, kButtonColour, false);
    register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
}

// The thin line round a knob and its button
static void knob_outline(uint32_t position) {
    double x = kKnobX[position], middle = kKnobButtonX[position] + (FP_BUTTON_W / 2.0);

    for (int k = 0; k < 2; k++) {
        double in = (k == 0) ? 0.0 : 6.0;
        tRgb   c  = (k == 0) ? kStripColour : kPanelColour;

        disc(at_x(x), at_y(FP_KNOB_Y), (154.0 - in) * sScale, c);
        plate(middle - 110.0 + in, 660.0, middle + 110.0 - in, 930.0 - in, c);
    }
}

static tRectangle dial_rect(uint32_t position) {
    return area(kKnobX[position] - (FP_DIAL / 2.0), FP_KNOB_Y - (FP_DIAL / 2.0), FP_DIAL, FP_DIAL);
}

static void ring_at(uint32_t position, bool lit, double fraction, double morphed) {
    knob_ring(at_x(kKnobX[position]), at_y(FP_KNOB_Y), lit, fraction, morphed);
}

// One knob/button position on the Parameter Pages - notes §2
static void render_page_position(uint32_t position) {
    tKnobTarget target                     = position_target(position);
    double      x                          = column_x(position);
    tRectangle  dialRect                   = dial_rect(position);
    char        name[CLAVIA_NAME_SIZE + 8] = {0};
    char        valueText[32]              = {0};
    uint32_t    variation                  = 0;
    uint32_t    value                      = 0;

    if (!target.assigned) {
        display_line(x, FP_DISPLAY_Y, 0, 0.5, FP_COLUMN_W, "--");
        ring_at(position, false, 0.0, -1.0);
        position_button(position, false);
        return;
    }
    variation = gPatchDescr[target.key.slot].activeVariation;
    value     = target.module->param[variation][target.paramIndex].value;

    // notes §7 - line 1, the module; dashes when the position before is on the same module
    {
        tKnobTarget before = (position > 0) ? position_target(position - 1) : (tKnobTarget){
            0
        };

        if (before.assigned && (memcmp(&before.key, &target.key, sizeof(tModuleKey)) == 0)) {
            snprintf(name, sizeof(name), "----------------");
        } else if (gFrontPanelView == eFrontPanelGlobal) {
            snprintf(name, sizeof(name), "%s:%s", kSlotLabel[target.key.slot % MAX_SLOTS], param_pages_module_display_name(target.module));
        } else {
            snprintf(name, sizeof(name), "%s", param_pages_module_display_name(target.module));
        }
        display_line(x, FP_DISPLAY_Y, 0, 0.5, FP_COLUMN_W, name);
    }

    uint32_t range = paramLocationList[target.paramRef].range;

    if (position_is_button(position)) {
        // A button assignment: the knob is blank, the lit button carries it
        param_value_name(&target, value, valueText, sizeof(valueText));
        ring_at(position, false, 0.0, -1.0);
        position_button(position, value != 0u);
        tip_param(target.module, target.paramRef, target.paramIndex, valueText, sButtonRect[position], false);
    } else if (canvas_drags(&target)) {
        // notes §2 - the canvas's own dial, its text drawn here instead, centred
        set_param_render_area(mainArea);
        set_dial_text_hidden(true);
        (void)render_param_common(dialRect, target.module, target.paramRef, target.paramIndex);
        set_dial_text_hidden(false);
        set_param_render_area(moduleArea);
        snprintf(valueText, sizeof(valueText), "%s", render_param_last_value_text());
        ring_at(position, true, knob_fraction(value, range), morphed_fraction(&target, variation, value));
        position_button(position, false);
    } else {
        // notes §9 - a switch or a list on the knob: the panel's dial, stepping through its values
        param_value_name(&target, value, valueText, sizeof(valueText));
        dialRect = render_dial(mainArea, dialRect, value, range, 0, (tRgb)RGB_GREY_5);
        ring_at(position, true, knob_fraction(value, range), -1.0);
        register_click_region(dialRect, eClickLayerPanel, param_knob_click, &sKnobCtx[position]);
        tip_param(target.module, target.paramRef, target.paramIndex, valueText, dialRect, false);
        position_button(position, false);
    }
    display_line(x, FP_DISPLAY_Y, 1, 0.5, FP_COLUMN_W, param_pages_knob_param_label(&target));
    display_line(x, FP_DISPLAY_Y, 2, 0.5, FP_COLUMN_W, valueText);
}

// notes §17 - lit for on; a choice that is never off (Poly/Mono/Legato, the arpeggio's range) lights nothing
static bool setting_led(const tSetting * button, uint32_t value) {
    if ((button->kind == eSettingMonoPoly) || (button->names == kArpRange)) {
        return false;
    }
    return value != button->minimum;
}

static const char *const kSettingTips[FP_POSITIONS][2] = {
    {"The master clock's tempo.",                                              "Starts and stops the master clock."                                               },
    {"How many notes the patch asks to play at once.",                         "Plays chords, or one note at a time with or without starting the envelopes again."},
    {"How fast the arpeggiator steps, as a note length at the clock's tempo.", "Plays the notes of a held chord one after another."                               },
    {"The order in which the arpeggiator plays the held notes.",               "How many octaves the arpeggiator climbs through."                                 },
    {"How far the pitch wavers when the vibrato is fully in.",                 "What brings in the vibrato: the modulation wheel, or pressing harder on the keys."},
    {"How long the slide from note to note takes.",                            "Slides from one note to the next: always, or only when they are played legato."   },
    {"How far the pitch stick bends the patch at its end.",                    "Whether the pitch stick bends this patch."                                        },
    {"How loud the whole patch is.",                                           "Silences the patch, or lets it be heard."                                         }
};

static void render_settings_position(uint32_t position) {
    const tSettingPair * pair           = &kSettings[position];
    uint32_t             slot           = (uint32_t)gSlot % MAX_SLOTS;
    uint32_t             knobValue      = setting_value(&pair->knob, slot);
    uint32_t             buttonValue    = setting_value(&pair->button, slot);
    uint32_t             place          = (knobValue >= pair->knob.minimum) ? (knobValue - pair->knob.minimum) : 0u;
    double               x              = column_x(position);
    char                 knobText[32]   = {0};
    char                 buttonText[32] = {0};
    // notes §17 - in Mono and Legato the voice count means nothing, and is not shown
    bool                 counts         = (pair->knob.kind != eSettingVoices) || (gPatchDescr[slot].monoPoly == monoPolyPoly);

    if (counts) {
        setting_text(&pair->knob, knobValue, knobText, sizeof(knobText));
    }
    setting_text(&pair->button, buttonValue, buttonText, sizeof(buttonText));
    display_line(x, FP_DISPLAY_Y, 1, 0.5, FP_COLUMN_W, knobText);
    display_line(x, FP_DISPLAY_Y, 2, 0.5, FP_COLUMN_W, buttonText);

    register_click_region(render_dial(mainArea, dial_rect(position), place, pair->knob.count, 0, (tRgb)RGB_GREY_5), eClickLayerPanel, setting_knob_click, &sKnobCtx[position]);
    ring_at(position, counts, knob_fraction(place, pair->knob.count), -1.0);
    position_button(position, setting_led(&pair->button, buttonValue));
    tip_valued(dial_rect(position), pair->title, knobText, kSettingTips[position][0]);
    tip_valued(sButtonRect[position], pair->title, buttonText, kSettingTips[position][1]);
}

// ─── The sections ────────────────────────────────────────────────────────────

typedef struct {
    double       x, y, lean, wide;   // the middle of its height; lean 0 from x, 0.5 about it, 1 up to it
    const char * text;
    bool         second;             // in the frame's navy: a second function
} tPrinted;

// notes §14
static const tPrinted     kPrinted[] = {
    { 304.0,  140.0, 0.5, 360.0, "Master Level",            false},
    { 600.0,  140.0, 0.5, 176.0, "Mic Level",               false},
    { 543.0,  322.0, 0.5,  50.0, "-20",                     false},
    { 600.0,  322.0, 0.5,  50.0, "-12",                     false},
    { 658.0,  322.0, 0.5,  50.0, "0dB",                     false},
    { 600.0,  446.0, 0.5, 190.0, "In 1 Level",              true },
    { 206.0,  381.0, 1.0,  84.0, "MIDI",                    false},
    { 377.0,  394.0, 0.5, 240.0, "Navigator",               false},
    { 228.0,  662.0, 0.5, 130.0, "Del",                     true },
    { 528.0,  662.0, 0.5, 110.0, "Ins",                     true },
    { 377.0,  778.0, 0.5, 240.0, "Sort Mode",               true },
    { 624.0,  584.0, 0.5, 150.0, "Load",                    false},
    { 624.0,  622.0, 0.5, 150.0, "Patch",                   false},
    { 804.0,  142.0, 0.0, 150.0, "System",                  false},
    {1006.0,  142.0, 0.0, 150.0, "Patch",                   false},
    {1208.0,  142.0, 0.0, 170.0, "Store",                   false},
    { 843.0,  294.0, 0.5, 190.0, "Dump One",                true },
    {1046.0,  294.0, 0.5, 190.0, "Dump CC",                 true },
    {1248.0,  294.0, 0.5, 200.0, "Store As...",             true },
    {1514.0,  140.0, 0.5, 206.0, "Display Mode",            false},
    {1530.0,  304.0, 1.0, 130.0, "Sub Func.",               true },
    {1530.0,  362.0, 1.0, 130.0, "Perf.Mode",               false},
    {1528.0,  588.0, 0.5, 180.0, "Perf.",                   true },
    {1528.0,  624.0, 0.5, 180.0, "Transfer",                true },
    {1050.0,  634.0, 0.5, 400.0, "Keyboard Assign",         false},
    {1050.0,  904.0, 0.5, 500.0, "Active Slots/Focus",      true },
    {1478.0,  696.0, 0.0, 140.0, "KB Split",                false},
    {1520.0,  854.0, 0.5, 190.0, "Split Point",             true },
    { 762.0, 1038.0, 0.5, 240.0, "Octave Shift",            false},
    { 680.0, 1186.0, 0.5, 160.0, "Global",                  true },
    {1046.0, 1026.0, 0.0, 170.0, "KB Hold",                 false},
    {1088.0, 1186.0, 0.5, 170.0, "Panic",                   true },
    {1334.0, 1026.0, 0.5, 230.0, "Focus/Copy",              false},
    {1334.0, 1186.0, 0.5, 230.0, "Assign/Paste",            true },
    {1551.0,  952.0, 0.5, 120.0, "Shift",                   false},
    {1551.0, 1186.0, 0.5, 120.0, "Clear",                   true },
    {2670.0,  126.0, 0.5, 380.0, "Arpeggiator",             false},
    {4568.0,  126.0, 0.0, 210.0, "Patch",                   false},
    {4568.0,  160.0, 0.0, 210.0, "Settings",                false},
    {4568.0,  290.0, 0.0, 210.0, "Global",                  true },
    {4568.0,  326.0, 0.0, 210.0, "Panel",                   true },
    {4454.0,  478.0, 0.0, 330.0, "PARAMETER",               false},
    {4454.0,  514.0, 0.0, 330.0, "PAGES",                   false},
    { 646.0, 1634.0, 0.5, 300.0, "Pitch Stick",             false},
    { 892.0, 2262.0, 0.5, 230.0, "Mod Wheel",               false},
    { 230.0, 1634.0, 0.5, 300.0, "Sustain Pedal",           false},
    { 420.0, 1724.0, 0.5, 600.0, "Global Modulation Wheel", false},
    { 420.0, 2204.0, 0.5, 500.0, "Control Pedal",           false},
};

typedef struct {
    double       x, y;               // its top left
    bool         upright;
    tPanelAction action;
    uint32_t     index;
} tPanelButton;

static const tPanelButton kButtons[] = {
    { 763.0,  184.0, false, ePanelSystem,     0},
    { 966.0,  184.0, false, ePanelPatch,      0},
    {1168.0,  184.0, false, ePanelStore,      0},
    {1432.0,  184.0, false, ePanelNothing,    0},   // Display Mode
    { 297.0,  434.0, false, ePanelNavigate,  90},
    { 216.0,  551.0, false, ePanelNavigate,  99},
    { 381.0,  551.0, false, ePanelNavigate, 101},
    { 297.0,  669.0, false, ePanelNavigate, 110},
    { 585.0,  695.0, true,  ePanelLoad,       0},
    {1489.0,  400.0, true,  ePanelPerfMode,   0},
    { 714.0,  740.0, false, ePanelSlot,       0},
    { 883.0,  740.0, false, ePanelSlot,       1},
    {1052.0,  740.0, false, ePanelSlot,       2},
    {1220.0,  740.0, false, ePanelSlot,       3},
    {1442.0,  740.0, false, ePanelSplit,      0},
    { 598.0, 1068.0, false, ePanelOctave,     0},
    { 763.0, 1068.0, false, ePanelOctave,     1},
    {1007.0, 1068.0, false, ePanelHold,       0},
    {1251.0, 1068.0, false, ePanelCopy,       0},
    {1511.0,  990.0, true,  ePanelShift,      0},
};

// notes §14 - the plates and lines
static void render_plates(void) {
    static const double join[][3] = {{376.0, 557.0, 621.0}, {874.0, 746.0, 811.0}, {1043.0, 746.0, 811.0}, {1212.0, 746.0, 811.0}, {758.0, 1074.0, 1138.0}};

    plate(60.0, 69.0, 4876.0, 1244.0, kFrameColour);
    plate(117.0, 98.0, 1623.0, 1216.0, kPanelColour);
    plate(1631.0, 98.0, 4819.0, 1216.0, kPanelColour);

    plate(506.0, 109.0, 695.0, 412.0, kStripColour);
    plate(512.0, 115.0, 689.0, 406.0, kPanelColour);
    plate(706.0, 109.0, 1396.0, 927.0, kStripColour);
    line(706.0, 598.0, 1396.0, 598.0, 7.0, kPanelColour);

    plate(1655.0, 103.0, 4799.0, 172.0, kStripColour);
    plate(4434.0, 103.0, 4799.0, 233.0, kStripColour);
    plate(1718.0, 955.0, 3216.0, 1211.0, kStripColour);
    plate(3230.0, 955.0, 3429.0, 1211.0, kStripColour);
    plate(4434.0, 438.0, 4799.0, 1211.0, kStripColour);
    plate(3829.0, 955.0, 4799.0, 1211.0, kStripColour);
    line(4537.0, 305.0, 4537.0, 440.0, 7.0, kStripColour);

    line(1050.0, 735.0, 1050.0, 664.0, 4.0, (tRgb)RGB_WHITE);      // KB Split's two slots
    line(1050.0, 664.0, 1452.0, 664.0, 4.0, (tRgb)RGB_WHITE);
    line(1452.0, 664.0, 1452.0, 690.0, 4.0, (tRgb)RGB_WHITE);
    line(660.0, 1035.0, 580.0, 1035.0, 4.0, kPanelText);           // Octave Shift's second function
    line(580.0, 1035.0, 580.0, 1186.0, 4.0, kPanelText);
    line(580.0, 1186.0, 620.0, 1186.0, 4.0, kPanelText);
    line(2393.0, 127.0, 2556.0, 127.0, 4.0, (tRgb)RGB_WHITE);
    line(2780.0, 127.0, 2943.0, 127.0, 4.0, (tRgb)RGB_WHITE);
    line(1424.0, 177.0, 1424.0, 268.0, 8.0, kFrameColour);         // Display Mode belongs to the displays
    line(1420.0, 177.0, 1631.0, 177.0, 8.0, kFrameColour);
    line(1420.0, 268.0, 1631.0, 268.0, 8.0, kFrameColour);

    for (uint32_t i = 0; i < ARRAY_SIZE(join); i++) {
        block(at_x(join[i][0]), at_y(join[i][1]), 9.0 * sScale, (join[i][2] - join[i][1]) * sScale, kCasingColour);
    }
}

static void render_small_knob(double x, double y, double angle) {
    double r = 64.0 * sScale, a = angle * M_PI / 180.0;

    knob_cap(at_x(x), at_y(y), r);
    set_rgb_colour((tRgb)RGB_WHITE);
    render_line(mainArea, (tCoord){at_x(x), at_y(y)}, (tCoord){at_x(x) + (r * 0.9 * sin(a)), at_y(y) - (r * 0.9 * cos(a))}, fmax(1.0, 8.0 * sScale));
}

static void render_main_display(uint32_t slot) {
    double       x = 752.0, y = 366.0;
    double       textX = x + FP_BEZEL + 14.0, wide = FP_DISPLAY_W - (2.0 * FP_BEZEL) - 28.0;
    uint32_t     pages    = view_pages_index();
    char         text[64] = {0};
    const char * file     = NULL;

    lcd(x, y);
    snprintf(text, sizeof(text), "%s: %s", kSlotLabel[slot], gGlobalSettings.slot[slot].patchName);
    display_line(textX, y, 0, 0.0, wide, text);
    snprintf(text, sizeof(text), "%s", !perf_mode() ? "Patch mode" : ((gGlobalSettings.perfName[0] != '\0') ? gGlobalSettings.perfName : "Performance"));
    display_line(textX, y, 1, 0.0, wide, text);

    if (get_time_ms() < sMessageUntil) {
        snprintf(text, sizeof(text), "%s", sMessage);
        synthlib_request_redraw();   // until it has gone
    } else if (gFrontPanelCopy) {
        snprintf(text, sizeof(text), "Copy to variation?");
    } else if (gFrontPanelPick[0] != '\0') {
        file = strrchr(gFrontPanelPick, '/');
        file = (file != NULL) ? (file + 1) : gFrontPanelPick;
        snprintf(text, sizeof(text), "Load %.*s", (int)(strlen(file) - 5u), file);
    } else if (gFrontPanelView == eFrontPanelSettings) {
        snprintf(text, sizeof(text), "Patch Settings");
    } else {
        snprintf(text, sizeof(text), "%s %s%s", (gFrontPanelView == eFrontPanelGlobal) ? "Global page" : "Page",
                 kRowLabel[gFrontPanelPage[pages] % NUM_PARAM_PAGES], kColumnLabel[gFrontPanelBank[pages] % NUM_BANKS_PER_PAGE]);
    }
    display_line(textX, y, 2, 0.0, wide, text);
}

static void render_system_section(void) {
    static const double slotLed[MAX_SLOTS] = {781.0, 950.0, 1120.0, 1289.0};
    uint32_t            slot               = (uint32_t)gSlot % MAX_SLOTS;
    tPlayControl        dial               = ePlayDial;
    int32_t             shift              = octave_shift() + 2;
    bool                global             = (gSynthSettings.globalShiftActive != 0u);

    render_small_knob(297.0, 225.0, 0.0);
    render_small_knob(597.0, 225.0, -100.0);
    knob_cap(at_x(374.0), at_y(983.0), 127.0 * sScale);
    register_click_region_copy(area(247.0, 856.0, 254.0, 254.0), eClickLayerPanel, play_click, &dial, sizeof(dial));
    tip_at(area(247.0, 856.0, 254.0, 254.0), "Dial", "Steps through the files in the folder as it is turned.");
    render_main_display(slot);

    panel_led(231.0, 381.0, sound_engine_voices_sounding() > 0u);
    panel_led(548.0, 381.0, false);
    panel_led(600.0, 381.0, false);
    panel_led(652.0, 381.0, false);
    panel_led(775.0, 141.0, gPatchSettingsEdit.active);
    panel_led(978.0, 141.0, gPatchParamsEdit.active);
    panel_led(1180.0, 141.0, false);
    panel_led(1555.0, 304.0, false);
    panel_led(1555.0, 362.0, perf_mode());
    panel_led(622.0, 663.0, gFrontPanelPick[0] != '\0');
    panel_led(1447.0, 694.0, split_point() < FP_SPLITS);
    panel_led(1020.0, 1025.0, gFrontPanelHold);

    for (uint32_t i = 0; i < MAX_SLOTS; i++) {
        panel_led(slotLed[i], 697.0, perf_mode() ? (gPerfSettings.slot[i].keyboardEnabled != 0u) : (i == slot));
        panel_led(slotLed[i], 855.0, (i == slot) || (gGlobalSettings.slot[i].enabled != 0u));
        printed(slotLed[i] + 21.0, 698.0, 0.0, 60.0, kSlotLabel[i], (tRgb)RGB_WHITE);
    }

    for (int32_t i = 0; i < 5; i++) {   // all but one while the whole keyboard is shifted
        panel_led(655.0 + (52.25 * i), 987.0, (i == shift) != global);
    }

    for (uint32_t i = 0; i < ARRAY_SIZE(kButtons); i++) {
        action_button(kButtons[i].x, kButtons[i].y, kButtons[i].upright, kButtons[i].action, kButtons[i].index);
    }
}

// The eight VARIATIONS buttons, which pick the morph group while Morph is lit
static void render_variations(void) {
    static const double x[NUM_MORPHS] = {1723.0, 1911.0, 2098.0, 2286.0, 2477.0, 2665.0, 2852.0, 3040.0};
    uint32_t            slot          = (uint32_t)gSlot % MAX_SLOTS;
    tModule *           module        = get_module_slot(slot, (uint32_t)locationMorph, (uint32_t)patchModuleMorph);
    uint32_t            lit           = !gFrontPanelMorph ? (uint32_t)gPatchDescr[slot].activeVariation
                                        : (gFrontPanelMorphEdit ? (uint32_t)gMorphGroupFocus : (uint32_t)NUM_MORPHS);

    printed(2466.0, 984.0, 0.5, 700.0, gFrontPanelMorph ? "MORPH GROUPS" : "VARIATIONS", (tRgb)RGB_WHITE);

    for (uint32_t i = 0; i < NUM_MORPHS; i++) {
        char text[24] = {0};

        snprintf(text, sizeof(text), "%u", (unsigned)(i + 1u));
        panel_led(x[i] + 79.0, 1025.0, i == lit);
        printed(x[i] + 112.0, 1026.0, 0.0, 60.0, text, (tRgb)RGB_WHITE);
        action_button(x[i], 1068.0, false, ePanelVariation, i);

        if (module != NULL) {
            printed(x[i] + 80.0, 1186.0, 0.5, 170.0, morph_group_name(module, i), kPanelText);
        }
    }

    panel_led(3275.0, 1025.0, gFrontPanelMorph);
    printed(3302.0, 1026.0, 0.0, 124.0, "Morph", (tRgb)RGB_WHITE);
    action_button(3261.0, 1068.0, false, ePanelMorph, 0);
}

// PATCH SETTINGS / GLOBAL PANEL and the PARAMETER PAGES buttons - notes §10
static void render_pages(void) {
    static const double rowY[NUM_PARAM_PAGES]       = {559.0, 686.0, 814.0, 937.0, 1065.0};
    static const double columnX[NUM_BANKS_PER_PAGE] = {3853.0, 4041.0, 4236.0};
    uint32_t            pages                       = view_pages_index();
    bool                onPages                     = (gFrontPanelView != eFrontPanelSettings);

    panel_led(4537.0, 143.0, gFrontPanelView == eFrontPanelSettings);
    panel_led(4537.0, 305.0, gFrontPanelView == eFrontPanelGlobal);
    tRectangle          button                      = panel_button(4502.0, 184.0, false, kButtonColour, false);

    register_click_region(button, eClickLayerPanel, settings_button_click, NULL);
    tip_at(button, "Patch Settings", "Gives the knobs the patch's own settings, such as voices, glide and bend. Shift or a double click shows the global pages.");

    for (uint32_t row = 0; row < NUM_PARAM_PAGES; row++) {
        panel_led(4469.0, rowY[row] + 43.0, onPages && (gFrontPanelPage[pages] == row));
        printed(4469.0, rowY[row] + 10.0, 0.5, 60.0, kRowLabel[row], (tRgb)RGB_WHITE);
        printed(4690.0, rowY[row] + 40.0, 0.0, 104.0, kRowName[row], kPanelText);
        sRowCtx[row] = row;
        button       = panel_button(4502.0, rowY[row], false, kButtonColour, false);
        register_click_region(button, eClickLayerPanel, row_click, &sRowCtx[row]);
        tip_at(button, kRowName[row], "Chooses this row of parameter pages for the eight knobs. The names are only a custom: any page can hold anything.");
    }

    for (uint32_t column = 0; column < NUM_BANKS_PER_PAGE; column++) {
        panel_led(columnX[column] + 77.0, 1025.0, onPages && (gFrontPanelBank[pages] == column));
        printed(columnX[column] + 112.0, 1026.0, 0.0, 50.0, kColumnLabel[column], (tRgb)RGB_WHITE);
        sColumnCtx[column] = column;
        button             = panel_button(columnX[column], 1065.0, false, kButtonColour, false);
        register_click_region(button, eClickLayerPanel, column_click, &sColumnCtx[column]);
        tip_at(button, "Page", "Chooses one of the three parameter pages in the row.");
    }
}

// A wheel in its slot, standing up or lying across: its length and width - notes §15
static void render_wheel(double x, double y, double length, double wide, bool upright, tPlayControl control) {
    double     value = play_value(control);
    double     from  = upright ? at_y(y + length) : at_x(x);
    tRectangle well  = upright ? area(x, y, wide, length) : area(x, y, length, wide);

    block(well.coord.x, well.coord.y, well.size.w, well.size.h, kBezelColour);

    for (int i = 0; i < 24; i++) {   // round, lit from the front
        double step = (length - 24.0) / 24.0, bend = fabs(i - 11.5) / 11.5;
        double at = 12.0 + (step * i), slim = 10.0 + (14.0 * bend * bend);
        tRgb   c = mixed(kWheelColour, (tRgb)RGB_BLACK, 0.55 * bend * bend);

        if (upright) {
            block(at_x(x + slim), at_y(y + at), (wide - (2.0 * slim)) * sScale, (step * sScale) + 0.4, c);
        } else {
            block(at_x(x + at), at_y(y + slim), (step * sScale) + 0.4, (wide - (2.0 * slim)) * sScale, c);
        }
    }

    double     dot   = (40.0 + (value * (length - 80.0))) * sScale;
    double     dotX = upright ? at_x(x + (wide / 2.0)) : (from + dot), dotY = upright ? (from - dot) : at_y(y + (wide / 2.0));

    disc(dotX, dotY, 17.0 * sScale, (tRgb){0.20, 0.42, 0.10});
    disc(dotX, dotY, 13.0 * sScale, (tRgb){0.56, 0.88, 0.29});
    register_click_region_copy(well, eClickLayerPanel, play_click, &control, sizeof(control));

    switch (control) {
        case ePlayWheel:         tip_at(well, "Modulation wheel", "Moves morph group 1, which is the wheel's.");
            break;

        case ePlayGlobalWheel1:  tip_at(well, "Global wheel 1", "A wheel for the whole performance, read by any patch with a module that listens for it.");
            break;

        case ePlayGlobalWheel2:  tip_at(well, "Global wheel 2", "A second wheel for the whole performance, read by any patch with a module that listens for it.");
            break;

        case ePlayCtrlPedal:     tip_at(well, "Control pedal", "Stands in for a foot pedal, and moves morph group 6, which is the pedal's.");
            break;

        default:
            break;
    }
}

static void render_performance_controls(void) {
    tRectangle   well    = area(486.0, 1469.0, 321.0, 124.0);
    double       handleX = 646.5 + (play_value(ePlayStick) * FP_STICK_TRAVEL);
    tPlayControl stick   = ePlayStick;
    tPlayControl sustain = ePlaySustain;

    block(at_x(60.0), at_y(1200.0), 953.0 * sScale, 1145.0 * sScale, kFrameColour);
    render_triangle(mainArea, (tTriangle){{at_x(60.0), at_y(2345.0)}, {953.0 * sScale, 0.0}, {953.0 * sScale, 275.0 * sScale}});

    block(well.coord.x, well.coord.y, well.size.w, well.size.h, kBezelColour);

    for (int i = 0; i < 16; i++) {   // hollowed, from side to side
        double bend = fabs(i - 7.5) / 7.5;

        block(at_x(handleX - 56.0 + (i * 7.0)), at_y(1475.0), (7.0 * sScale) + 0.4, 112.0 * sScale, mixed(mixed(kStickColour, (tRgb)RGB_WHITE, 0.25 * (1.0 - bend)), (tRgb)RGB_BLACK, 0.45 * bend * bend));
    }

    register_click_region_copy(well, eClickLayerPanel, play_click, &stick, sizeof(stick));
    tip_at(well, "Pitch stick", "Bends the pitch down to the left and up to the right, and springs back when let go.");

    panel_led(230.0, 1452.0, play_value(ePlaySustain) >= 0.5);
    tRectangle   pedal   = panel_button(150.0, 1494.0, false, kButtonColour, false);

    register_click_region_copy(pedal, eClickLayerPanel, play_click, &sustain, sizeof(sustain));
    tip_at(pedal, "Sustain pedal", "Stands in for the pedal: one click holds the notes, another lets them go.");

    render_wheel(853.0, 1708.0, 513.0, 78.0, true, ePlayWheel);
    plate(110.0, 1690.0, 740.0, 2010.0, kStripColour);
    render_wheel(170.0, 1764.0, 510.0, 84.0, false, ePlayGlobalWheel1);
    render_wheel(170.0, 1890.0, 510.0, 84.0, false, ePlayGlobalWheel2);
    render_wheel(170.0, 2080.0, 510.0, 84.0, false, ePlayCtrlPedal);
}

// notes §18
static void render_keys(double whiteW, double bottom) {
    double     x = at_x(FP_KEYS_LEFT), y = at_y(FP_KEYS_TOP);
    double     wide = whiteW * sScale;
    double     h    = fmin(bottom - y, wide * FP_KEY_LONG);
    tRectangle all  = {{x, y}, {wide * FP_KEYS_WHITE, h}};
    double     at   = x;

    for (uint32_t i = 0; i < FP_SPLITS; i++) {
        panel_led(FP_KEYS_LEFT + (kSplitWhite[i] * whiteW), 1290.0, split_point() == i);
    }

    sKeysDrawn = 0;

    if (h < 40.0) {
        return;
    }
    block(x - 2.0, y - 2.0, all.size.w + 4.0, h + 4.0, (tRgb)RGB_BLACK);

    for (uint32_t i = 0; i < FP_KEYS; i++) {
        double blackW = wide * 0.58;

        sKeyRect[i] = key_is_black(i) ? (tRectangle){{
                                                         at - (blackW / 2.0), y
                                                     }, {
                                                         blackW, h * 0.60
                                                     }
        }
                                                                                                   : (tRectangle){{
                                                                                                                      at, y
                                                                                                                  }, {
                                                                                                                      wide - 1.0, h
                                                                                                                  }
        };
        at         += key_is_black(i) ? 0.0 : wide;
    }

    sKeysDrawn = FP_KEYS;

    for (uint32_t pass = 0; pass < 2u; pass++) {
        for (uint32_t i = 0; i < FP_KEYS; i++) {
            tRectangle k    = sKeyRect[i];
            bool       held = ((int32_t)i == sKeyHeld);

            if (key_is_black(i) != (pass == 1u)) {
                continue;
            }

            if (pass == 0u) {
                double lip = held ? 1.0 : 3.0;

                block(k.coord.x, k.coord.y, k.size.w, k.size.h, held ? (tRgb){0.80, 0.79, 0.73}
                                                                                                : (tRgb){0.92, 0.91, 0.86});
                block(k.coord.x, k.coord.y + k.size.h - lip, k.size.w, lip, (tRgb){0.66, 0.65, 0.60});
            } else {
                double lip = held ? 2.0 : 5.0;

                block(k.coord.x, k.coord.y, k.size.w, k.size.h, (tRgb){0.05, 0.05, 0.07});
                block(k.coord.x + 1.5, k.coord.y, k.size.w - 3.0, k.size.h - lip, held ? (tRgb){0.13, 0.13, 0.15}
                                                                                                                  : (tRgb){0.20, 0.20, 0.22});
            }
        }
    }

    register_click_region(all, eClickLayerPanel, keys_click, NULL);
}

// notes §8
void front_panel_render(void) {
    double renderW = get_render_width() / gGlobalGuiScale;
    double renderH = get_render_height() / gGlobalGuiScale;
    double top     = MENU_BAR_HEIGHT + TOP_BAR_HEIGHT + palette_band_height();
    double tall    = (renderH - top) / FP_TALL;
    double wide    = FP_NARROW;
    double whiteW  = FP_KEY_W;

    // notes §14 - narrowed until its lettering would be too small, then at its own proportions
    sScale = fmin(renderW / FP_NARROW, tall);

    if (sScale > FP_SMALLEST) {
        sScale = fmax(FP_SMALLEST, fmin(renderW / FP_WIDE, tall));
        wide   = fmin(FP_WIDE, renderW / sScale);
    }
    sLeft  = fmax(0.0, (renderW - (wide * sScale)) / 2.0);
    sTop   = top;
    whiteW = (wide - FP_KEYS_LEFT - (FP_WIDE - FP_KEYS_LEFT - (FP_KEYS_WHITE * FP_KEY_W))) / FP_KEYS_WHITE;

    for (uint32_t i = 0; i < FP_POSITIONS; i++) {
        sKnobCtx[i]   = i;
        sButtonCtx[i] = i;
    }

    set_click_region_clip(NULL);

    tip_cover((tRectangle){{0.0, top}, {renderW, renderH - top}});
    block(0.0, top, renderW, renderH - top, kCasingColour);
    block(0.0, top, renderW, 2.0, kCasingLight);
    block(at_x(1013.0), at_y(1335.0), (wide - 1013.0) * sScale, 24.0 * sScale, kCasingDark);
    render_performance_controls();
    render_plates();
    render_keys(whiteW, renderH - 6.0);

    if (wide > 5600.0) {
        double h = 210.0 * sScale;

        set_rgb_colour(kFrameColour);
        render_text(mainArea, (tRectangle){{at_x(((4876.0 + wide) / 2.0) + 180.0) - (get_text_width("G2Alike", h, eNoCache) / 2.0), at_y(760.0)}, {BLANK_SIZE, h}}, "G2Alike");
    }

    for (uint32_t i = 0; i < ARRAY_SIZE(kPrinted); i++) {
        printed(kPrinted[i].x, kPrinted[i].y, kPrinted[i].lean, kPrinted[i].wide, kPrinted[i].text, kPrinted[i].second ? kPanelText : (tRgb)RGB_WHITE);
    }

    render_system_section();

    for (uint32_t position = 0; position < FP_POSITIONS; position++) {   // what each holds in Patch Settings, printed above it
        if ((position % 2u) == 0u) {
            lcd(kDisplayX[position / 2u], FP_DISPLAY_Y);
        }

        if ((position != 2u) && (position != 3u)) {
            printed(column_x(position), 128.0, 0.5, 270.0, (position == 1u) ? "Voice Mode" : ((position == 6u) ? "Pitch Bend" : kSettings[position].title), (position == 0u) ? kPanelText : (tRgb)RGB_WHITE);
        }
        knob_outline(position);
    }

    for (uint32_t position = 0; position < FP_POSITIONS; position++) {
        if (gFrontPanelView == eFrontPanelSettings) {
            render_settings_position(position);
        } else {
            render_page_position(position);
        }
    }

    render_variations();
    render_pages();
}

#ifdef __cplusplus
}
#endif
