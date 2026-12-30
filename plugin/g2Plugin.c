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
// Notes: Docs/code-notes/g2Plugin.c.md - "// notes §k" refers there.

// notes §1

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "frontPanel.h"
#include "synthlibGlobals.h"
#include "sysIncludes.h"
#include "defs.h"                   // TARGET_FRAME_BUFF_WIDTH / _HEIGHT - the locked canvas ratio

#include "synthlibPlugin.h"
#include "synthlibCtlPoints.h"

#define SYNTHLIB_CC_IN_REST    (0.5 / 127.0)    // notes §23: between two values, which no controller can send
#include "synthlibCcIn.h"

#include "globalVars.h"             // the document, and the names that are macros onto it
#include "undo.h"
#include "dataBase.h"               // init_patch(), slot_has_modules()
#include "moduleResourcesAccess.h"  // module_param_values()
#include "patchParamsResources.h"
#include "synthlibLog.h"
#include "synthlibTap.h"
#include "meterView.h"
#include "g2Draw.h"
#include "slotSets.h"
#include "soundEngine.h"
#include "noteStack.h"
#include "prefs.h"
#include "splitView.h"              // SPLIT_POS_MAX - the divider the record carries
#include "g2Patch.h"
#include "programBanks.h"
#include "g2Menu.h"
#include "menus.h"                  // create_module_at()
#include "patchWrite.h"             // the instance as a .prf2 image, for the host's project
#include "g2Prefs.h"
#include "appMenuBar.h"
#include "g2View.h"

// ------------------------------------------------------------------------------------------------
// Identity
// ------------------------------------------------------------------------------------------------

// notes §2
static const uint8_t gProcessorUid[16] = {
    0x7D, 0x14, 0xB0, 0x3C, 0x6E, 0x28, 0x4A, 0x97,
    0x8C, 0x5F, 0x1D, 0x62, 0xB9, 0x3A, 0x47, 0xE1
};

static const uint8_t gControllerUid[16] = {
    0x2B, 0x69, 0xF5, 0x8D, 0x41, 0xA7, 0x0C, 0x36,
    0x95, 0xE2, 0x84, 0xBF, 0x1D, 0x60, 0x35, 0xCA
};

// notes §26 - the effect's own, under the same warning
static const uint8_t gFxProcessorUid[16] = {
    0x3A, 0xD1, 0x5E, 0x92, 0x07, 0xBC, 0x4F, 0x68,
    0xA1, 0x2D, 0xE6, 0x73, 0x58, 0x0B, 0xC4, 0x9F
};

static const uint8_t gFxControllerUid[16] = {
    0xC8, 0x25, 0x7B, 0x1E, 0x96, 0xF3, 0x4D, 0x0A,
    0xB7, 0x6C, 0x32, 0xD9, 0x81, 0x5F, 0xE4, 0x13
};

#define FOUR_CC(a, b, c, d)    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | \
                                ((uint32_t)(c) << 8) | (uint32_t)(d))

// 'aumu' is kAudioUnitType_MusicDevice - an instrument. The subtype and manufacturer are ours, and
// carry the same "never change these" warning as the VST3 ids above; the manufacturer code is
// shared with any future Audio Unit from these projects.
#define G2_AU_TYPE            FOUR_CC('a', 'u', 'm', 'u')
#define G2_AU_SUBTYPE         FOUR_CC('G', '2', 'a', 'l')
#define G2_AU_FX_TYPE         FOUR_CC('a', 'u', 'f', 'x')
#define G2_AU_FX_SUBTYPE      FOUR_CC('G', '2', 'f', 'x')
#define G2_AU_MANUFACTURER    FOUR_CC('C', 'P', 'u', 'r')
#ifndef G2_AU_VERSION                         // do-plugin passes both, from the release
#define G2_AU_VERSION         (0x00000100)     // 0.1.0, as 0xMMMMmmbb
#endif
#ifndef G2_BUNDLE_VERSION
#define G2_BUNDLE_VERSION     "0.1.0"
#endif

// MUST MATCH CFBundleIdentifier IN THE .component's Info.plist. The Audio Unit wrapper looks its own
// bundle up by this string to tell a host where the editor's view class lives; a mismatch is a
// plug-in that loads, plays, and has no editor. do-plugin writes both from one place.
#define G2_AU_BUNDLE_ID       "com.chrispurusha.g2alike.au"

// ------------------------------------------------------------------------------------------------
// Parameters
// ------------------------------------------------------------------------------------------------

#define G2_MORPH_COUNT        (8)              // NUM_MORPHS
#define G2_PARAM_LEVEL        (8)
#define G2_PARAM_BEND         (9)
#define G2_PARAM_PROGRAM      (10)             // notes §22
#define G2_PARAM_BANK         (11)
#define G2_PARAM_KEEP_WHEEL   (12)             // notes §25
#define G2_PARAM_CC           (13)             // notes §23: controllers 0-119, one each. NEW PARAMETERS GO AFTER THEM
#define G2_NUM_PARAMS         (G2_PARAM_CC + SYNTHLIB_CC_IN_COUNT)

#define G2_BANK_SELECT        (32)             // the controller, as on the G2
#define CC_NONE               (0xFFu)          // a controller that has sent nothing yet
#define G2_CC_VARIATION       (70)
#define G2_CC_GLOBAL_WHEEL_1  (96)
#define G2_CC_GLOBAL_WHEEL_2  (97)
#define G2_FX_OUT_ROW         (6)              // the 2-Out of the effect's first patch, below its 2-In
#define G2_FX_GAIN            (1.0f / 0.6f)    // notes §26: what a 2-In wired to a 2-Out loses (reference §37), given back
#define G2_NO_PROGRAM         (0.5 / 127.0)    // notes §22: between two programs, which no program change can be

// The output trim ATTENUATES ONLY - sound_engine_set_output_level_db() clamps anything at or above
// 0 dB to unity, deliberately, so this is a fader and not a boost into the limiter.
#define G2_LEVEL_MIN_DB       (-60.0)

// notes §3
#define G2_MORPH_AFTERTOUCH   (3)

static const tSynthLibParam gParams[G2_NUM_PARAMS] = {
    // The eight morph groups are the G2's own performance controls, so they are the right things to
    // put in front of a host: automating a morph is the nearest thing to playing the hardware.
    // AT REST WHEN A PROJECT OPENS, like the bend below, as the hardware powers up and not wherever they
    // were left - a wheel left up opens the filter it morphs. Keep Wheel brings back the wheel's (notes §25).
    { 0, "Morph 1", "Morph 1", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_MOD_WHEEL, SYNTHLIB_PARAM_PICKUP },
    { 1, "Morph 2", "Morph 2", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_NONE, SYNTHLIB_PARAM_NO_SAVE },
    { 2, "Morph 3", "Morph 3", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_NONE, SYNTHLIB_PARAM_NO_SAVE },
    { 3, "Morph 4", "Morph 4", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_AFTERTOUCH, SYNTHLIB_PARAM_NO_SAVE },
    { 4, "Morph 5", "Morph 5", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_SUSTAIN, SYNTHLIB_PARAM_NO_SAVE },
    { 5, "Morph 6", "Morph 6", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_EXPRESSION, SYNTHLIB_PARAM_NO_SAVE },
    { 6, "Morph 7", "Morph 7", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_NONE, SYNTHLIB_PARAM_NO_SAVE },
    { 7, "Morph 8", "Morph 8", eSynthLibUnitPercent, 0.0, 100.0, 0.0, 0, SYNTHLIB_MIDI_NONE, SYNTHLIB_PARAM_NO_SAVE },

    { G2_PARAM_LEVEL, "Output Level", "Level", eSynthLibUnitDecibels,
      G2_LEVEL_MIN_DB, 0.0, 1.0, 0, SYNTHLIB_MIDI_NONE },

    // PITCH BEND HAS TO BE A REAL, DECLARED PARAMETER even though nobody would choose to automate
    // it: a VST3 host converts the wheel into a parameter change and can only name a parameter that
    // exists. 0.5 is centre, which is why the default is normalized and not plain.
    { G2_PARAM_BEND, "Pitch Bend", "Bend", eSynthLibUnitGeneric,
      -1.0, 1.0, 0.5, 0, SYNTHLIB_MIDI_PITCH_BEND, SYNTHLIB_PARAM_NO_SAVE },

    // notes §22 - the project keeps the two in the instance's own record
    { G2_PARAM_PROGRAM, "Program", "Program", eSynthLibUnitGeneric, 0.0, 127.0, G2_NO_PROGRAM, 127, SYNTHLIB_MIDI_NONE,
      SYNTHLIB_PARAM_PROGRAM | SYNTHLIB_PARAM_HIDDEN | SYNTHLIB_PARAM_NO_SAVE | SYNTHLIB_PARAM_EVENT },
    { G2_PARAM_BANK, "Bank", "Bank", eSynthLibUnitGeneric, 0.0, 127.0, G2_NO_PROGRAM, 127, G2_BANK_SELECT,
      SYNTHLIB_PARAM_HIDDEN | SYNTHLIB_PARAM_NO_SAVE | SYNTHLIB_PARAM_EVENT },

    { G2_PARAM_KEEP_WHEEL, "Keep Wheel", "Keep Wheel", eSynthLibUnitBoolean, 0.0, 1.0, 0.0, 1, SYNTHLIB_MIDI_NONE,
      SYNTHLIB_PARAM_KEEP_WHEEL },
    SYNTHLIB_CC_IN_ROWS(G2_PARAM_CC)
};

