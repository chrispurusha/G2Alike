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
// Notes: Docs/code-notes/blockLibrary.c.md - "// notes §k" refers there.

#ifndef BLOCK_LIBRARY_H
#define BLOCK_LIBRARY_H

#include "sysIncludes.h"
#include "defs.h"

#define BLOCK_NAME_SIZE     (96)
#define BLOCK_GROUP_SIZE    (160)
#define BLOCK_TAGS_SIZE     (160)
#define BLOCK_NOTES_SIZE    (2048)

typedef struct {
    char     path[FILE_PATH_SIZE];
    char     name[BLOCK_NAME_SIZE];       // the file's name, no extension
    char     group[BLOCK_GROUP_SIZE];     // its subfolder within the blocks folder, empty for the folder itself
    char     tags[BLOCK_TAGS_SIZE];
    char     notes[BLOCK_NOTES_SIZE];     // free text only, lines ending in \n
    uint32_t moduleCount;
    bool     readable;
    bool     favourite;
} tBlock;

// notes §1 - everything in the blocks folder, sorted by group and then name
void block_library_scan(void);
uint32_t block_library_count(void);
const tBlock * block_library_get(uint32_t index);
bool block_library_full(void);     // there was more than it can list
int32_t block_library_find(const char * path);

bool block_library_matches(const tBlock * block, const char * search);

// NULL when done, otherwise what went wrong, for the user
const char * block_library_set_notes(uint32_t index, const char * tags, const char * notes);
const char * block_library_set_favourite(uint32_t index, bool favourite);

#endif /* BLOCK_LIBRARY_H */
