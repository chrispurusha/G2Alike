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

// Force-included into every Linux compile by cmake/platform.cmake and the plug-in build, as platform/windows/winCompat.h
// is on Windows.

#ifndef __LINUX_COMPAT_H__
#define __LINUX_COMPAT_H__

// glibc's extensions, as macOS has its own by default; ahead of every system header, since the first fixes the rest
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "synthlibFontLinux.h"

#endif // __LINUX_COMPAT_H__
