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

#ifndef TIPS_H
#define TIPS_H

#include "types.h"
#include "synthlibPopups.h"

#ifdef __cplusplus
extern "C" {
#endif

// The words that show when the pointer rests on something. Notes: Docs/code-notes/tips.c.md

// The frame
void tips_begin(bool here);                   // before anything is drawn; here: the pointer is in this window
void tips_canvas_done(void);                  // after the last pane
double tips_wait(void);                       // seconds until a frame is wanted, -1 for none
bool tips_typed(unsigned int typed);          // a character nothing else took: true if it was the key that turns them on and off
void tips_hover(bool on, tCoord at);          // the backdoor's: a pointer that is not there

#define TIPS_POPUP    {"tooltips", SYNTHLIB_POPUP_LAYER_CONTEXT_MENU - 5, false, NULL, tips_render, NULL, NULL, NULL, NULL, NULL}
void tips_render(void);

// On the canvas: only inside the pane being drawn
void tip_param(tModule * module, uint32_t paramRef, uint32_t paramIndex, const char * shown, tRectangle area, bool onCanvas);
void tip_mode(tModule * module, uint32_t modeRef, uint32_t modeIndex, tRectangle area);
void tip_jack(tModule * module, uint32_t listIndex, tRectangle area);
void tip_lamp(tModule * module, tRectangle area);
void tip_meter(tModule * module, tVolumeType type, tRectangle area);
void tip_canvas(tRectangle area, const char * name, const char * what);

// Anywhere else
void tip_at(tRectangle area, const char * name, const char * what);
void tip_valued(tRectangle area, const char * name, const char * value, const char * what);
void tip_cover(tRectangle area);              // drawn over whatever was there

const char * tip_module_about(tModuleType type);
const char * tip_param_help(tModule * module, uint32_t paramRef, uint32_t paramIndex, char * name, size_t nameSize);

#ifdef __cplusplus
}
#endif

#endif // TIPS_H
