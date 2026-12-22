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

#include "defs.h"           // this application's values for the shared defs
#include "frontPanel.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "types.h"
#include "dataBase.h"
#include "globalVars.h"
#include "menus.h"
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

// notes §14 - the layout, in mainArea units
#define FP_CASING             (8.0)       // the red casing showing round the navy
#define FP_FRAME              (8.0)       // the navy round the two slate sections
#define FP_SYSTEM_W           (290.0)
#define FP_SECTION_H          (324.0)
#define FP_INSET              (14.0)
#define FP_GAP                (12.0)      // between the four displays
#define FP_PAGE_COLUMN_W      (150.0)
#define FP_DISPLAY_MIN_W      (170.0)
#define FP_DISPLAY_MAX_W      (252.0)     // what the system section holds
#define FP_DISPLAY_LINES      (3)         // on every display, the main one too: all five are one size
#define FP_BEZEL              (5.0)       // round each display
#define FP_DISPLAY_Y          (28.0)      // from the section's top
#define FP_DIAL               (36.0)
#define FP_RING               (36.0)      // the LED ring's housing, a radius
#define FP_RING_LEDS          (15)
#define FP_LED                (4.5)       // a radius
#define FP_BUTTON_W           (40.0)
#define FP_BUTTON_H           (18.0)
#define FP_STRIP_H            (74.0)      // the VARIATIONS strip
#define FP_DOUBLE_PRESS_MS    (400.0)
#define FP_TONGUE_H           (226.0)
#define FP_TONGUE_SLANT       (26.0)
#define FP_WHEEL_W            (24.0)
#define FP_WHEEL_H            (108.0)
#define FP_STICK_W            (96.0)
#define FP_STICK_H            (30.0)
#define FP_STICK_TRAVEL       (28.0)      // each way
#define FP_POSITIONS          (NUM_KNOBS_PER_BANK)

// notes §13 - sampled from the manual's picture of the panel (p.25)
static const tRgb        kCasingColour                    = {0.73, 0.16, 0.19};
static const tRgb        kFrameColour                     = {0.18, 0.15, 0.37}; // the navy surround
static const tRgb        kPanelColour                     = {0.57, 0.63, 0.67}; // the control area
static const tRgb        kStripColour                     = {0.47, 0.51, 0.54}; // the darker strips on it
static const tRgb        kBezelColour                     = {0.14, 0.12, 0.13};
static const tRgb        kDisplayColour                   = {0.55, 0.75, 0.25}; // the LCDs
static const tRgb        kLedLit                          = {0.91, 0.24, 0.18};
static const tRgb        kLedOff                          = {0.36, 0.37, 0.40};
static const tRgb        kButtonColour                    = {0.17, 0.16, 0.18};
static const tRgb        kPanelText                       = {0.18, 0.15, 0.37}; // printed in the frame's navy, or in white
static const tRgb        kWheelColour                     = {0.62, 0.62, 0.64};
static const tRgb        kStickColour                     = {0.68, 0.66, 0.38};

static const char *const kRowLabel[NUM_PARAM_PAGES]       = {"A", "B", "C", "D", "E"};
static const char *const kRowName[NUM_PARAM_PAGES]        = {"Osc", "LFO", "Env", "Filter", "Effect"};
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
} tPlayControl;

typedef struct {
    bool         active;
    tPlayControl control;
    tCoord       start;
    double       startValue;
} tPlayDrag;

static tPlayDrag  sPlay;

// notes §16 - where a panel button was pressed, until it is let go
#define NOT_HELD    ((tCoord){-1.0, -1.0})
static tCoord     sHeldAt = {-1.0, -1.0};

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
    ePanelKeyboard,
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
            true, control, coord, play_value(control)
        };
    } else if ((phase == eClickRelease) || (phase == eClickReleaseOutside)) {
        play_release();
    }
}

