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
// Notes: Docs/code-notes/programBanks.c.md

#ifndef __PROGRAM_BANKS_H__
#define __PROGRAM_BANKS_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROGRAM_BANKS_MAX    (128)
#define PROGRAMS_PER_BANK    (128)

// notes §1 - the bank folder: patches and performances on this computer that program changes choose from
const char * program_banks_folder(void);           // "" for none
void program_banks_choose(const char * folder);    // remembered, and read
void program_banks_read(void);                     // the remembered one, again
uint32_t program_banks_count(bool isPerf);         // banks
uint32_t program_banks_files(bool isPerf);

// The file at a bank and program, both from 0. isPerf goes in as the kind the mode asks for and comes out as the kind
// found: the other one where the folder has none of the first. False where there is nothing.
bool program_banks_file(uint32_t bank, uint32_t program, bool * isPerf, char * path, size_t size);

#ifndef SYNTHLIB_PLUGIN_BUILD
// notes §3 - the application's MIDI. A message; true where this has taken it: a program change, a bank select, or
// anything that comes while a program loads, played by replay once it has
bool program_change_message(uint32_t word, bool ours, void (*replay)(uint32_t word));

// The user interface's thread, every pass: loads what was asked for, through load
void program_change_tick(void ( *load )(const char * path));
#endif

#ifdef __cplusplus
}
#endif

#endif // __PROGRAM_BANKS_H__