// ------------------------------------------------------------------------------------------------
// The instance
// ------------------------------------------------------------------------------------------------

#define G2_MAX_BLOCK     (4096)
#define G2_MAX_EVENTS    (256)

#define G2_MAX_HELD      (512)

// A note waiting for its sample. Both wrappers hand a block's notes over BEFORE asking for the block,
// each with its offset into it, so the note is held until the render reaches that offset.
typedef struct {
    uint32_t offset;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  velocity;   // 0-127: the note-on velocity, or the release velocity
    bool     on;
} tG2NoteEvent;

typedef struct {
    // This instance's G2: its four slots, its settings, and through engineIndex its engine.
    tG2Document *    doc;

    bool             active;
    double           sampleRate;
    double           params[G2_NUM_PARAMS];

    // See the note below.
    atomic_bool      morphSnapshotDirty;
    atomic_bool      controllerMoved;    // the front panel's wheels want drawing

    // notes §14 - the thread that acts on that flag, so the rebuild is not done on the audio thread
    pthread_t        rebuildThread;
    bool             rebuildRunning;
    atomic_bool      rebuildStop;

    // notes §23 - the controllers: the value each last sent (CC_NONE until it has), and those the worker has yet to
    // carry to the dials they are assigned to
    _Atomic uint8_t  ccValue[SYNTHLIB_CC_IN_COUNT];
    _Atomic uint64_t ccWaiting[2];
    pthread_mutex_t  changeLock;         // notes §14: one thread at a time carries changes to the sound

    // This block's notes, in arrival order - which both wrappers make offset order. Audio thread only.
    tG2NoteEvent     events[G2_MAX_EVENTS];
    uint32_t         eventCount;

    // notes §22 - program changes. The audio thread's, but for the two atomics
    int32_t          bank;               // last selected
    int32_t          program;            // last asked for, bank << 8 | program, or -1
    int32_t          bankPoint;          // this block's, -1 none
    int32_t          programPoint;
    uint32_t         bankOffset;
    uint32_t         programOffset;
    bool             holding;            // notes wait for the program to load
    uint32_t         serial;
    _Atomic uint64_t programAsked;       // serial << 32 | 1 << 16 | bank << 8 | program
    _Atomic uint64_t programDone;
    atomic_bool      offline;
    tG2NoteEvent     held[G2_MAX_HELD];
    uint32_t         heldCount;
    tSynthLibCtlPoints ctl;   // notes §20: this block's pitch bend, each value at its frame

    // sound_engine_render() writes INTERLEAVED frames and both plug-in formats hand over one buffer
    // per channel, so it renders here and is de-interleaved out. Bounded by G2_MAX_BLOCK and looped,
    // so an unusually large host buffer cannot overrun it.
    float            scratch[G2_MAX_BLOCK * SOUND_ENGINE_OUT_CHANNELS];
    float            outGain;    // notes §26: the effect's, 1 in the instrument
    double           silentFrames;    // notes §24: how long nothing has gone in or come out
    tSynthLibLevels  levels;   // notes §21: Out 1/2 for the editor's oscilloscope and meters

    // The state record, built when a host asks its size and handed over by the call that follows -
    // so the two agree, and the performance is written once per save, not twice.
    uint8_t *        stateRecord;
    size_t           stateRecordLen;
} tG2Plugin;

// EVERY ENTRY STARTS HERE. Makes this instance's document - and so its engine - the current one on the
// calling thread. Cheap (one thread-local store), and it has to be unconditional: a host may call two
// instances from one thread in turn, and a stale selection would play or edit the other one.
static tG2Plugin * enter(void * inst) {
    tG2Plugin * g2 = (tG2Plugin *)inst;

    g2_document_select(g2->doc);
    return g2;
}

// notes §4

// notes §16 - `touch /tmp/g2alike-log`, then read /tmp/g2alike.log

// notes §16 - a rebuild reads the patch the editor and the host write, so it holds the database's read lock
static void update_from_patch_locked(void) {
    database_read_lock();
    sound_engine_update_from_patch();
    database_read_unlock();
}

// notes §14 - how often the worker looks at morphSnapshotDirty. A morph reaches the sound within
// this, which is already better than the standalone editor's frame rate.
#define G2_REBUILD_POLL_US    (4000)

// notes §22 - the worker's half of a program change
static void load_program(tG2Plugin * g2, uint32_t bank, uint32_t program) {
    char path[FILE_PATH_SIZE] = {0};
    bool isPerf               = (gGlobalSettings.perfMode == 1);

    if (program_banks_file(bank, program, &isPerf, path, sizeof(path)) == false) {
        return;
    }
    undo_invalidate();

    if (g2_plugin_change_to_file(path, gSlot, atomic_load(&g2->offline)) != eG2FileFailed) {
        const char * leaf = strrchr(path, '/');

        g2_menu_set_loaded_patch_name((leaf != NULL) ? (leaf + 1) : path);
    }
    synthlib_log_line("program %u:%u %s", bank + 1u, program + 1u, path);
    g2_view_request_redraw();
}

// notes §27 - the program last asked for, if it is not loaded yet. Under changeLock
static void take_program_locked(tG2Plugin * g2) {
    uint64_t asked = atomic_load(&g2->programAsked);

    if (asked != atomic_load(&g2->programDone)) {
        load_program(g2, (uint32_t)(asked >> 8) & 0xFFu, (uint32_t)asked & 0xFFu);
        atomic_store(&g2->programDone, asked);
    }
}

// notes §23 - the controllers the G2 keeps for itself; an assignment to one of them is never heard
static bool cc_is_reserved(uint32_t controller) {
    static const uint8_t reserved[] = {
        SYNTHLIB_MIDI_MOD_WHEEL, SYNTHLIB_MIDI_EXPRESSION, 18, 19, SYNTHLIB_MIDI_SUSTAIN, G2_CC_VARIATION, G2_CC_GLOBAL_WHEEL_1, G2_CC_GLOBAL_WHEEL_2
    };

    return memchr(reserved, (int)controller, sizeof(reserved)) != NULL;
}

// notes §23 - one controller to the dial a slot's patch assigns it to. True if that moved it
static bool cc_to_dial(uint32_t slot, uint32_t controller, uint32_t value) {
    for (uint32_t i = 0; (i < gControllerCount[slot]) && (i < MAX_NUM_CONTROLLERS); i++) {
        const tController * to = &gControllerArray[slot].controller[i];

        if (to->midiCC != controller) {
            continue;
        }
        bool      setting   = (to->location == (uint32_t)locationMorph);
        tModule * module    = get_module_slot(slot, to->location, to->moduleIndex);
        uint32_t  variation = setting ? patch_settings_variation(slot) : gPatchDescr[slot].activeVariation;

        if (  (module == NULL) || (module->active == false) || (to->paramIndex >= MAX_NUM_PARAMETERS)
           || (variation >= NUM_VARIATIONS_USB)) {
            return false;
        }
        uint32_t  count     = setting ? patch_setting_count(to->moduleIndex, to->paramIndex) : module_param_values(module->type, to->paramIndex);
        uint32_t  now       = (value * count) >> 7;    // the instrument's own scaling: 127 is the last value of any dial

        if ((count == 0u) || (module->param[variation][to->paramIndex].value == now)) {
            return false;
        }
        set_param_value(module, variation, to->paramIndex, now);
        return true;
    }

    return false;
}