static bool play_motion(tCoord coord) {
    if (!sPlay.active) {
        return false;
    }
    double moved = (sPlay.control == ePlayStick) ? ((coord.x - sPlay.start.x) / FP_STICK_TRAVEL)
                                                 : ((sPlay.start.y - coord.y) / (FP_WHEEL_H - 16.0));

    play_set(sPlay.control, sPlay.startValue + moved);
    return true;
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

static void panel_button_click(tCoord coord, eClickPhase phase, void * userData) {
    const tPanelButtonCtx * ctx  = (const tPanelButtonCtx *)userData;
    uint32_t                slot = (uint32_t)gSlot % MAX_SLOTS;

    button_held(coord, phase);

    if (phase != eClickRelease) {
        return;
    }

    switch (ctx->action) {
        case ePanelSlot:
            topbar_select_slot(ctx->index);
            break;

        case ePanelVariation:

            if (gFrontPanelMorph) {   // notes §17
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
            uint32_t old  = setting_value(&kOctaveShift, slot);
            uint32_t next = (ctx->index == 0u) ? ((old > 0u) ? (old - 1u) : 0u) : (uint32_t)fmin(old + 1.0, kOctaveShift.count - 1.0);

            if (next != old) {
                setting_set(&kOctaveShift, slot, next);
                setting_push_undo(&kOctaveShift, slot, old, next);
            }
            break;
        }
        case ePanelKeyboard:
        default:

            if (gVirtualKeyboard.active) {
                close_virtual_keyboard_panel();
            } else {
                open_virtual_keyboard_panel();
            }
            break;
    }
    synthlib_request_redraw();
}

// ─── Drag ────────────────────────────────────────────────────────────────────

bool front_panel_drag_motion(tCoord coord, double rawX, double rawY) {
    if (play_motion(coord)) {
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

static void fit_text(char * dst, size_t dstSize, const char * src, double maxWidth) {
    size_t length = strlen(src);

    if (length >= dstSize) {
        length = dstSize - 1;
    }
    memcpy(dst, src, length);
    dst[length] = '\0';

    while ((length > 0) && (get_text_width(dst, STANDARD_TEXT_HEIGHT, eNoCache) > maxWidth)) {
        length--;
        dst[length] = '\0';
    }
}

// Centred on its position's centre line and cut to the width it has - notes §11
static void display_line(double centreX, double y, double width, const char * text) {
    char   fitted[64] = {0};
    double textW      = 0.0;

    fit_text(fitted, sizeof(fitted), text, width);
    textW = get_text_width(fitted, STANDARD_TEXT_HEIGHT, eNoCache);
    render_text(mainArea, (tRectangle){{centreX - (textW / 2.0), y}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, fitted);
}

// Printed on the panel, centred on x
static void printed(double centreX, double y, const char * text, tRgb colour) {
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{centreX - (get_text_width(text, STANDARD_TEXT_HEIGHT, eNoCache) / 2.0), y}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, text);
}

static void disc(double x, double y, double radius, tRgb colour) {
    set_rgb_colour(colour);
    render_circle_part(mainArea, (tCoord){x, y}, radius, 28, 0, 28);
}

static void panel_led(double x, double y, bool lit) {
    if (lit) {
        set_rgba_colour((tRgba){kLedLit.red, kLedLit.green, kLedLit.blue, 0.30});
        render_circle_part(mainArea, (tCoord){x, y}, FP_LED + 3.0, 28, 0, 28);
    }
    disc(x, y, FP_LED, kBezelColour);
    disc(x, y, FP_LED - 1.0, lit ? kLedLit : kLedOff);
}

// A black rubber button, unlabelled: what it does is printed beside it and its LED says the rest - notes §12
static tRectangle panel_button(double centreX, double y, double width) {
    tRectangle rect = {{centreX - (width / 2.0), y}, {width, FP_BUTTON_H}};
    bool       held = within_rectangle(sHeldAt, rect);   // notes §16
    double     line = held ? 6.5 : 5.0;

    if (held) {
        draw_button_next_pressed();
    }
    rect = draw_button_face(mainArea, rect, kButtonColour);
    set_rgba_colour((tRgba){1.0, 1.0, 1.0, held ? 0.20 : 0.50});
    render_line(mainArea, (tCoord){rect.coord.x + 7.0, rect.coord.y + line}, (tCoord){rect.coord.x + rect.size.w - 7.0, rect.coord.y + line}, 1.0);
    return rect;
}

static void action_button(double centreX, double y, double width, tPanelAction action, uint32_t index) {
    tPanelButtonCtx ctx = {action, index};

    register_click_region_copy(panel_button(centreX, y, width), eClickLayerPanel, panel_button_click, &ctx, sizeof(ctx));
}

// The ring of LEDs round a knob, one lit for where it stands; none when `lit` is false - notes §13
static void knob_ring(double centreX, double centreY, bool lit, double fraction) {
    int at = lit ? (int)lround(fmax(0.0, fmin(1.0, fraction)) * (FP_RING_LEDS - 1)) : -1;

    disc(centreX, centreY, FP_RING + 3.0, kStripColour);
    disc(centreX, centreY, FP_RING, kBezelColour);

    for (int i = 0; i < FP_RING_LEDS; i++) {
        double angle = value_to_angle((uint32_t)i, FP_RING_LEDS);

        set_rgb_colour((i == at) ? kLedLit : kLedOff);
        render_ring_part_angle(mainArea, (tCoord){centreX, centreY}, FP_RING - 11.0, FP_RING - 3.0, angle - 5.0, angle + 5.0, 4);
    }
}

static double knob_fraction(uint32_t value, uint32_t range) {
    return (range > 1u) ? ((double)value / (double)(range - 1u)) : 0.0;
}

// Its lines of text and a margin
static double display_height(void) {
    return 4.0 + (STANDARD_TEXT_HEIGHT * (double)FP_DISPLAY_LINES) + 4.0;
}

static double display_line_y(double displayTop, uint32_t line) {
    return displayTop + 4.0 + (STANDARD_TEXT_HEIGHT * (double)line);
}

static void lcd(double x, double y, double width) {
    set_rgb_colour(kBezelColour);
    render_rectangle(mainArea, (tRectangle){{x - FP_BEZEL, y - FP_BEZEL}, {width + (FP_BEZEL * 2.0), display_height() + (FP_BEZEL * 2.0)}});
    set_rgb_colour(kDisplayColour);
    render_rectangle(mainArea, (tRectangle){{x, y}, {width, display_height()}});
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

// The LED and button under a position's knob
static tRectangle position_button(double centreX, double y, bool lit) {
    panel_led(centreX, y - 9.0, lit);
    return panel_button(centreX, y, FP_BUTTON_W);
}

// One knob/button position on the Parameter Pages - notes §2
static void render_page_position(uint32_t position, double cellX, double cellW, double displayTop, double dialY, double buttonY) {
    tKnobTarget target                     = position_target(position);
    double      centreX                    = cellX + (cellW / 2.0);
    double      textW                      = cellW - 8.0;
    tRectangle  dialRect                   = {{centreX - (FP_DIAL / 2.0), dialY}, {FP_DIAL, FP_DIAL}};
    char        name[CLAVIA_NAME_SIZE + 8] = {0};
    char        valueText[32]              = {0};
    uint32_t    variation                  = 0;
    uint32_t    value                      = 0;

    set_rgb_colour((tRgb)RGB_BLACK);

    if (!target.assigned) {
        display_line(centreX, display_line_y(displayTop, 0), textW, "--");
        knob_ring(centreX, dialY + (FP_DIAL / 2.0), false, 0.0);
        (void)render_dial(mainArea, dialRect, 0, 128, 0, (tRgb)RGB_GREY_5);
        sButtonRect[position] = position_button(centreX, buttonY, false);
        register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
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
        display_line(centreX, display_line_y(displayTop, 0), textW, name);
    }

    if (position_is_button(position)) {
        // A button assignment: the knob is blank, the lit button carries it
        param_value_name(&target, value, valueText, sizeof(valueText));
        knob_ring(centreX, dialY + (FP_DIAL / 2.0), false, 0.0);
        (void)render_dial(mainArea, dialRect, 0, 128, 0, (tRgb)RGB_GREY_5);
        sButtonRect[position] = position_button(centreX, buttonY, value != 0u);
        register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
    } else if (canvas_drags(&target)) {
        // notes §2 - the canvas's own dial, its text drawn here instead, centred
        knob_ring(centreX, dialY + (FP_DIAL / 2.0), true, knob_fraction(value, paramLocationList[target.paramRef].range));
        set_param_render_area(mainArea);
        set_dial_text_hidden(true);
        (void)render_param_common(dialRect, target.module, target.paramRef, target.paramIndex);
        set_dial_text_hidden(false);
        set_param_render_area(moduleArea);
        snprintf(valueText, sizeof(valueText), "%s", render_param_last_value_text());
        sButtonRect[position] = position_button(centreX, buttonY, false);
        register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
    } else {
        // notes §9 - a switch or a list on the knob: the panel's dial, stepping through its values
        param_value_name(&target, value, valueText, sizeof(valueText));
        knob_ring(centreX, dialY + (FP_DIAL / 2.0), true, knob_fraction(value, paramLocationList[target.paramRef].range));
        dialRect              = render_dial(mainArea, dialRect, value, paramLocationList[target.paramRef].range, 0, (tRgb)RGB_GREY_5);
        register_click_region(dialRect, eClickLayerPanel, param_knob_click, &sKnobCtx[position]);
        sButtonRect[position] = position_button(centreX, buttonY, false);
        register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
    }
    set_rgb_colour((tRgb)RGB_BLACK);
    display_line(centreX, display_line_y(displayTop, 1), textW, param_pages_knob_param_label(&target));
    display_line(centreX, display_line_y(displayTop, 2), textW, valueText);
}

// notes §17 - lit for on; a choice that is never off (Poly/Mono/Legato, the arpeggio's range) lights nothing
static bool setting_led(const tSetting * button, uint32_t value) {
    if ((button->kind == eSettingMonoPoly) || (button->names == kArpRange)) {
        return false;
    }
    return value != button->minimum;
}

static void render_settings_position(uint32_t position, double cellX, double cellW, double displayTop, double dialY, double buttonY) {
    const tSettingPair * pair           = &kSettings[position];
    uint32_t             slot           = (uint32_t)gSlot % MAX_SLOTS;
    uint32_t             knobValue      = setting_value(&pair->knob, slot);
    uint32_t             buttonValue    = setting_value(&pair->button, slot);
    double               centreX        = cellX + (cellW / 2.0);
    double               textW          = cellW - 8.0;
    tRectangle           dialRect       = {{centreX - (FP_DIAL / 2.0), dialY}, {FP_DIAL, FP_DIAL}};
    char                 knobText[32]   = {0};
    char                 buttonText[32] = {0};

    setting_text(&pair->knob, knobValue, knobText, sizeof(knobText));

    // notes §17 - in Mono and Legato the voice count means nothing, and is not shown
    bool                 counts         = (pair->knob.kind != eSettingVoices) || (gPatchDescr[slot].monoPoly == monoPolyPoly);

    if (!counts) {
        knobText[0] = '\0';
    }
    setting_text(&pair->button, buttonValue, buttonText, sizeof(buttonText));

    set_rgb_colour((tRgb)RGB_BLACK);
    display_line(centreX, display_line_y(displayTop, 1), textW, knobText);
    display_line(centreX, display_line_y(displayTop, 2), textW, buttonText);

    knob_ring(centreX, dialY + (FP_DIAL / 2.0), counts, knob_fraction((knobValue >= pair->knob.minimum) ? (knobValue - pair->knob.minimum) : 0u, pair->knob.count));
    dialRect              = render_dial(mainArea, dialRect,
                                        (knobValue >= pair->knob.minimum) ? (knobValue - pair->knob.minimum) : 0u, pair->knob.count, 0, (tRgb)RGB_GREY_5);
    register_click_region(dialRect, eClickLayerPanel, setting_knob_click, &sKnobCtx[position]);

    sButtonRect[position] = position_button(centreX, buttonY, setting_led(&pair->button, buttonValue));
    register_click_region(sButtonRect[position], eClickLayerPanel, position_button_click, &sButtonCtx[position]);
}

// ─── The sections ────────────────────────────────────────────────────────────

// The main display, the slots, performance mode and octave shift - notes §14
static void render_system_section(double x, double y, double displayW) {
    uint32_t     slot     = (uint32_t)gSlot % MAX_SLOTS;
    uint32_t     pages    = view_pages_index();
    double       displayX = x + ((FP_SYSTEM_W - displayW) / 2.0);
    double       centreX  = x + (FP_SYSTEM_W / 2.0);
    double       textX    = displayX + 8.0;
    double       displayY = y + FP_DISPLAY_Y;
    double       rowY     = displayY + display_height() + FP_BEZEL + 14.0;
    char         line[64] = {0};
    const double step     = 50.0;

    (void)render_panel_shaded(mainArea, (tRectangle){{x, y}, {FP_SYSTEM_W, FP_SECTION_H}}, kPanelColour);
    printed(centreX, y + 7.0, "G2Alike", (tRgb)RGB_WHITE);

    lcd(displayX, displayY, displayW);
    set_rgb_colour((tRgb)RGB_BLACK);
    snprintf(line, sizeof(line), "%s: %s", kSlotLabel[slot], gGlobalSettings.slot[slot].patchName);
    render_text(mainArea, (tRectangle){{textX, display_line_y(displayY, 0)}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, line);
    snprintf(line, sizeof(line), "%s", (gGlobalSettings.perfMode == 0) ? "Patch mode" : ((gGlobalSettings.perfName[0] != '\0') ? gGlobalSettings.perfName : "Performance"));
    render_text(mainArea, (tRectangle){{textX, display_line_y(displayY, 1)}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, line);

    if (gFrontPanelView == eFrontPanelSettings) {
        snprintf(line, sizeof(line), "Patch Settings");
    } else {
        snprintf(line, sizeof(line), "%s %s%s", (gFrontPanelView == eFrontPanelGlobal) ? "Global page" : "Page",
                 kRowLabel[gFrontPanelPage[pages] % NUM_PARAM_PAGES], kColumnLabel[gFrontPanelBank[pages] % NUM_BANKS_PER_PAGE]);
    }
    render_text(mainArea, (tRectangle){{textX, display_line_y(displayY, 2)}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, line);

    // The slots, and performance mode beside them
    (void)render_panel_shaded(mainArea, (tRectangle){{x + 8.0, rowY}, {(step * 4.0) + 4.0, 76.0}}, kStripColour);
    printed(x + 10.0 + (step * 2.0), rowY + 6.0, "Slots", (tRgb)RGB_WHITE);

    for (uint32_t i = 0; i < MAX_SLOTS; i++) {
        double buttonX = x + 10.0 + (step * (i + 0.5));

        panel_led(buttonX - 7.0, rowY + 32.0, i == slot);
        printed(buttonX + 7.0, rowY + 26.0, kSlotLabel[i], (tRgb)RGB_WHITE);
        action_button(buttonX, rowY + 45.0, FP_BUTTON_W, ePanelSlot, i);
    }

    {
        double perfX = x + FP_SYSTEM_W - 38.0;

        printed(perfX, rowY + 2.0, "Perf", (tRgb)RGB_WHITE);
        printed(perfX, rowY + 14.0, "Mode", (tRgb)RGB_WHITE);
        panel_led(perfX, rowY + 35.0, gGlobalSettings.perfMode != 0);
        action_button(perfX, rowY + 45.0, FP_BUTTON_W, ePanelPerfMode, 0);
    }
    rowY += 94.0;

    // Octave shift: five LEDs over two buttons
    {
        double   octaveX = x + 10.0 + step;
        uint32_t shift   = setting_value(&kOctaveShift, slot);

        for (uint32_t i = 0; i < kOctaveShift.count; i++) {
            panel_led(octaveX + ((i - 2.0) * 16.0), rowY + 6.0, i == shift);
        }

        printed(octaveX, rowY + 16.0, "Octave Shift", (tRgb)RGB_WHITE);
        action_button(octaveX - (step / 2.0), rowY + 35.0, FP_BUTTON_W, ePanelOctave, 0);
        action_button(octaveX + (step / 2.0), rowY + 35.0, FP_BUTTON_W, ePanelOctave, 1);
        printed(octaveX - (step / 2.0), rowY + 57.0, "Down", kPanelText);
        printed(octaveX + (step / 2.0), rowY + 57.0, "Up", kPanelText);

        double   keysX   = x + 10.0 + (step * 3.5);

        panel_led(keysX, rowY + 6.0, gVirtualKeyboard.active);
        printed(keysX, rowY + 16.0, "Keyboard", (tRgb)RGB_WHITE);
        action_button(keysX, rowY + 35.0, FP_BUTTON_W, ePanelKeyboard, 0);
        printed(keysX, rowY + 57.0, "Show", kPanelText);
    }
}

// The eight VARIATIONS buttons, which pick the morph group while Morph is lit - notes §14
static void render_variations(double x, double y, double width) {
    uint32_t  slot   = (uint32_t)gSlot % MAX_SLOTS;
    double    step   = width / 9.0;
    tModule * module = get_module_slot(slot, (uint32_t)locationMorph, (uint32_t)patchModuleMorph);
    uint32_t  lit    = !gFrontPanelMorph ? (uint32_t)gPatchDescr[slot].activeVariation
                       : (gFrontPanelMorphEdit ? (uint32_t)gMorphGroupFocus : (uint32_t)NUM_MORPHS);

    (void)render_panel_shaded(mainArea, (tRectangle){{x, y}, {width, FP_STRIP_H}}, kStripColour);
    printed(x + (step * 4.0), y + 5.0, gFrontPanelMorph ? "MORPH GROUPS" : "VARIATIONS", (tRgb)RGB_WHITE);

    for (uint32_t i = 0; i < NUM_MORPHS; i++) {
        double buttonX  = x + (step * (i + 0.5));
        char   text[24] = {0};

        snprintf(text, sizeof(text), "%u", (unsigned)(i + 1u));
        panel_led(buttonX - 7.0, y + 26.0, i == lit);
        printed(buttonX + 7.0, y + 20.0, text, (tRgb)RGB_WHITE);
        action_button(buttonX, y + 36.0, FP_BUTTON_W, ePanelVariation, i);

        if (module != NULL) {
            fit_text(text, sizeof(text), morph_group_name(module, i), step - 4.0);
            printed(buttonX, y + 57.0, text, kPanelText);
        }
    }

    double morphX = x + (step * 8.5);

    panel_led(morphX - 20.0, y + 26.0, gFrontPanelMorph);
    printed(morphX + 6.0, y + 20.0, "Morph", (tRgb)RGB_WHITE);
    action_button(morphX, y + 36.0, FP_BUTTON_W, ePanelMorph, 0);
}

// PATCH SETTINGS / GLOBAL PANEL and the PARAMETER PAGES buttons - notes §10
static void render_page_column(double x, double y) {
    uint32_t   pages    = view_pages_index();
    bool       onPages  = (gFrontPanelView != eFrontPanelSettings);
    double     right    = x + FP_PAGE_COLUMN_W;
    double     settingX = x + (FP_PAGE_COLUMN_W / 2.0);
    double     rowX     = right - 68.0;
    double     rowY     = y + 126.0;
    double     rowStep  = 34.0;

    // Two LEDs, as printed: lit for the settings, or for the global pages
    panel_led(x + 14.0, y + 12.0, gFrontPanelView == eFrontPanelSettings);
    printed(settingX + 10.0, y + 6.0, "Patch Settings", (tRgb)RGB_WHITE);
    tRectangle settings = panel_button(settingX, y + 26.0, 60.0);

    register_click_region(settings, eClickLayerPanel, settings_button_click, NULL);
    panel_led(x + 14.0, y + 57.0, gFrontPanelView == eFrontPanelGlobal);
    printed(settingX + 10.0, y + 51.0, "Global Panel", kPanelText);

    (void)render_panel_shaded(mainArea, (tRectangle){{rowX - 46.0, y + 78.0}, {right - rowX + 40.0, FP_SECTION_H - 78.0 - 8.0}}, kStripColour);
    printed(rowX + 8.0, y + 84.0, "PARAMETER", (tRgb)RGB_WHITE);
    printed(rowX + 8.0, y + 96.0, "PAGES", (tRgb)RGB_WHITE);

    // The rows down the right, the columns across to the left of the last
    for (uint32_t row = 0; row < NUM_PARAM_PAGES; row++) {
        double rowTop = rowY + (row * rowStep);

        panel_led(rowX - 30.0, rowTop + (FP_BUTTON_H / 2.0), onPages && (gFrontPanelPage[pages] == row));
        printed(rowX - 30.0, rowTop - 9.0, kRowLabel[row], (tRgb)RGB_WHITE);
        sRowCtx[row] = row;
        register_click_region(panel_button(rowX, rowTop, FP_BUTTON_W), eClickLayerPanel, row_click, &sRowCtx[row]);
        printed(rowX + 40.0, rowTop + 3.0, kRowName[row], kPanelText);
    }
}

static void render_page_columns(double right, double y) {
    uint32_t pages   = view_pages_index();
    bool     onPages = (gFrontPanelView != eFrontPanelSettings);
    double   step    = 46.0;

    (void)render_panel_shaded(mainArea, (tRectangle){{right - (step * 3.0) - 6.0, y}, {(step * 3.0) + 6.0, FP_STRIP_H}}, kStripColour);

    for (uint32_t column = 0; column < NUM_BANKS_PER_PAGE; column++) {
        double buttonX = right - (step * (NUM_BANKS_PER_PAGE - column - 0.5)) - 3.0;

        panel_led(buttonX - 7.0, y + 26.0, onPages && (gFrontPanelBank[pages] == column));
        printed(buttonX + 7.0, y + 20.0, kColumnLabel[column], (tRgb)RGB_WHITE);
        sColumnCtx[column] = column;
        register_click_region(panel_button(buttonX, y + 36.0, FP_BUTTON_W), eClickLayerPanel, column_click, &sColumnCtx[column]);
    }
}

static void render_wheel(double centreX, double y, tPlayControl control, const char * name) {
    tRectangle well  = {{centreX - (FP_WHEEL_W / 2.0) - 4.0, y}, {FP_WHEEL_W + 8.0, FP_WHEEL_H}};
    tRectangle wheel = {{centreX - (FP_WHEEL_W / 2.0), y + 4.0}, {FP_WHEEL_W, FP_WHEEL_H - 8.0}};
    double     value = play_value(control);
    double     markY = wheel.coord.y + wheel.size.h - 4.0 - (value * (wheel.size.h - 8.0));

    set_rgb_colour(kBezelColour);
    render_rectangle(mainArea, well);
    (void)render_panel_shaded(mainArea, wheel, kWheelColour);

    // The ribs turn with it, closer together towards the ends as on a wheel seen from above
    for (int i = -12; i <= 24; i++) {
        double turn = (((i * 7.5) + 45.0) - (value * 60.0) - 45.0) * (M_PI / 180.0);

        if ((turn > -1.45) && (turn < 1.45)) {
            double ribY = wheel.coord.y + (wheel.size.h / 2.0) + (sin(turn) * ((wheel.size.h / 2.0) - 3.0));

            set_rgba_colour((tRgba){0.0, 0.0, 0.0, 0.10 + (0.25 * (1.0 - cos(turn)))});
            render_line(mainArea, (tCoord){wheel.coord.x + 2.0, ribY}, (tCoord){wheel.coord.x + wheel.size.w - 2.0, ribY}, 1.0);
        }
    }

    set_rgb_colour(kLedLit);
    render_rectangle(mainArea, (tRectangle){{wheel.coord.x + 2.0, markY - 1.5}, {wheel.size.w - 4.0, 3.0}});
    printed(centreX, y + FP_WHEEL_H + 5.0, name, (tRgb)RGB_WHITE);
    register_click_region_copy(well, eClickLayerPanel, play_click, &control, sizeof(control));
}

// The pitch stick, the wheels and the pedals, on the navy beside the keys - notes §15
static void render_performance_controls(double x, double y) {
    double       width   = FP_SYSTEM_W + (FP_FRAME * 2.0);
    double       low     = y + FP_TONGUE_H;
    double       step    = width / 4.0;
    tRectangle   well    = {{x + 24.0, y + 14.0}, {FP_STICK_W, FP_STICK_H}};
    double       handleX = well.coord.x + (FP_STICK_W / 2.0) + (play_value(ePlayStick) * FP_STICK_TRAVEL);
    double       pedalX  = x + (step * 3.0);
    tPlayControl stick   = ePlayStick;
    tPlayControl sustain = ePlaySustain;

    set_rgb_colour(kFrameColour);
    render_rectangle(mainArea, (tRectangle){{x, y - 1.0}, {width, FP_TONGUE_H - FP_TONGUE_SLANT + 1.0}});
    render_triangle(mainArea, (tTriangle){{x, low - FP_TONGUE_SLANT}, {width, 0.0}, {width, FP_TONGUE_SLANT}});

    set_rgb_colour(kBezelColour);
    render_rectangle(mainArea, well);
    (void)render_panel_shaded(mainArea, (tRectangle){{handleX - 17.0, well.coord.y + 2.0}, {34.0, FP_STICK_H - 4.0}}, kStickColour);
    printed(well.coord.x + (FP_STICK_W / 2.0), well.coord.y + FP_STICK_H + 4.0, "Pitch Stick", (tRgb)RGB_WHITE);
    register_click_region_copy(well, eClickLayerPanel, play_click, &stick, sizeof(stick));

    panel_led(pedalX - 34.0, well.coord.y + (FP_STICK_H / 2.0), play_value(ePlaySustain) >= 0.5);
    register_click_region_copy(panel_button(pedalX, well.coord.y + 6.0, 50.0), eClickLayerPanel, play_click, &sustain, sizeof(sustain));
    printed(pedalX, well.coord.y + FP_STICK_H + 4.0, "Sustain Pedal", (tRgb)RGB_WHITE);

    render_wheel(x + (step * 0.5), y + 70.0, ePlayWheel, "Mod Wheel");
    render_wheel(x + (step * 1.5), y + 70.0, ePlayGlobalWheel1, "Global 1");
    render_wheel(x + (step * 2.5), y + 70.0, ePlayGlobalWheel2, "Global 2");
    render_wheel(x + (step * 3.5), y + 70.0, ePlayCtrlPedal, "Ctrl Pedal");
}

// notes §8
void front_panel_render(void) {
    double renderW    = get_render_width() / gGlobalGuiScale;
    double renderH    = get_render_height() / gGlobalGuiScale;
    double top        = MENU_BAR_HEIGHT + TOP_BAR_HEIGHT + palette_band_height();
    double fixedW     = (FP_CASING * 2.0) + (FP_FRAME * 3.0) + FP_SYSTEM_W + FP_PAGE_COLUMN_W + (FP_INSET * 2.0) + (FP_GAP * 3.0);
    double displayW   = fmin(FP_DISPLAY_MAX_W, fmax(FP_DISPLAY_MIN_W, (renderW - fixedW) / 4.0));
    double soundW     = (displayW * 4.0) + (FP_GAP * 3.0) + (FP_INSET * 2.0) + FP_PAGE_COLUMN_W;
    double panelW     = FP_SYSTEM_W + soundW + (FP_FRAME * 3.0);
    double x0         = fmax(FP_CASING, (renderW - panelW) / 2.0);
    double y0         = top + FP_CASING;
    double sectionY   = y0 + FP_FRAME;
    double soundX     = x0 + (FP_FRAME * 2.0) + FP_SYSTEM_W;
    double displaysX  = soundX + FP_INSET;
    double displayTop = sectionY + FP_DISPLAY_Y;
    double dialY      = displayTop + display_height() + FP_BEZEL + 14.0 + FP_RING - (FP_DIAL / 2.0);
    double buttonY    = dialY + (FP_DIAL / 2.0) + FP_RING + 26.0;
    double stripY     = sectionY + FP_SECTION_H - FP_STRIP_H - 8.0;
    double pageX      = soundX + soundW - FP_PAGE_COLUMN_W;

    for (uint32_t i = 0; i < FP_POSITIONS; i++) {
        sKnobCtx[i]   = i;
        sButtonCtx[i] = i;
    }

    set_click_region_clip(NULL);

    set_rgb_colour(kCasingColour);
    render_rectangle(mainArea, (tRectangle){{0.0, top}, {renderW, renderH - top}});
    (void)render_panel_shaded(mainArea, (tRectangle){{x0, y0}, {panelW, FP_SECTION_H + (FP_FRAME * 2.0)}}, kFrameColour);
    render_performance_controls(x0, y0 + FP_SECTION_H + (FP_FRAME * 2.0));

    render_system_section(x0 + FP_FRAME, sectionY, displayW);
    (void)render_panel_shaded(mainArea, (tRectangle){{soundX, sectionY}, {soundW, FP_SECTION_H}}, kPanelColour);
    (void)render_panel_shaded(mainArea, (tRectangle){{soundX + 6.0, sectionY + 4.0}, {(displayW * 4.0) + (FP_GAP * 3.0) + (FP_INSET * 2.0) - 12.0, 40.0}}, kStripColour);

    // The four displays, each over two knobs and two buttons, headed by the patch settings printed there
    for (uint32_t display = 0; display < (FP_POSITIONS / 2u); display++) {
        double displayX = displaysX + (display * (displayW + FP_GAP));

        lcd(displayX, displayTop, displayW);

        for (uint32_t half = 0; half < 2u; half++) {
            uint32_t position = (display * 2u) + half;
            double   cellX    = displayX + (half * (displayW / 2.0));

            printed(cellX + (displayW / 4.0), sectionY + 7.0, kSettings[position].title, (tRgb)RGB_WHITE);

            if (gFrontPanelView == eFrontPanelSettings) {
                render_settings_position(position, cellX, displayW / 2.0, displayTop, dialY, buttonY);
            } else {
                render_page_position(position, cellX, displayW / 2.0, displayTop, dialY, buttonY);
            }
        }
    }

    render_page_column(pageX, sectionY);
    render_page_columns(pageX - 6.0 + 24.0, stripY);
    render_variations(displaysX - 6.0, stripY, pageX - 6.0 + 24.0 - (46.0 * 3.0) - 18.0 - displaysX + 6.0);
}

#ifdef __cplusplus
}
#endif
