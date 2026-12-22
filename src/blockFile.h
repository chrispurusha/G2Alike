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

#ifndef BLOCK_FILE_H
#define BLOCK_FILE_H

#include <stdint.h>

#include "types.h"

// The menus' two halves, before and after the trip through the GUI queue
void block_save_begin(void);
void block_save_open(void);
void block_insert_begin(uint32_t column, uint32_t row);
void block_insert_open(void);

// NULL when done, otherwise what went wrong, for the user
const char * block_save(const char * path);
const char * block_insert(const char * path, uint32_t slot, uint32_t location, uint32_t column, uint32_t row);

// The two steps of an insert, for a caller that shows the block in between
const char * block_load(const char * path, tClipboard * out);
const char * block_place(const tClipboard * block, uint32_t slot, uint32_t location, uint32_t column, uint32_t row);

#endif /* BLOCK_FILE_H */