static bool controllers_to_dials(tG2Plugin * g2) {
    bool moved = false;

    for (uint32_t w = 0; w < 2u; w++) {
        uint64_t waiting = atomic_exchange(&g2->ccWaiting[w], 0u);

        if (waiting == 0u) {
            continue;
        }
        uint32_t slots   = sound_engine_keyboard_slots();

        database_write_lock();

        for (uint32_t bit = 0; bit < 64u; bit++) {
            for (uint32_t slot = 0; (((waiting >> bit) & 1u) != 0u) && (slot < MAX_SLOTS); slot++) {
                uint32_t controller = (w * 64u) + bit;

                if (((slots >> slot) & 1u) != 0u) {
                    moved = cc_to_dial(slot, controller, atomic_load(&g2->ccValue[controller])) || moved;
                }
            }
        }

        database_write_unlock();
    }

    return moved;
}

// notes §14 - what has moved since the last time, carried to the sound: the worker does it, or offline the block itself
static void carry_changes(tG2Plugin * g2) {
    pthread_mutex_lock(&g2->changeLock);

    if (controllers_to_dials(g2) == true) {
        atomic_store(&g2->morphSnapshotDirty, true);
        g2_view_request_redraw();
    }
    bool rateChanged = sound_engine_take_rate_changed();    // soundEngine notes §205 - a new Engine Rate leaves positions and words built at the old one

    if ((atomic_exchange(&g2->morphSnapshotDirty, false) == true) || (rateChanged == true) || sound_engine_variation_pending()) {
        update_from_patch_locked();
        g2_view_request_redraw();    // an Automate's dial may have moved
    }
    pthread_mutex_unlock(&g2->changeLock);
}

static void * rebuild_worker(void * arg) {
    tG2Plugin * g2 = (tG2Plugin *)arg;

    // This thread's engine, exactly as every host entry point does it (enter()).
    g2_document_select(g2->doc);
#if defined (_WIN32) || defined (__linux__)
    pthread_setname_np(pthread_self(), "G2Alike rebuild");
#else
    pthread_setname_np("G2Alike rebuild");
#endif

    uint32_t repairsSeen = 0;

    while (atomic_load(&g2->rebuildStop) == false) {
        pthread_mutex_lock(&g2->changeLock);
        take_program_locked(g2);
        pthread_mutex_unlock(&g2->changeLock);
        sound_engine_change_tidy();    // soundEngine notes §244

        carry_changes(g2);

        int32_t module      = -1;
        uint32_t repairs    = sound_engine_nan_repairs(&module);

        if ((atomic_exchange(&g2->controllerMoved, false) == true) && front_panel_active()) {
            g2_view_request_redraw();
        }

        // notes §16 - sound-engine-notes §218: a module went to NaN and the engine cleared its state
        if (repairs != repairsSeen) {
            synthlib_log_line("NaN repaired (%u so far): %s module %d", repairs,
                              (module < 0) ? "output stage" : (((module >> 8) == (int32_t)locationFx) ? "FX" : "VA"),
                              (module < 0) ? -1 : (module & 0xff));
            repairsSeen = repairs;
        }
        usleep(G2_REBUILD_POLL_US);
    }

    return NULL;
}

static void rebuild_worker_start(tG2Plugin * g2) {
    if (g2->rebuildRunning == true) {
        return;
    }
    atomic_store(&g2->rebuildStop, false);

    if (pthread_create(&g2->rebuildThread, NULL, rebuild_worker, g2) == 0) {
        g2->rebuildRunning = true;
    }
}

// Joined rather than detached: the worker holds this instance's document and engine, and both are
// freed the moment the host is finished with it.
static void rebuild_worker_stop(tG2Plugin * g2) {
    if (g2->rebuildRunning == false) {
        return;
    }
    atomic_store(&g2->rebuildStop, true);
    pthread_join(g2->rebuildThread, NULL);
    g2->rebuildRunning = false;
}

// ------------------------------------------------------------------------------------------------

static double level_db(double normalized) {
    return G2_LEVEL_MIN_DB + (normalized * (0.0 - G2_LEVEL_MIN_DB));
}

// NOTHING LOADS A PATCH BY ITSELF ANY MORE (2026-09-16, CT). default_patch_path() and load_patch()
// went with the decision: no host-restored path, no $G2_PLUGIN_PATCH, no ~/Documents/G2Alike/
// plugin.pch2. An instance comes up on the empty patch g2_create() makes, and a patch arrives only
// through File > Open Patch File... - until the host holds the patch DATA, which is the next piece
// of work. See g2Plugin.c.md §5-§6 for what was here and why it went.

// ------------------------------------------------------------------------------------------------
// Lifecycle
// ------------------------------------------------------------------------------------------------

// notes §26 - what the effect opens on: the input straight to the output, in the FX area, where it plays with no key
static void effect_start_patch(void) {
    uint32_t location = gLocation;

    gLocation = (uint32_t)locationFx;

    int32_t  in       = create_module_at(moduleType2toIn, 0u, 0u, false);
    int32_t  out      = create_module_at(moduleType2toOut, 0u, G2_FX_OUT_ROW, false);

    gLocation = location;

    for (uint32_t leg = 0; (in >= 0) && (out >= 0) && (leg < 2u); leg++) {
        tCableKey key   = {gSlot, (uint32_t)locationFx, (uint32_t)in, leg, (uint32_t)cableLinkTypeFromOutput, (uint32_t)out, leg};
        tCable    cable = {.key = key, .colour = 0u, .active = true};

        write_cable(key, &cable);
    }

    tModule * volume  = get_module_slot(gSlot, (uint32_t)locationMorph, (uint32_t)patchModuleVolume);

    for (uint32_t variation = 0; (volume != NULL) && (variation < NUM_VARIATIONS_USB); variation++) {
        set_param_value(volume, variation, VOLUME_LEVEL, 127u);    // a new patch's own setting is 6 dB down
    }

    gPatchDescr[gSlot].barPosition = SPLIT_POS_MAX / 2;
    COPY_STRING(gGlobalSettings.slot[gSlot].patchName, "Input");
}

static void * g2_create(const tSynthLibPluginDesc * desc) {
    tG2Plugin * g2 = (tG2Plugin *)calloc(1, sizeof(tG2Plugin));

    // HERE, not off the editor-width hook. load_saved_settings() is what gives the file browser its
    // start-directory provider and its changed callback, and the only thing that used to reach it
    // was g2_editor_width_load() - which both view wrappers skip once the INSTANCE carries its own
    // restored width. Since the editor geometry went into the saved state, every reopened project
    // took that path, so the browser had no provider and opened at the default folder every time
    // (CT). Idempotent, so the width hooks may still call it.
    g2_plugin_prefs_init();

    if (g2 == NULL) {
        return NULL;
    }
    g2->doc = g2_document_create();

    if (g2->doc == NULL) {
        free(g2);
        return NULL;
    }
    enter(g2);

    // AN ENGINE OF ITS OWN, or no instance at all. Running out (SOUND_ENGINE_MAX_ENGINES) fails the
    // load, which a host reports, rather than quietly sharing an engine with another track.
    if (sound_engine_attach() == false) {
        g2_document_select(NULL);
        g2_document_destroy(g2->doc);
        free(g2);
        return NULL;
    }
    note_stack_all_off();
    sound_engine_set_dac_emulation(prefs_get_int(PREF_KEY_DAC_EMULATION, 0) != 0);    // as the dial mode: the prefs file
    sound_engine_set_economy(true);    // soundEngine notes §205 - a new instance runs at half rate; a project restores its own
    sound_engine_set_split_mode((prefs_get_int(PREF_KEY_VOICETHREAD, 0) != 0) ? eSplitThreaded : eSplitSerial);   // §202
    sound_engine_set_tails(prefs_get_int(PREF_KEY_TAILS, 1) != 0);
    signal_meters_load_preference();

    // All four slots start as the application's new empty patch, so selecting B, C or D in the editor
    // shows an empty patch rather than zeroed storage. Nothing replaces slot A any more: no patch is
    // loaded until the File menu opens one (2026-09-16).
    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        init_patch(slot);
    }

    pthread_mutex_init(&g2->changeLock, NULL);
    g2->outGain = desc->isInstrument ? 1.0f : G2_FX_GAIN;

    if (desc->isInstrument == false) {
        effect_start_patch();
    }

    for (uint32_t i = 0; i < G2_NUM_PARAMS; i++) {
        g2->params[i] = gParams[i].defaultNormalized;
    }

    for (uint32_t i = 0; i < SYNTHLIB_CC_IN_COUNT; i++) {
        atomic_store(&g2->ccValue[i], (uint8_t)CC_NONE);
    }
    g2->program      = -1;
    g2->programPoint = -1;
    g2->bankPoint    = -1;
    g2->sampleRate   = 44100.0;
    synthlib_tap_init(&g2->levels.tap, g2->sampleRate);
    g2_draw_set_levels(g2->doc, &g2->levels);   // notes §21
    return g2;
}

