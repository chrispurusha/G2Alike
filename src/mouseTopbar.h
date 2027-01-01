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

#ifndef __MOUSE_TOPBAR_H__
#define __MOUSE_TOPBAR_H__

#include "sysIncludes.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef SYNTHLIB_PLUGIN_BUILD
void topbar_step_after_present(void);
#endif

bool handle_topbar_left_down(tCoord coord, uint32_t slot);
bool handle_topbar_left_up(tCoord coord, uint32_t slot);
bool handle_topbar_right_up(tCoord coord);
void topbar_select_slot(uint32_t slot);           // the A-D buttons, for the keys that press them
void topbar_select_variation(uint32_t variation); // 0-7; with Shift it links, as the topbar's button does
void topbar_toggle_clock_run(void);               // the clock's Run/Stop button

#ifdef __cplusplus
}
#endif

#endif // __MOUSE_TOPBAR_H__
