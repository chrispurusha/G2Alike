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
// Notes: Docs/code-notes/undoImage.c.md - "// notes §k" refers there.

#ifndef UNDO_IMAGE_H
#define UNDO_IMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "types.h"

#define UNDO_SCOPE_PERF    ((uint32_t)MAX_SLOTS)   // all four slots and the performance; below it, one slot

typedef struct {
    uint32_t  scope;
    uint8_t * data;
    size_t    size;
    char      name[CLAVIA_NAME_SIZE + 1];
    uint8_t   perfMode;
    int32_t   bankOrigin;
    uint32_t  pathSerial;
    char      path[FILE_PATH_SIZE];
} tUndoImage;

tUndoImage * undo_image_take(uint32_t scope);   // NULL if there is no memory for it
void undo_image_free(tUndoImage * image);
bool undo_image_same(const tUndoImage * a, const tUndoImage * b);
void undo_image_put(const tUndoImage * target, const tUndoImage * leaving);
size_t undo_image_size(const tUndoImage * image);

#endif /* UNDO_IMAGE_H */