static void g2_destroy(void * inst) {
    tG2Plugin * g2 = enter(inst);

    g2_draw_set_levels(g2->doc, NULL);
    rebuild_worker_stop(g2);
    sound_engine_stop_hosted();
    sound_engine_detach();
    g2_document_select(NULL);
    g2_document_destroy(g2->doc);
    free(g2->stateRecord);
    pthread_mutex_destroy(&g2->changeLock);
    free(g2);
}

static void g2_initialize(void * inst) {
    // Nothing to load: g2_create() has already made every slot an empty patch, and a file arrives
    // only through the File menu. The call still has to happen - every entry point selects this
    // instance's document before touching anything.
    (void)enter(inst);
}

static void g2_terminate(void * inst) {
    tG2Plugin * g2 = enter(inst);

    rebuild_worker_stop(g2);
    sound_engine_stop_hosted();
}

static void g2_set_sample_rate(void * inst, double sampleRate) {
    tG2Plugin * g2 = enter(inst);

    g2->sampleRate = sampleRate;
    sound_engine_set_sample_rate(sampleRate);
    synthlib_tap_init(&g2->levels.tap, sampleRate);
}

static void g2_prepare(void * inst, const tSynthLibSetup * setup) {
    tG2Plugin * g2 = enter(inst);

    atomic_store(&g2->offline, setup->offline);    // notes §22
    sound_engine_set_offline(setup->offline);      // soundEngine notes §230
}

static void g2_set_active(void * inst, bool active) {
    tG2Plugin * g2 = enter(inst);

    if (active == true) {
        sound_engine_start_hosted(g2->sampleRate);
        g2->active = true;

        // notes §7
        update_from_patch_locked();
        rebuild_worker_start(g2);
    } else {
        rebuild_worker_stop(g2);
        sound_engine_stop_hosted();
        g2->active = false;
    }
}

static void g2_reset(void * inst) {
    tG2Plugin * g2 = enter(inst);

    g2->eventCount = 0;
    g2->heldCount  = 0;
    note_stack_all_off();
}

#define G2_REST_SECONDS    (3.0)
#define G2_REST_LEVEL      (1.0e-5f)

static bool is_silent(const float * const * channel, uint32_t channels, uint32_t frames) {
    for (uint32_t c = 0; c < channels; c++) {
        for (uint32_t i = 0; (channel[c] != NULL) && (i < frames); i++) {
            if (!(fabsf(channel[c][i]) < G2_REST_LEVEL)) {
                return false;
            }
        }
    }

    return true;
}

// notes §29 - what the patch has sent by MIDI since this was last called, to the host. `from` is where in the host's
// block the frames it was rendering start
static void send_midi(tG2Plugin * g2, uint32_t from) {
    uint8_t  bytes[3] = {0};
    uint32_t frame    = 0;

    while (sound_engine_midi_out_next(bytes, &frame) > 0u) {
        (void)synthlib_plugin_midi_out(g2, bytes[0], bytes[1], bytes[2], from + frame);
    }
}

// Renders `frames` into out[0..1] (Out 1/2) and, where the host gave them, the other pairs (Out 3/4 .. 15/16),
// starting at `from`, in chunks the scratch buffer can hold. The side-chain, where the host fills it,
// is the patch's In 1/2.
static void render_span(tG2Plugin * g2, const float * const * in, uint32_t numIn,
                        float ** out, uint32_t numOut, uint32_t from, uint32_t frames) {
    uint32_t done = 0;

    if ((atomic_load(&g2->offline) == true) && (g2->rebuildRunning == true)) {
        carry_changes(g2);    // notes §14 - faster than real time, the worker would come too late
    }

    while (done < frames) {
        uint32_t      chunk = frames - done;
        const float * jack[SOUND_ENGINE_INPUT_CHANNELS] = {NULL, NULL, NULL, NULL};

        if (chunk > (uint32_t)G2_MAX_BLOCK) {
            chunk = (uint32_t)G2_MAX_BLOCK;
        }

        for (uint32_t c = 0; (in != NULL) && (c < numIn) && (c < SOUND_ENGINE_INPUT_CHANNELS); c++) {
            jack[c] = (in[c] != NULL) ? (in[c] + from + done) : NULL;
        }
        sound_engine_set_input(jack, SOUND_ENGINE_INPUT_CHANNELS);

        // notes §24 - nothing in or out for a while: the engine may rest, if this patch can and nothing in it moves
        bool inSilent = is_silent(jack, SOUND_ENGINE_INPUT_CHANNELS, chunk);

        if ((inSilent == true) && (g2->silentFrames >= (G2_REST_SECONDS * g2->sampleRate)) && (sound_engine_idle(chunk) == true)) {
            memset(g2->scratch, 0, (size_t)chunk * SOUND_ENGINE_OUT_CHANNELS * sizeof(float));
        } else {
            const float * all[1] = {g2->scratch};

            sound_engine_render(g2->scratch, chunk, SOUND_ENGINE_OUT_CHANNELS);
            g2->silentFrames = ((inSilent == true) && (is_silent(all, 1u, chunk * SOUND_ENGINE_OUT_CHANNELS) == true))
                               ? (g2->silentFrames + (double)chunk) : 0.0;
        }
        send_midi(g2, from + done);

        for (uint32_t c = 0; (c < SOUND_ENGINE_OUT_CHANNELS) && (c < numOut); c++) {
            if (out[c] != NULL) {
                for (uint32_t i = 0; i < chunk; i++) {
                    out[c][from + done + i] = g2->scratch[(i * SOUND_ENGINE_OUT_CHANNELS) + c] * g2->outGain;
                }
            }
        }
        done += chunk;
    }
}

static void apply_note(const tG2NoteEvent * e) {
    sound_engine_midi_note(e->channel, e->note, e->velocity, e->on, true);    // NoteRcv

    if (e->on) {
        note_stack_note_on(e->note, e->velocity);
    } else {
        note_stack_note_off(e->note, e->velocity);
    }
}

// notes §22 - what waited for the program, once it is in
static void program_release_notes(tG2Plugin * g2) {
    if ((g2->holding == false) || (atomic_load(&g2->programDone) != atomic_load(&g2->programAsked))) {
        return;
    }
    g2->holding   = false;

    for (uint32_t i = 0; i < g2->heldCount; i++) {
        apply_note(&g2->held[i]);
    }

    g2->heldCount = 0;
}

static void play_note(tG2Plugin * g2, const tG2NoteEvent * e) {
    if ((g2->holding == true) && (g2->heldCount < (uint32_t)G2_MAX_HELD)) {
        g2->held[g2->heldCount++] = *e;
    } else {
        apply_note(e);
    }
}

#define G2_OFFLINE_WAIT_MS    (10000)

// The block has reached its program change. Rendering faster than real time, it waits for the sound here
static void program_ask(tG2Plugin * g2) {
    int32_t wanted = 0;

    if ((g2->bankPoint >= 0) && (g2->bankOffset <= g2->programOffset)) {
        g2->bank = g2->bankPoint;
    }
    wanted           = (g2->bank << 8) | g2->programPoint;
    g2->programPoint = -1;

    if ((wanted == g2->program) || (g2->rebuildRunning == false)) {    // already on it: nothing happens, edits and all
        return;
    }
    g2->program      = wanted;
    g2->holding      = true;
    g2->serial++;
    atomic_store(&g2->programAsked, ((uint64_t)g2->serial << 32) | (uint64_t)wanted);

    for (uint32_t ms = 0; (atomic_load(&g2->offline) == true) && (ms < G2_OFFLINE_WAIT_MS); ms++) {
        if (atomic_load(&g2->programDone) == atomic_load(&g2->programAsked)) {
            break;
        }
        usleep(1000);
    }

    program_release_notes(g2);
}

// ------------------------------------------------------------------------------------------------
// Audio
// ------------------------------------------------------------------------------------------------

