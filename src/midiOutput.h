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

#ifndef __MIDI_OUTPUT_H__
#define __MIDI_OUTPUT_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where the sound engine's NoteSend, CtrlSend, PCSend, Automate and NoteZone modules send: one MIDI destination, or none
void midi_output_load_settings(void);    // once, after prefs_init()
void midi_output_stop(void);

// The destinations on the system now. An index is good until the next count
uint32_t midi_output_count(void);
const char * midi_output_name(uint32_t index);

#define MIDI_OUTPUT_NONE    (-1)
void midi_output_select(int32_t index);
bool midi_output_is_selected(int32_t index);

#ifdef __cplusplus
}
#endif

#endif // __MIDI_OUTPUT_H__
