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
// Notes: Docs/code-notes/blocksPanel.c.md - "// notes §k" refers there.

#ifndef BLOCKS_PANEL_H
#define BLOCKS_PANEL_H

#include "sysIncludes.h"
#include "types.h"
#include "floatingPanel.h"

typedef struct {
    bool           active;
    tFloatingPanel panel;    // see floatingPanel.h
} tBlocksPanel;

extern tBlocksPanel gBlocksPanel;

void open_blocks_panel(void);
void close_blocks_panel(void);
void blocks_panel_show(const char * path);    // a block just saved: listed, and picked if the panel is open

void render_blocks_panel(void);
bool handle_blocks_panel_mouse(tCoord coord, tMouseButton mouseButton);
bool handle_blocks_panel_key(int key, int mods, int action);

// notes §2 - from the coordinator, whichever panel is in front
bool blocks_panel_drag(tCoord coord);
bool blocks_panel_release(tCoord coord);
void blocks_panel_abandon_drag(void);
bool blocks_panel_scroll(tCoord coord, double yDelta);

// notes §3
bool blocks_panel_typing(void);
bool blocks_panel_char(unsigned int value);
void blocks_panel_end_typing(void);

#endif /* BLOCKS_PANEL_H */