static void g2_set_param(void * inst, uint32_t id, double normalized);

static void g2_process(void * inst,
                       const float * const * in, uint32_t numIn,
                       float ** out, uint32_t numOut,
                       uint32_t frames,
                       const tSynthLibTransport * transport) {
    tG2Plugin * g2 = enter(inst);

    // notes §18 - the host's tempo, play/stop and song position drive the master clock: Clk-synced modules and a
    // Master Clock Generator follow the DAW
    if (transport != NULL) {
        sound_engine_set_host_clock(transport->valid, transport->tempoValid, transport->tempo, transport->playing,
                                    transport->valid && transport->playing && transport->musicTimeValid, transport->projectTimeMusic);
    }

    if ((numOut < 2u) || (out == NULL)) {
        for (uint32_t k = 0; k < g2->ctl.count; k++) {
            g2_set_param(inst, g2->ctl.point[k].id, g2->ctl.point[k].value);
        }
        synthlib_ctl_points_clear(&g2->ctl);
        return;
    }

    // notes §14 - a moved morph is folded into the snapshot by rebuild_worker(), not here: the
    // rebuild costs milliseconds and takes a mutex the editor's thread also holds.

    // notes §8
    uint32_t pos = 0;

    program_release_notes(g2);
    send_midi(g2, 0u);    // sent between the blocks, by a dial

    for (uint32_t i = 0; i <= g2->eventCount; i++) {
        uint32_t          at = (i < g2->eventCount) ? ((g2->events[i].offset < frames) ? g2->events[i].offset : frames) : frames;
        tSynthLibCtlPoint c;

        // notes §20: each pitch-bend value at its own frame
        while (synthlib_ctl_points_due(&g2->ctl, at, &c)) {
            uint32_t w = (c.offset < frames) ? c.offset : frames;

            if (w > pos) {
                render_span(g2, in, numIn, out, numOut, pos, w - pos);
                pos = w;
            }
            g2_set_param(inst, c.id, c.value);
        }

        if ((g2->programPoint >= 0) && ((g2->programOffset <= at) || (i == g2->eventCount))) {    // notes §22
            uint32_t w = (g2->programOffset < frames) ? g2->programOffset : frames;

            if (w > pos) {
                render_span(g2, in, numIn, out, numOut, pos, w - pos);
                pos = w;
            }
            program_ask(g2);
        }

        if (i == g2->eventCount) {
            break;
        }

        if (at > pos) {
            render_span(g2, in, numIn, out, numOut, pos, at - pos);
            pos = at;
        }
        play_note(g2, &g2->events[i]);
        send_midi(g2, (pos < frames) ? pos : (frames - 1u));
    }
    g2->eventCount = 0;

    if (g2->bankPoint >= 0) {
        g2->bank = g2->bankPoint;
    }
    g2->bankPoint = -1;
    synthlib_ctl_points_clear(&g2->ctl);

    if (pos < frames) {
        render_span(g2, in, numIn, out, numOut, pos, frames - pos);
    }

    if (out[0] != NULL) {   // notes §21
        synthlib_tap_write(&g2->levels.tap, out[0], out[1], frames);
    }
}

// Held for g2_process(), or applied at once if a host sends more notes in one block than there is
// room for - a note early is better than a note lost.
// A host's 0-1 velocity as MIDI's 0-127. A note-on never goes below 1, which MIDI would read as an off.
static uint8_t midi_velocity(float velocity, bool on) {
    long v = lround((double)velocity * 127.0);

    v = (v > 127) ? 127 : ((v < 0) ? 0 : v);
    return (uint8_t)(((on == true) && (v < 1)) ? 1 : v);
}

static void queue_note(tG2Plugin * g2, uint8_t channel, uint8_t note, float velocity, bool on, uint32_t sampleOffset) {
    tG2NoteEvent e = {sampleOffset, channel, note, midi_velocity(velocity, on), on};

    if (g2->eventCount < (uint32_t)G2_MAX_EVENTS) {
        g2->events[g2->eventCount++] = e;
    } else {
        play_note(g2, &e);
    }
}

// ------------------------------------------------------------------------------------------------
// Events
// ------------------------------------------------------------------------------------------------

// notes §9
static void g2_note_on(void * inst, uint8_t channel, uint8_t note, float velocity,
                       uint32_t sampleOffset) {
    tG2Plugin * g2 = enter(inst);

    queue_note(g2, channel, note, velocity, true, sampleOffset);
}

static void g2_note_off(void * inst, uint8_t channel, uint8_t note, float velocity,
                        uint32_t sampleOffset) {
    tG2Plugin * g2 = enter(inst);

    queue_note(g2, channel, note, velocity, false, sampleOffset);
}

static void g2_poly_pressure(void * inst, uint8_t channel, uint8_t note, float pressure,
                             uint32_t sampleOffset) {
    tG2Plugin * g2 = enter(inst);

    (void)channel;
    (void)sampleOffset;

    // As in the application, only a note actually SOUNDING may move the morph; in Mono a key still
    // held underneath would otherwise fight the one being played.
    if (sound_engine_note_sounding((int32_t)note) == false) {
        return;
    }

    if (sound_engine_set_morph(G2_MORPH_AFTERTOUCH, (double)pressure) == true) {
        atomic_store(&g2->morphSnapshotDirty, true);
    }
}

// ------------------------------------------------------------------------------------------------
// Parameters
// ------------------------------------------------------------------------------------------------

// notes §23 - a controller, whichever parameter it came by. One sent again with the value it had is not a message
static void controller_moved(tG2Plugin * g2, uint32_t controller, double normalized) {
    double  exact = normalized * 127.0;
    int32_t value = (int32_t)lround(exact);

    if ((controller >= SYNTHLIB_CC_IN_COUNT) || (value < 0) || (value > 127) || (fabs(exact - (double)value) > 0.01)) {
        return;
    }

    if (atomic_exchange(&g2->ccValue[controller], (uint8_t)value) == (uint8_t)value) {
        return;
    }
    sound_engine_midi_cc(0u, controller, (uint32_t)value, true);    // CtrlRcv; a host gives no channel with it

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        atomic_store(&gLastDeviceMidiCC[slot], (int32_t)controller);    // MIDI Learn
    }

    if ((controller == G2_CC_GLOBAL_WHEEL_1) || (controller == G2_CC_GLOBAL_WHEEL_2)) {
        atomic_store(&g2->morphSnapshotDirty, true);
    }

    if (controller == G2_CC_VARIATION) {
        sound_engine_midi_variation((uint32_t)value);    // the worker's rebuild takes it
    }

    if (cc_is_reserved(controller) == false) {
        atomic_fetch_or(&g2->ccWaiting[controller / 64u], (uint64_t)1u << (controller % 64u));
    }
}

// notes §23 - the mapping both wrappers ask: a controller with a parameter of its own above, then the rest
static bool g2_midi_mapping(const tSynthLibPluginDesc * desc, void * inst, uint8_t channel, int16_t control, uint32_t * idOut) {
    static const tSynthLibCcIn ccIn = {.base = G2_PARAM_CC};

    (void)desc;
    (void)inst;
    (void)channel;

    for (uint32_t i = 0; i < (uint32_t)G2_PARAM_CC; i++) {
        if ((gParams[i].midiControl != SYNTHLIB_MIDI_NONE) && (gParams[i].midiControl == control)) {
            *idOut = gParams[i].id;
            return true;
        }
    }

    return synthlib_cc_in_mapping(&ccIn, control, idOut);
}

// notes §22 - a program or bank, for the block to act on
static void program_point(tG2Plugin * g2, uint32_t id, const tSynthLibParamPoint * point) {
    double  exact = point->value * 127.0;
    int32_t value = (int32_t)lround(exact);

    if (fabs(exact - (double)value) > 0.01) {
        return;    // "none", sent back by the host
    }

    if (id == (uint32_t)G2_PARAM_PROGRAM) {
        g2->programPoint  = value;
        g2->programOffset = point->sampleOffset;
    } else {
        controller_moved(g2, G2_BANK_SELECT, point->value);
        g2->bankPoint  = value;
        g2->bankOffset = point->sampleOffset;
    }
}

