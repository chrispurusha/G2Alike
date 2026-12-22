# g2ViewX11.c - notes

The Linux editor window of the G2Alike plug-in: the counterpart to `g2ViewWin.c` and `g2View.m`, with the same entry
points. Written 2026-12-22; opens and draws in REAPER 7.86 (aarch64) with software GL.

## 1. What it is
An X11 window drawn with OpenGL (GLX) through SynthLib's `renderBackendGL.c`, handed to SynthLib's
`synthlibPluginVst3ViewX11.cpp` as a `tSynthLibViewX11`. The host's run loop calls `dispatch` when X events arrive and
`tick` at 30 Hz. Sizes are pixels, the scale 1.0: HiDPI is not handled yet.

## 2. One connection
As SynthLib's `synthlibPanelViewX11.c` (its notes §2): one Display and one root GLX context for the library, every
editor's context sharing objects with the root, so the glyph textures outlive any one editor. Both are let go in a
destructor, as the library is unloaded.

## 3. `g2_view_request_redraw()`
Called from any thread, and Xlib is not ours to call from any thread: it only counts, and each editor compares the
count with the one it last drew at.

## 4. `cursor_capture()`
Hidden, not locked, as on Windows (`g2ViewWin.c.md` §2): a virtual machine's absolute pointer cannot be put back. X's
implicit grab keeps the moves coming while the button is held, but a drag ends at the edge of the screen.

## 5. `key_press()`
Popups first, then Ctrl shortcuts (Ctrl stands in for Cmd) from the unshifted key, then the character typed.

## 6. `recover_lost_release()`
As `g2ViewWin.c.md` §6, asking the X server whether the button is still down.

## 7. `g2_view_create()`
The document is selected and the context made current before `g2_draw_init()`, as `g2ViewWin.c.md` §7 explains.
