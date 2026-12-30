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
// Notes: Docs/code-notes/g2AppStubs.c.md - "// notes §k" refers there.

// notes §1

#include "sysIncludes.h"
// notes §2
#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "geometry.h"
#include "mouseHandle.h"
#include "msgQueue.h"
#include "globalVars.h"   // gToGuiThread / gToUsbThread
#include "g2AppStubs.h"
#include "undo.h"
#include "mutatorUI.h"
#include "paramOverlay.h"
#include "utilsGraphics.h"
#include "synthlibGlobals.h"
#include "g2View.h"
#include "prefs.h"
#include "g2Prefs.h"
#include "canvasDrag.h"

// notes §3

// notes §4

// notes §5
void msg_send(tMessageQueue * msgQueue, const void * content) {
    if ((msgQueue != &gToGuiThread) || (content == NULL)) {
        return;
    }
    gDoc->hostedGuiMsg      = *(const tMessageContent *)content;
    gDoc->hostedGuiMsgValid = true;
}

bool g2_take_gui_message(tMessageContent * out) {
    if ((gDoc->hostedGuiMsgValid == false) || (out == NULL)) {
        return false;
    }
    *out                    = gDoc->hostedGuiMsg;
    gDoc->hostedGuiMsgValid = false;
    return true;
}

// A device operation starting or finishing. The plug-in never performs one — there is no G2 — but
// menuActions.c references these unconditionally.
void device_op_begin(const char * label) {
    (void)label;
}

void device_op_end(void) {
}

int bank_backup_count(const char * folder, bool isPerf, uint32_t bank) {
    (void)folder;
    (void)isPerf;
    (void)bank;
    return -1;
}

// save_zoom_factors() is REAL now — persistence.c is linked, so zoom persists here as it does in the
// application.

// The application's Controls menu calls this when the dial mode changes. Route it to the plug-in's
// own prefs so the setting persists here too — synthlib_set_dial_mode() already writes it, so this
// only has to not throw the value away.
// Ends a dial drag. The application also restores the cursor it hid; there is nothing hidden here.
void finish_param_drag(void) {
    (void)canvas_param_drag_release();
}

// True while a drag that hides the cursor is running. The plug-in cannot hide the cursor, so the
// only honest answer is no — which is also what makes hover highlighting behave during a dial drag.
bool is_cursor_hidden_dragging(void) {
    return false;
}

// MIDI Learn's "what controller arrived last". No MIDI input layer here — the host delivers events
// straight to the processor — so there is nothing to report.
int32_t midi_input_last_cc(void) {
    return -1;
}

// open_toggle_menu(), open_mode_toggle_menu() and find_unique_module_id() are NO LONGER STUBS —
// menus.c is linked in now, so the drop-down a toggle or menu parameter opens is the application's
// own. It was stubbed only while SynthLib's context-menu system could not be linked.

// notes §6

// The application's wake-the-render-loop wrapper (graphics.c). It is one line there too — this is
// not a stub so much as the same function, since synthlib_request_redraw() above already does the
// right thing in a plug-in. Every menu action calls it.
void wake_glfw(void) {
    synthlib_request_redraw();
}

// notes §8
void notify_full_patch_change(void) {
    gLocation = locationVa;
    synthlib_request_redraw();
}