// Both a host's generic panel (on its UI thread) and automation (on the audio thread) land here.
// Every engine entry point it calls stores through an atomic, so there is nothing to guard.
static void g2_set_param(void * inst, uint32_t id, double normalized) {
    tG2Plugin * g2 = enter(inst);

    if (id >= G2_NUM_PARAMS) {
        return;
    }
    g2->params[id] = normalized;

    if (id >= (uint32_t)G2_PARAM_CC) {
        controller_moved(g2, id - (uint32_t)G2_PARAM_CC, normalized);
        return;
    }
    atomic_store(&g2->controllerMoved, true);

    if (id < (uint32_t)G2_MORPH_COUNT) {
        // The return says whether the position actually changed - no point rebuilding a snapshot for
        // a host resending a value it already sent.
        if (sound_engine_set_morph(id, normalized) == true) {
            atomic_store(&g2->morphSnapshotDirty, true);
        }

        // notes §23 - the wheel and pedals are controllers too, to a CtrlRcv. At rest when a project opens is not a move
        if ((gParams[id].midiControl >= 0) && (gParams[id].midiControl < SYNTHLIB_CC_IN_COUNT)) {
            uint32_t controller = (uint32_t)gParams[id].midiControl;

            if ((lround(normalized * 127.0) != 0) || (atomic_load(&g2->ccValue[controller]) != CC_NONE)) {
                controller_moved(g2, controller, round(normalized * 127.0) / 127.0);
            }
        }
    } else if (id == (uint32_t)G2_PARAM_LEVEL) {
        sound_engine_set_output_level_db(level_db(normalized));
    } else if (id == (uint32_t)G2_PARAM_BEND) {
        // The host hands pitch bend over as 0..1 with 0.5 at rest; the engine wants -1..+1, and
        // decides for itself how many semitones that is from the patch's own Bend setting.
        if (sound_engine_pitch_bend((normalized * 2.0) - 1.0) == true) {
            atomic_store(&g2->morphSnapshotDirty, true);
        }
    } else if ((id == (uint32_t)G2_PARAM_PROGRAM) || (id == (uint32_t)G2_PARAM_BANK)) {    // notes §22: bypassed, it comes this way
        program_point(g2, id, &(tSynthLibParamPoint){.sampleOffset = 0u, .value = normalized});
    }
}

// notes §20: every value a block brings, at its frame - pitch bend kept for the block; the rest, the morphs included,
// at once (a morph reaches the sound through a snapshot rebuild off this thread, which no frame can time)
static void g2_param_points(void * inst, uint32_t id, const tSynthLibParamPoint * points, uint32_t count) {
    tG2Plugin * g2 = enter(inst);

    if (count == 0u) {
        return;
    }

    if ((id == (uint32_t)G2_PARAM_BEND) || (id >= (uint32_t)G2_PARAM_CC)) {    // a button may go down and up within a block
        synthlib_ctl_points_add(&g2->ctl, id, points, count);
    } else if ((id == (uint32_t)G2_PARAM_PROGRAM) || (id == (uint32_t)G2_PARAM_BANK)) {    // notes §22
        g2->params[id] = points[count - 1].value;
        program_point(g2, id, &points[count - 1]);
    } else {
        g2_set_param(inst, id, points[count - 1].value);
    }
}

static double g2_get_param(void * inst, uint32_t id) {
    tG2Plugin * g2 = (tG2Plugin *)inst;

    return (id < G2_NUM_PARAMS) ? g2->params[id] : 0.0;
}

static bool g2_param_text(const tSynthLibPluginDesc * desc, void * inst, uint32_t id,
                          double normalized, char * out, size_t len) {
    (void)desc;
    (void)inst;

    if (id == (uint32_t)G2_PARAM_LEVEL) {
        double db = level_db(normalized);

        // "-60.0 dB" is a real setting; the bottom of the fader is silence, and saying so is the
        // whole reason this parameter needs its own text.
        if (db <= G2_LEVEL_MIN_DB) {
            snprintf(out, len, "-inf");
        } else {
            snprintf(out, len, "%.1f dB", db);
        }
        return true;
    }

    if (id == (uint32_t)G2_PARAM_BEND) {
        snprintf(out, len, "%+.2f", (normalized * 2.0) - 1.0);
        return true;
    }

    if ((id == (uint32_t)G2_PARAM_PROGRAM) || (id == (uint32_t)G2_PARAM_BANK)) {
        double number = normalized * 127.0;

        if (fabs(number - round(number)) > 0.01) {
            snprintf(out, len, "-");
        } else {
            snprintf(out, len, "%d", (int)lround(number) + 1);
        }
        return true;
    }
    return false;       // the morphs read fine as a percentage; SynthLib formats them
}

// ------------------------------------------------------------------------------------------------
// State
// ------------------------------------------------------------------------------------------------

// notes §10
#define G2_STATE_HEADER    "G2Alike state 2\n"

// The key the patch data follows: "data=<bytes>\n", then that many bytes of .prf2 image, then nothing.
#define G2_STATE_DATA_KEY    "data="

static void build_state_record(tG2Plugin * g2) {
    // Settings as text, as before; no file names (notes §10). The instance itself follows as a
    // performance image - all four slots, their dividers, the performance settings and global knobs.
    char      text[384 + (2 * CLAVIA_NAME_SIZE)];
    size_t    used      = 0;
    size_t    imageLen  = 0;
    uint8_t * image     = NULL;

    used += (size_t)snprintf(text + used, sizeof(text) - used, "%s", G2_STATE_HEADER);
    used += (size_t)snprintf(text + used, sizeof(text) - used, "perfmode=%u\nselected=%u\n",
                             (unsigned)gGlobalSettings.perfMode, (unsigned)gSlot);
    // notes §10 - the editor's mouse mode too. Drone mode is no longer a setting (soundEngine notes §206);
    // a record that still says drone= is read past like any key this build does not know.
    used += (size_t)snprintf(text + used, sizeof(text) - used, "dialmode=%d\ndac=%d\n",
                             (int)synthlib_dial_mode(), (sound_engine_dac_emulation() == true) ? 1 : 0);
    used += (size_t)snprintf(text + used, sizeof(text) - used, "economy=%d\n", (sound_engine_economy() == true) ? 1 : 0);
    used += (size_t)snprintf(text + used, sizeof(text) - used, "threads=%d\n", (sound_engine_split_threaded() == true) ? 1 : 0);
    used += (size_t)snprintf(text + used, sizeof(text) - used, "panel=%d\n", front_panel_active() ? 1 : 0);
    used += (size_t)snprintf(text + used, sizeof(text) - used, "tails=%d\nbank=%d\nprogram=%d\n", (sound_engine_tails() == true) ? 1 : 0,
                             (int)g2->bank, (int)g2->program);
    // notes §10 - the performance's name, which its image does not carry
    used += (size_t)snprintf(text + used, sizeof(text) - used, "perfname=%s\n", gGlobalSettings.perfName);

    database_read_lock();
    image = write_perf_to_memory(&imageLen, true);   // patchWrite.c notes §3
    database_read_unlock();

    // notes §17 - the other mode's slots, after this one's image; their length and name go first, data= last
    size_t otherLen = ((image != NULL) && (gOtherSlotSet != NULL)) ? gOtherSlotSetLen : 0u;

    if (otherLen > 0u) {
        used += (size_t)snprintf(text + used, sizeof(text) - used, "othername=%s\nother=%zu\n", gOtherPerfName, otherLen);
    }

    if (image != NULL) {
        used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%zu\n", G2_STATE_DATA_KEY, imageLen);
    }

    if (used > sizeof(text)) {
        used = sizeof(text);
    }
    free(g2->stateRecord);
    g2->stateRecordLen = 0;
    g2->stateRecord    = (uint8_t *)malloc(used + imageLen + otherLen);

    if (g2->stateRecord != NULL) {
        memcpy(g2->stateRecord, text, used);

        if (image != NULL) {
            memcpy(g2->stateRecord + used, image, imageLen);
        }

        if (otherLen > 0u) {
            memcpy(g2->stateRecord + used + imageLen, gOtherSlotSet, otherLen);
        }
        g2->stateRecordLen = used + imageLen + otherLen;
    }
    free(image);
}

static size_t g2_get_state(void * inst, void * out, size_t len) {
    tG2Plugin * g2 = enter(inst);

    // The size question builds the record; the write that follows hands over that same one.
    if ((out == NULL) || (g2->stateRecord == NULL)) {
        pthread_mutex_lock(&g2->changeLock);    // notes §27
        take_program_locked(g2);
        build_state_record(g2);
        pthread_mutex_unlock(&g2->changeLock);
    }

    if (out == NULL) {
        return g2->stateRecordLen;
    }
    size_t      take = (len < g2->stateRecordLen) ? len : g2->stateRecordLen;

    if (g2->stateRecord != NULL) {
        memcpy(out, g2->stateRecord, take);
    }
    free(g2->stateRecord);
    g2->stateRecord = NULL;
    return take;
}

