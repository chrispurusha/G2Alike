/*
 * regress — render a patch offline through the sound engine and print a hash of every output sample.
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
// Notes: Docs/code-notes/regress.c.md - "// notes §k" refers there.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "defs.h"
#include "types.h"
#include "dataBase.h"
#include "globalVars.h"
#include "soundEngine.h"
#include "g2Patch.h"

#define BLOCK             (128)
#define FRAME_BLOCKS      (6u)            // notes §2 - about 16 ms at 48 kHz, a drawn frame
#define START_PHASE_SEED  (0x5EEDBEEFu)   // notes §1
#define FNV_OFFSET        (1469598103934665603ULL)
#define FNV_PRIME         (1099511628211ULL)

// The harness has no undo stack, and undo.c reaches into the menus and the selection.
void undo_push_param_change(tModuleKey key, uint32_t paramIndex, uint32_t variation, uint32_t oldValue, uint32_t newValue) {
    (void)key;
    (void)paramIndex;
    (void)variation;
    (void)oldValue;
    (void)newValue;
}

bool undo_applying(void) {
    return false;
}

void undo_begin_up_rates(uint32_t slot, uint32_t location) {
    (void)slot;
    (void)location;
}

void undo_commit_up_rates(void) {
}

static uint64_t sHash   = FNV_OFFSET;
static double   sTime   = 0.0;    // seconds inside sound_engine_render(), across every patch of a run
static uint32_t sBlocks = 0;
static bool     sFrames = false;

static void render_blocks(uint32_t blocks) {
    static float buffer[BLOCK * 2];

    for (uint32_t b = 0; b < blocks; b++) {
        struct timespec from;
        struct timespec to;

        memset(buffer, 0, sizeof(buffer));
        clock_gettime(CLOCK_MONOTONIC, &from);
        sound_engine_render(buffer, BLOCK, 2);
        clock_gettime(CLOCK_MONOTONIC, &to);
        sTime += (double)(to.tv_sec - from.tv_sec) + ((double)(to.tv_nsec - from.tv_nsec) / 1e9);

        for (uint32_t i = 0; i < (BLOCK * 2); i++) {
            uint32_t bits = 0;

            memcpy(&bits, &buffer[i], sizeof(bits));
            sHash = (sHash ^ bits) * FNV_PRIME;
        }

        if ((sFrames == true) && ((++sBlocks % FRAME_BLOCKS) == 0u)) {
            sound_engine_update_from_patch();
        }
    }
}

// notes §2 - the first Voice Area module's first dial moves, as an edit would move it
static void edit_one_dial(void) {
    uint32_t variation = gPatchDescr[0].activeVariation;

    for (uint32_t i = 1; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(0, locationVa, i);

        if ((module != NULL) && (module->active == true)) {
            module->param[variation][0].value = (uint8_t)((module->param[variation][0].value + 37u) % 128u);
            break;
        }
    }
    sound_engine_update_from_patch();
}

// notes §1 - one patch: a chord, a morph and bend move, a release, a single note, its tail
static bool render_patch(const char * path, double rate, double seconds, uint32_t split) {
    uint32_t perSecond = (uint32_t)(rate / BLOCK);

    if (g2_plugin_load_patch(path, 0) == false) {
        return false;
    }
    gSlot = 0;
    sound_engine_set_offline(true);

    if (split != UINT32_MAX) {
        sound_engine_set_split_mode(split);
    }
    sound_engine_set_start_phase_seed(START_PHASE_SEED);
    sound_engine_set_sample_rate(rate);
    sound_engine_start_hosted(rate);
    sound_engine_update_from_patch();
    render_blocks(4);

    sound_engine_note(48, 100, true);
    sound_engine_note(55, 90, true);
    sound_engine_note(64, 110, true);
    render_blocks((uint32_t)(perSecond * seconds / 2.0));

    sound_engine_set_morph(0, 0.6);
    sound_engine_pitch_bend(0.3);

    if (sFrames == true) {
        edit_one_dial();
    }
    render_blocks((uint32_t)(perSecond * seconds / 2.0));

    sound_engine_note(48, 64, false);
    sound_engine_note(55, 64, false);
    sound_engine_note(64, 64, false);
    sound_engine_note(60, 127, true);
    render_blocks((uint32_t)(perSecond * seconds / 4.0));

    sound_engine_note(60, 64, false);
    render_blocks((uint32_t)(perSecond * seconds / 2.0));
    sound_engine_stop_hosted();
    return true;
}

static void usage(void) {
    fprintf(stderr,
            "usage: regress <patch.pch2> [options]\n"
            "       regress --list FILE [options]   one patch path a line, rendered in turn in one process\n"
            "  --rate HZ       the host's rate (default 48000; 96000 runs the graph at the host's rate)\n"
            "  --seconds S     the length of the chord (default 1)\n"
            "  --split N       the slot's worker: 0 serial, 1 inline, 2 threaded (default: the engine's own)\n"
            "  --frames        rebuild the snapshot every %u blocks, as a drawn frame does, and edit a dial halfway\n"
            "Prints '<hash> <seconds>' per patch: the hash of every output sample, and the render time so far.\n",
            FRAME_BLOCKS);
}

int main(int argc, char ** argv) {
    const char * patch   = NULL;
    const char * list    = NULL;
    double       rate    = 48000.0;
    double       seconds = 1.0;
    uint32_t     split   = UINT32_MAX;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "--rate") == 0) && ((i + 1) < argc)) {
            rate = atof(argv[++i]);
        } else if ((strcmp(argv[i], "--seconds") == 0) && ((i + 1) < argc)) {
            seconds = atof(argv[++i]);
        } else if ((strcmp(argv[i], "--split") == 0) && ((i + 1) < argc)) {
            split = (uint32_t)atoi(argv[++i]);
        } else if ((strcmp(argv[i], "--list") == 0) && ((i + 1) < argc)) {
            list = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0) {
            sFrames = true;
        } else if ((argv[i][0] != '-') && (patch == NULL)) {
            patch = argv[i];
        } else {
            usage();
            return 2;
        }
    }

    if ((patch == NULL) == (list == NULL)) {
        usage();
        return 2;
    }

    if (patch != NULL) {
        if (render_patch(patch, rate, seconds, split) == false) {
            printf("LOADFAIL %s\n", patch);
            return 1;
        }
        printf("%016llx %.4f\n", (unsigned long long)sHash, sTime);
        return 0;
    }
    FILE * file = fopen(list, "r");
    char   line[4096];

    if (file == NULL) {
        fprintf(stderr, "regress: cannot open %s\n", list);
        return 1;
    }

    // notes §3 - one process, so the hash runs on through the list and the time is a total
    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\n")] = '\0';

        if ((line[0] != '\0') && (render_patch(line, rate, seconds, split) == true)) {
            printf("%016llx %.4f %s\n", (unsigned long long)sHash, sTime, line);
        }
    }
    fclose(file);
    return 0;
}
