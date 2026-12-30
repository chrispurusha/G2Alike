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
// Notes: Docs/code-notes/midiOutput.c.md - "// notes §k" refers there.

#ifdef __cplusplus
extern "C" {
#endif

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "synthlibMidi.h"
#include "synthlibMidiPorts.h"
#include "prefs.h"
#include "soundEngine.h"
#include "midiOutput.h"

#define PREF_KEY_DESTINATION    "midiOutputDestination"
#define MAX_DESTINATIONS        (32u)
#define POLL_NS                 (1000000L)
#define LOOK_AGAIN_POLLS        (1000u)    // a destination not there is looked for once a second

static char        gName[MAX_DESTINATIONS][SYNTHLIB_MIDI_PORT_NAME_MAX];
static uint32_t    gCount;
static char        gChosen[SYNTHLIB_MIDI_PORT_NAME_MAX];    // empty for none
static pthread_t   gThread;
static bool        gRunning;
static atomic_bool gStop;

static bool out_port_ensure(void) {
#ifdef __APPLE__
    static MIDIClientRef client = 0;
    static MIDIPortRef   port   = 0;

    if (port != 0) {
        return true;
    }

    if ((client == 0) && (MIDIClientCreate(CFSTR("G2Alike Out"), NULL, NULL, &client) != noErr)) {
        LOG_ERROR("MIDI output: MIDIClientCreate failed\n");
        client = 0;
        return false;
    }

    if (MIDIOutputPortCreate(client, CFSTR("G2Alike Out"), &port) != noErr) {
        LOG_ERROR("MIDI output: MIDIOutputPortCreate failed\n");
        port = 0;
        return false;
    }
    synthlib_midi_set_out_port(port);
#endif
    return true;
}

// notes §1
static void * send_thread(void * arg) {
    const struct timespec nap           = {0, POLL_NS};
    char                  name[SYNTHLIB_MIDI_PORT_NAME_MAX];
    uint8_t               down[16][128] = {{0u}};
    uint8_t               bytes[3]      = {0};
    uint32_t              length        = 0;
    uint32_t              polls         = 0;
    MIDIEndpointRef       to            = synthlib_midi_find_port(false, (const char *)arg);

    snprintf(name, sizeof(name), "%s", (const char *)arg);

    while (atomic_load(&gStop) == false) {
        while ((length = sound_engine_midi_out_next(bytes, NULL)) > 0u) {
            uint8_t kind = bytes[0] & 0xF0u;

            if ((kind == 0x90u) || (kind == 0x80u)) {
                down[bytes[0] & 0x0Fu][bytes[1]] = (kind == 0x90u) ? 1u : 0u;
            }

            if ((to != 0) && (synthlib_midi_send_to(bytes, length, to) == false)) {
                to = 0;
            }
        }

        if ((to == 0) && ((++polls % LOOK_AGAIN_POLLS) == 0u)) {
            to = synthlib_midi_find_port(false, name);
        }
        nanosleep(&nap, NULL);
    }

    // What is still held out there would sound for ever
    for (uint32_t channel = 0; (to != 0) && (channel < 16u); channel++) {
        for (uint32_t note = 0; note < 128u; note++) {
            if (down[channel][note] != 0u) {
                uint8_t off[3] = {(uint8_t)(0x80u | channel), (uint8_t)note, 0u};

                (void)synthlib_midi_send_to(off, sizeof(off), to);
            }
        }
    }

    return NULL;
}

void midi_output_stop(void) {
    if (gRunning == false) {
        return;
    }
    atomic_store(&gStop, true);
    pthread_join(gThread, NULL);
    gRunning = false;
}

static void output_start(void) {
    midi_output_stop();

    if ((gChosen[0] == '\0') || (out_port_ensure() == false)) {
        return;
    }
    sound_engine_midi_out_drop();    // what was sent while nothing listened
    atomic_store(&gStop, false);
    gRunning = (pthread_create(&gThread, NULL, send_thread, gChosen) == 0);
}

void midi_output_load_settings(void) {
    snprintf(gChosen, sizeof(gChosen), "%s", prefs_get_string(PREF_KEY_DESTINATION, ""));
    output_start();
}

uint32_t midi_output_count(void) {
    gCount = synthlib_midi_port_names(false, gName, MAX_DESTINATIONS);
    return gCount;
}

const char * midi_output_name(uint32_t index) {
    return (index < gCount) ? gName[index] : "";
}

void midi_output_select(int32_t index) {
    midi_output_stop();    // the thread reads the name as it starts
    snprintf(gChosen, sizeof(gChosen), "%s", (index >= 0) ? midi_output_name((uint32_t)index) : "");
    prefs_set_string(PREF_KEY_DESTINATION, gChosen);
    output_start();
}

bool midi_output_is_selected(int32_t index) {
    return (index < 0) ? (gChosen[0] == '\0') : ((gChosen[0] != '\0') && (strcmp(gChosen, midi_output_name((uint32_t)index)) == 0));
}

#ifdef __cplusplus
}
#endif