// A v2 state record, read into this before anything is loaded, so a record that names only some
// slots can empty the rest (see g2_set_state()).
typedef struct {
    // No file names. A record written before 2026-09-16 still carries perf= and slot0..3=, and they
    // are skipped now like any other key this build does not know - which is exactly the intent:
    // reopening a project must not reload the file it was last pointed at.
    int32_t perfMode;
    int32_t selected;
    int32_t dialMode;
    int32_t dac;
    int32_t economy;     // soundEngine notes §205 - -1, absent, keeps the prefs file's setting
    int32_t threads;     // soundEngine notes §202 - likewise
    int32_t tails;       // soundEngine notes §244 - likewise
    int32_t bank;        // notes §22
    int32_t program;
    int32_t panel;       // front panel mode; -1, absent, leaves the instance in editor mode

    // Per slot: each slot holds its own patch and so its own divider. -1 is "the record did not say".
    // Written 2026-09-16 only; a record with patch data carries the dividers in that instead.
    int32_t split[MAX_SLOTS];

    bool    havePerfName;
    char    perfName[CLAVIA_NAME_SIZE + 1];

    // notes §17 - the other mode's slots: the length of their image, which follows this one's, and their name
    size_t  otherLen;
    char    otherName[CLAVIA_NAME_SIZE + 1];
} tG2State;

static void parse_state_line(tG2State * state, char * line) {
    char * eq = strchr(line, '=');

    if (eq == NULL) {
        return;     // Not ours; a later version's line, perhaps. Skipped rather than refused
    }
    *eq = '\0';

    const char * key   = line;
    const char * value = eq + 1;

    if (strcmp(key, "perfmode") == 0) {
        state->perfMode = atoi(value);
    } else if (strcmp(key, "selected") == 0) {
        state->selected = atoi(value);
    } else if (strcmp(key, "dialmode") == 0) {
        state->dialMode = atoi(value);
    } else if (strcmp(key, "dac") == 0) {
        state->dac = atoi(value);
    } else if (strcmp(key, "economy") == 0) {
        state->economy = atoi(value);
    } else if (strcmp(key, "threads") == 0) {
        state->threads = atoi(value);
    } else if (strcmp(key, "tails") == 0) {
        state->tails = atoi(value);
    } else if (strcmp(key, "bank") == 0) {
        state->bank = atoi(value);
    } else if (strcmp(key, "program") == 0) {
        state->program = atoi(value);
    } else if (strcmp(key, "panel") == 0) {
        state->panel = atoi(value);
    } else if (strcmp(key, "other") == 0) {
        state->otherLen = (size_t)strtoul(value, NULL, 10);
    } else if (strcmp(key, "othername") == 0) {
        snprintf(state->otherName, sizeof(state->otherName), "%s", value);
    } else if (strcmp(key, "perfname") == 0) {
        state->havePerfName = true;
        snprintf(state->perfName, sizeof(state->perfName), "%s", value);
    } else if (strcmp(key, "split") == 0) {
        // One position per slot, comma separated. A short list leaves the rest at -1, so a record
        // written by a build that knew fewer slots still says what it knew.
        const char * p = value;

        for (uint32_t slot = 0; (slot < MAX_SLOTS) && (p != NULL) && (*p != '\0'); slot++) {
            state->split[slot] = atoi(p);
            p                  = strchr(p, ',');

            if (p != NULL) {
                p++;
            }
        }
    }
}

static void set_state_locked(tG2Plugin * g2, const void * data, size_t len) {
    size_t      headerLen = strlen(G2_STATE_HEADER);

    if ((data == NULL) || (len == 0u)) {
        return;
    }

    if ((len < headerLen) || (memcmp(data, G2_STATE_HEADER, headerLen) != 0)) {
        // The oldest format was a bare path, and this build does not open one: nothing loads a patch
        // by itself any more. Such a record holds nothing else, so it restores nothing and the
        // instance keeps the empty patch g2_create() made.
        return;
    }
    tG2State * state = (tG2State *)calloc(1, sizeof(tG2State));
    char *     text  = (char *)malloc(len + 1u);
    char *     save  = NULL;

    if ((state == NULL) || (text == NULL)) {
        free(state);
        free(text);
        return;
    }
    state->perfMode = -1;
    state->selected = -1;
    state->dialMode = -1;
    state->dac      = -1;
    state->economy  = -1;
    state->threads  = -1;
    state->panel    = -1;
    state->tails    = -1;
    state->program  = -1;

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        state->split[slot] = -1;
    }
    memcpy(text, data, len);
    text[len] = '\0';

    // The patch data, if the record has any: everything after the data= line, which is the last
    const uint8_t * image    = NULL;
    size_t          imageLen = 0;
    char *          dataKey  = strstr(text + headerLen, "\n" G2_STATE_DATA_KEY);

    if (dataKey != NULL) {
        char * lineEnd = strchr(dataKey + 1, '\n');

        if (lineEnd != NULL) {
            size_t declared = (size_t)strtoul(dataKey + 1 + strlen(G2_STATE_DATA_KEY), NULL, 10);
            size_t at       = (size_t)(lineEnd + 1 - text);

            if ((at <= len) && (declared <= (len - at))) {
                image    = (const uint8_t *)data + at;
                imageLen = declared;
            }
            dataKey[1] = '\0';    // the settings text ends at the data= line
        }
    }

    for (char * line = strtok_r(text + headerLen, "\n", &save); line != NULL; line = strtok_r(NULL, "\n", &save)) {
        parse_state_line(state, line);
    }

    // notes §11
    //
    // EVERY SLOT BACK TO AN EMPTY PATCH. The record names no file and nothing here opens one, so a
    // reopened project starts empty and waits for File > Open - or, once it exists, for the patch
    // data the host will hold. The remembered paths are cleared with them, so that File > Save
    // cannot point at a file whose contents were never loaded.
    gSavedPerfPath[0] = '\0';

    undo_invalidate();       // the project's patches replace what the history was about
    database_write_lock();   // notes §16

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        gSavedPatchPath[slot][0] = '\0';
        clear_slot_data(slot);
        init_patch(slot);
    }
    database_write_unlock();

    // notes §11 - and then the patches the project saved, if it did
    bool restored = (image != NULL) && g2_plugin_parse_perf_image(image, (int64_t)imageLen);

    // notes §17 - the other mode's slots, if the record carries them whole; otherwise that mode starts empty
    const uint8_t * other    = (image != NULL) ? (image + imageLen) : NULL;
    bool            hasOther = (other != NULL) && (state->otherLen > 0u)
                               && ((size_t)(other - (const uint8_t *)data) + state->otherLen <= len);

    slot_set_other_take(hasOther ? other : NULL, hasOther ? state->otherLen : 0u, state->otherName);

    free(text);

    if (state->havePerfName == true) {
        snprintf(gGlobalSettings.perfName, sizeof(gGlobalSettings.perfName), "%s", state->perfName);
    }

    // AFTER the slots, which is what the record is for: it says what these were when the project was
    // saved, and the empty patches above carry the defaults.
    if ((state->perfMode == 0) || (state->perfMode == 1)) {
        gGlobalSettings.perfMode = (uint8_t)state->perfMode;
    }

    if ((state->selected >= 0) && (state->selected < MAX_SLOTS)) {
        gSlot = (uint32_t)state->selected;
    }

    if ((state->dialMode >= (int32_t)eDialModeRotary) && (state->dialMode <= (int32_t)eDialModeHorizontal)) {
        synthlib_set_dial_mode((tDialMode)state->dialMode);
    }

    // LAST, and the order still matters even with no file in it: init_patch() above sets
    // barPosition to SPLIT_POS_MAX (Voice Area full), so a divider applied any earlier would be
    // overwritten by the empty patch a moment later.
    for (uint32_t slot = 0; (slot < MAX_SLOTS) && (restored == false); slot++) {
        if (state->split[slot] >= 0) {
            gPatchDescr[slot].barPosition = (uint16_t)((state->split[slot] > SPLIT_POS_MAX)
                                                       ? SPLIT_POS_MAX : state->split[slot]);
        }
    }
    if (state->dac >= 0) {
        sound_engine_set_dac_emulation(state->dac != 0);    // absent keeps the prefs file's setting
    }
    if (state->economy >= 0) {
        sound_engine_set_economy(state->economy != 0);       // applied at the engine's next block; absent stays at half rate
    }

    if (state->threads >= 0) {
        sound_engine_set_split_mode((state->threads != 0) ? eSplitThreaded : eSplitSerial);
    }

    if (state->tails >= 0) {
        sound_engine_set_tails(state->tails != 0);
    }
    g2->bank    = ((state->bank >= 0) && (state->bank < PROGRAM_BANKS_MAX)) ? state->bank : 0;
    g2->program = (state->program >= 0) ? state->program : -1;

    if (state->panel >= 0) {
        front_panel_set_active(state->panel != 0);
    }
    free(state);

    if (g2->active == true) {
        update_from_patch_locked();
    }
    g2_view_request_redraw();
}

