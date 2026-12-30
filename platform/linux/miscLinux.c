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

// Linux version of src/misc.mm's functions, as platform/windows/miscWin.c is the Windows one.

#include <GLFW/glfw3.h>

#include "misc.h"
#include "prefs.h"
#include "audioOutput.h"
#include "midiInput.h"
#include "midiOutput.h"
#include "synthlibWindow.h"

// No native menu bar to make (the application draws its own); the rest is misc.mm's, unchanged.
void setup_main_menu(void) {
    prefs_init("G2Alike");
    audio_output_load_settings();
    midi_input_load_settings();
    midi_output_load_settings();
    load_saved_settings();
}

void platform_begin_audio_activity(void) {
}

void platform_end_audio_activity(void) {
}

// TODO: logind's PrepareForSleep signal (D-Bus) -> usb_signal_reconnect()
void register_sleep_wake_notifications(void) {
}

// GLFW's own record: X11 delivers a held button's release to the window that saw the press, wherever the pointer is
bool platform_any_mouse_button_down(void) {
    GLFWwindow * window = (GLFWwindow *)synthlib_window();

    return (window != NULL) && ((glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
                                || (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
                                || (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS));
}

bool platform_window_covered(void) {
    return false;   // minimising is caught by GLFW in graphics.c; occlusion is not looked for here
}
