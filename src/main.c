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
// Notes: Docs/code-notes/main.c.md - "// notes §k" refers there.

#ifdef __cplusplus
extern "C" {
#endif

#include <signal.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "synthlibVersion.h"
#include "usbLog.h"
#include "types.h"
#include "graphics.h"
#include "programBanks.h"
#include "undo.h"
#include "dataBase.h"
#include "usbComms.h"
#include "misc.h"
#include "globalVars.h"
#include "prefs.h"
#include "moduleResourcesAccess.h"
#include "mouseHandle.h"
#include "soundEngine.h"
#include "midiInput.h"
#include "midiOutput.h"
#include "appMenuBar.h"
#include "main.h"

static void signal_handler(int sigraised) {
    LOG_DEBUG("\nSig Handler!!! %d\n", sigraised);

    synthlib_request_quit();

    _exit(0);
}

// A crash is left to the system, so it leaves a crash report
static int init_signals(void) {
    int retVal = EXIT_FAILURE;

    if (signal(SIGINT, signal_handler) != SIG_ERR) {
        retVal = EXIT_SUCCESS;
    }

    if (signal(SIGTERM, signal_handler) != SIG_ERR) {
        retVal = EXIT_SUCCESS;
    }
    return retVal;
}

int main(int argc, char ** argv) {
    init_signals();

    init_database();
    init_module_resource_cache();

    // notes §1
    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        init_patch(slot);
    }

    // notes §2
    prefs_init("G2Alike");

    SYNTHLIB_APP_INIT();
#ifdef ENABLE_USB_LOG
    gSynthLibLogSink = usb_log_text;
#endif
    init_graphics();

    register_sleep_wake_notifications();
    setup_main_menu();

    // Open the local bank's A001 when one is configured. A connected G2 remains authoritative
    // when the USB thread starts; no patch is written to the instrument here.
    {
        char path[FILE_PATH_SIZE] = {0};
        bool isPerf = false;
        if (program_banks_file(0, 0, &isPerf, path, sizeof(path)) && !isPerf
            && read_file_into_memory_and_process(path)) {
            undo_invalidate();
            notify_full_patch_change();
        }
    }

    // MIDI input runs for the life of the application rather than with the sound engine: incoming
    // notes can be sent on to the G2, which is worth having whether or not the engine is switched on.
    if (midi_input_start() == false) {
        LOG_ERROR("MIDI input unavailable\n");
    }
    sound_engine_restore();
    start_usb_thread();

    do_graphics_loop();

    // Before the graphics teardown: stopping the engine waits for any render in flight to return,
    // and that render reads patch data the rest of the shutdown is entitled to tear down.
    sound_engine_stop();
    midi_input_stop();
    midi_output_stop();

    // The G2 is let go of before the process ends (usbComms notes §83)
    if (usb_thread_wait(1000) == false) {
        LOG_ERROR("USB thread still busy at quit\n");
    }
    clean_up_graphics();

    exit(EXIT_SUCCESS);
}

#ifdef __cplusplus
}
#endif
