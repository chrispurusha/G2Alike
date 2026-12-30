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
#ifndef __LABEL_PLACEMENT_H__
#define __LABEL_PLACEMENT_H__

#include "sysIncludes.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SIGNAL_RING_REACH    (4.0)    // a level ring's edge past its socket's
#define CAPTION_INSET        (4.0)    // captions stay this far inside the face

// Where a socket's label goes: over it, or beside it where sockets are stacked or there is no room. Every face by the same rule
tLabelLoc connector_label_place(tModule * module, tRectangle face, uint32_t listIndex);
tRectangle connector_label_rectangle(tRectangle socket, tRectangle face, const char * label, double gap, tLabelLoc place);

// How far a label stands from its socket: clear of the ring, for a socket that can have one
double connector_label_gap(tConnectorType baseType);

// "-" and "--" are not labels: they draw the line from a socket to the dial it feeds
bool connector_label_is_dial_link(const char * label);

#ifdef __cplusplus
}
#endif

#endif // __LABEL_PLACEMENT_H__