static void g2_set_state(void * inst, const void * data, size_t len) {
    tG2Plugin * g2 = enter(inst);

    pthread_mutex_lock(&g2->changeLock);    // notes §27
    atomic_store(&g2->programDone, atomic_load(&g2->programAsked));
    set_state_locked(g2, data, len);
    pthread_mutex_unlock(&g2->changeLock);
}

// ------------------------------------------------------------------------------------------------
// Editor
// ------------------------------------------------------------------------------------------------

// notes §12
static void * g2_create_view(const tSynthLibPluginDesc * desc, void * inst, double width, double height) {
    tG2Plugin * g2 = enter(inst);

    (void)desc;

    // The view is handed its instance's document and selects it itself before every frame and every
    // event - its callbacks come from AppKit, not through this file.
    return g2_view_create(g2->doc, width, height);
}

static void g2_view_resized(void * inst, void * view, double width, double height) {
    (void)inst;
    (void)view;
    (void)width;
    (void)height;

    // The view resizes its own layer from its backing size on the next frame, so all this needs is
    // for there to BE a next frame.
    g2_view_request_redraw();
}

static void g2_destroy_view(void * inst, void * view) {
    (void)inst;
    g2_view_destroy(view);
}

static long g2_editor_width_load(void) {
    g2_plugin_prefs_init();
    return prefs_get_int(G2_PREF_EDITOR_WIDTH, (long)900);
}

static void g2_editor_width_save(long width) {
    g2_plugin_prefs_init();
    prefs_set_int(G2_PREF_EDITOR_WIDTH, width);
}

// ------------------------------------------------------------------------------------------------
// The descriptor
// ------------------------------------------------------------------------------------------------

// The G2's In 1/2, as a side-chain: an instrument with a MAIN input makes a host look for a source
// and refuse it when there is none. Off until the host is asked to fill it.
static const tSynthLibBus gInputs[1] = {
    { "In 1/2", 2, true, false }
};

// ... and as the effect's own input
static const tSynthLibBus gFxInputs[1] = {
    { "In 1/2", 2, false, true }
};

// notes §8 - the G2's Out 1/2 and Out 3/4, then the engine's own, each a bus for the DAW to route separately
static const tSynthLibBus gOutputs[SOUND_ENGINE_OUT_PAIRS] = {
    { "Out 1/2",   2, false, true },
    { "Out 3/4",   2, true,  true },
    { "Out 5/6",   2, true,  true },
    { "Out 7/8",   2, true,  true },
    { "Out 9/10",  2, true,  true },
    { "Out 11/12", 2, true,  true },
    { "Out 13/14", 2, true,  true },
    { "Out 15/16", 2, true,  true }
};

// The two plug-ins of the one binary are the same but for what follows it in each - notes §26
#define G2_DESCRIPTOR_COMMON                                                                               \
    .vendor            = "Chris Purusha",                                                                  \
    .url               = "https://github.com/chrispurusha",                                                \
    .email             = "",                                                                               \
    .version           = G2_BUNDLE_VERSION,                                                                \
    .numInputs         = 1,                                                                                \
    .outputs           = gOutputs,                                                                         \
    .numOutputs        = SOUND_ENGINE_OUT_PAIRS,                                                           \
    .wantsMidiIn       = true,                                                                             \
    .wantsMidiOut      = true,    /* notes §29 */                                                          \
    .wantsTransport    = true,    /* notes §18 */                                                          \
    .wantsBypass       = true,    /* notes §25 */                                                          \
    /* Levels, not events: a morph or the output level delivered twice - once here on the UI thread, */    \
    /* once by the host inside a block - is harmless, and on a host that never routes the controller's */  \
    /* values to the processor it is the only way a move on the host's own panel is heard. */              \
    .controllerAppliesParams = true,                                                                       \
    .auManufacturer    = G2_AU_MANUFACTURER,                                                               \
    .auVersion         = G2_AU_VERSION,                                                                    \
    .auBundleId        = G2_AU_BUNDLE_ID,                                                                  \
    .params            = gParams,                                                                          \
    .numParams         = G2_NUM_PARAMS,                                                                    \
    /* notes §13 */                                                                                        \
    .editorDefaultWidth = 900.0,                                                                           \
    .editorMinWidth     = 640.0,                                                                           \
    .editorAspect       = (double)TARGET_FRAME_BUFF_WIDTH / (double)TARGET_FRAME_BUFF_HEIGHT,              \
    .editorFreeAspect   = true,   /* notes §19: the module area shows more or less of the patch */         \
    .editorWidthLoad    = g2_editor_width_load,                                                            \
    .editorWidthSave    = g2_editor_width_save,                                                            \
    .cb = {                                                                                                \
        .create        = g2_create,                                                                        \
        .destroy       = g2_destroy,                                                                       \
        .initialize    = g2_initialize,                                                                    \
        .terminate     = g2_terminate,                                                                     \
        .setSampleRate = g2_set_sample_rate,                                                               \
        .prepare       = g2_prepare,                                                                       \
        .setActive     = g2_set_active,                                                                    \
        .reset         = g2_reset,                                                                         \
        .process       = g2_process,                                                                       \
        .noteOn        = g2_note_on,                                                                       \
        .noteOff       = g2_note_off,                                                                      \
        .polyPressure  = g2_poly_pressure,                                                                 \
        .setParam      = g2_set_param,                                                                     \
        .paramPoints   = g2_param_points,                                                                  \
        .getParam      = g2_get_param,                                                                     \
        .paramText     = g2_param_text,                                                                    \
        .midiMapping   = g2_midi_mapping,                                                                  \
        .getState      = g2_get_state,                                                                     \
        .setState      = g2_set_state,                                                                     \
        .createView    = g2_create_view,                                                                   \
        .viewResized   = g2_view_resized,                                                                  \
        .destroyView   = g2_destroy_view                                                                   \
    }

static const tSynthLibPluginDesc gDescriptors[] = {
    {
        .name              = "G2Alike",
        .isInstrument      = true,          // "Instrument|Synth" to a VST3 host
        .inputs            = gInputs,
        .vst3ProcessorUid  = gProcessorUid,
        .vst3ControllerUid = gControllerUid,
        .auType            = G2_AU_TYPE,
        .auSubType         = G2_AU_SUBTYPE,
        G2_DESCRIPTOR_COMMON
    },
    {
        .name              = "G2Alike Effect",
        .isInstrument      = false,
        .inputs            = gFxInputs,
        .vst3ProcessorUid  = gFxProcessorUid,
        .vst3ControllerUid = gFxControllerUid,
        .auType            = G2_AU_FX_TYPE,
        .auSubType         = G2_AU_FX_SUBTYPE,
        G2_DESCRIPTOR_COMMON
    }
};

static const tSynthLibPluginSet gVariants = {
    .variants = gDescriptors,
    .count    = sizeof(gDescriptors) / sizeof(gDescriptors[0])
};

static const tSynthLibPluginSet * plugin_variants(void) {
    return &gVariants;
}

SYNTHLIB_PLUGIN_REGISTER(plugin_variants, "g2alike")

static void dial_mode_changed(tDialMode mode) {
    prefs_set_int(G2_PREF_DIAL_MODE, (long)mode);
}

// What the shared code calls through. Rotary before the hook, so the default isn't stored as a choice.
__attribute__((constructor)) static void g2_register_hooks(void) {
    synthlib_set_redraw_hook(g2_view_request_redraw);
    synthlib_set_dial_mode(eDialModeRotary);
    synthlib_set_dial_mode_hook(dial_mode_changed);
}
