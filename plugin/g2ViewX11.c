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
// Notes: Docs/code-notes/g2ViewX11.c.md - "// notes §k" refers there.

// notes §1

#if defined (__linux__)

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <GL/gl.h>
#include <GL/glx.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <GLFW/glfw3.h>    // the key codes SynthLib's popups take

#include "renderBackend.h"
#include "defs.h"          // WHEEL_SCROLL_STEP
#include "g2Draw.h"
#include "g2View.h"
#include "g2Input.h"
#include "inputState.h"
#include "soundEngine.h"
#include "synthlibViewX11.h"

typedef struct tG2X11 {
    tSynthLibViewX11 view;       // what the VST3 wrapper sees; view.self is this
    Window           window;
    GLXContext       context;
    void *           doc;        // the instance's tG2Document; owned by g2Plugin.c
    int              width;
    int              height;
    bool             shown;
    bool             dirty;
    bool             ticking;    // a drag or a hover wants g2_input_drag_tick()
    bool             pressed;
    bool             evenTick;   // the meters are looked at on every other tick, or on each with the I/O lamps on
    uint32_t         redrawSeen;
    int              lastX;
    int              lastY;
    struct tG2X11 *  next;
} tG2X11;

// notes §2: one connection and one root context for every editor of this library
static Display *        gDisplay      = NULL;
static GLXFBConfig      gConfig       = NULL;
static XVisualInfo      gVisual;
static Colormap         gColormap     = 0;
static GLXContext       gRootContext  = NULL;
static Cursor           gBlankCursor  = 0;
static tG2X11 *         gViews        = NULL;
static tG2X11 *         gLastDrawn    = NULL;
static bool             gNextIsRepeat = false;
static _Atomic uint32_t gRedrawAsked  = 0;    // notes §3

// ------------------------------------------------------------------------------------------------
// The pointer
// ------------------------------------------------------------------------------------------------

// notes §4
static bool     gCursorHidden = false;
static tG2X11 * gInputView    = NULL;    // the editor whose event is being handled
static tG2X11 * gCursorView   = NULL;    // the editor the pointer is hidden over

bool cursor_is_captured(void) {
    return gCursorHidden;
}

void cursor_capture(void) {
    if (gCursorHidden) {
        return;
    }
    gCursorHidden = true;
    gCursorView   = gInputView;

    if (gCursorView != NULL) {
        XDefineCursor(gDisplay, gCursorView->window, gBlankCursor);
    }
}

void cursor_release(void) {
    if (gCursorHidden == false) {
        return;
    }
    gCursorHidden = false;

    if (gCursorView != NULL) {
        XUndefineCursor(gDisplay, gCursorView->window);
        gCursorView = NULL;
    }
}

// ------------------------------------------------------------------------------------------------
// The connection and OpenGL
// ------------------------------------------------------------------------------------------------

static int ignore_x_error(Display * display, XErrorEvent * error) {
    (void)display;
    (void)error;
    return 0;
}

// GFX_MSAA_SAMPLES if the driver has it, else plain; a 24-bit visual, as a compositor shows through a 32-bit one
static bool choose_config(void) {
    for (int multisample = (GFX_MSAA_SAMPLES > 1) ? 1 : 0; multisample >= 0; multisample--) {
        const int     attributes[] = {
            GLX_X_RENDERABLE,   True,
            GLX_DRAWABLE_TYPE,  GLX_WINDOW_BIT,
            GLX_RENDER_TYPE,    GLX_RGBA_BIT,
            GLX_X_VISUAL_TYPE,  GLX_TRUE_COLOR,
            GLX_RED_SIZE,       8,
            GLX_GREEN_SIZE,     8,
            GLX_BLUE_SIZE,      8,
            GLX_DOUBLEBUFFER,   True,
            GLX_SAMPLE_BUFFERS, multisample,
            GLX_SAMPLES,        multisample ? GFX_MSAA_SAMPLES : 0,
            None
        };
        int           count   = 0;
        GLXFBConfig * configs = glXChooseFBConfig(gDisplay, DefaultScreen(gDisplay), attributes, &count);
        bool          found   = false;

        for (int i = 0; (configs != NULL) && (i < count) && (found == false); i++) {
            XVisualInfo * visual = glXGetVisualFromFBConfig(gDisplay, configs[i]);

            if (visual != NULL) {
                if (visual->depth == 24) {
                    gConfig = configs[i];
                    gVisual = *visual;
                    found   = true;
                }
                XFree(visual);
            }
        }

        if (configs != NULL) {
            XFree(configs);
        }

        if (found) {
            return true;
        }
    }

    return false;
}

static bool ensure_display(void) {
    if (gRootContext != NULL) {
        return true;
    }

    if (gDisplay == NULL) {
        gDisplay = XOpenDisplay(NULL);
    }

    if ((gDisplay == NULL) || (choose_config() == false)) {
        return false;
    }
    Window root = RootWindow(gDisplay, gVisual.screen);

    gRootContext = glXCreateNewContext(gDisplay, gConfig, GLX_RGBA_TYPE, NULL, True);

    if (gRootContext == NULL) {
        return false;
    }
    gColormap    = XCreateColormap(gDisplay, root, gVisual.visual, AllocNone);

    const char nothing[8] = {0};
    Pixmap     blank      = XCreateBitmapFromData(gDisplay, root, nothing, 8, 8);
    XColor     black      = {0};

    gBlankCursor = XCreatePixmapCursor(gDisplay, blank, blank, &black, &black, 0, 0);
    XFreePixmap(gDisplay, blank);
    return true;
}

__attribute__((destructor)) static void close_display(void) {
    if (gDisplay == NULL) {
        return;
    }

    if (gRootContext != NULL) {
        glXMakeCurrent(gDisplay, None, NULL);
        glXDestroyContext(gDisplay, gRootContext);
    }
    XCloseDisplay(gDisplay);    // the cursor and the colormap go with it
    gDisplay = NULL;
}

// Drawing waits for no vertical blank, so a frame cannot hold up the host's interface
static void no_vsync(tG2X11 * w) {
    typedef void (*tSwapIntervalExt)(Display *, GLXDrawable, int);
    typedef int  (*tSwapIntervalMesa)(unsigned int);
    tSwapIntervalExt  ext  = (tSwapIntervalExt)glXGetProcAddress((const GLubyte *)"glXSwapIntervalEXT");
    tSwapIntervalMesa mesa = (tSwapIntervalMesa)glXGetProcAddress((const GLubyte *)"glXSwapIntervalMESA");
    const char *      list = glXQueryExtensionsString(gDisplay, gVisual.screen);

    if ((ext != NULL) && (list != NULL) && (strstr(list, "GLX_EXT_swap_control") != NULL)) {
        ext(gDisplay, w->window, 0);
    } else if ((mesa != NULL) && (list != NULL) && (strstr(list, "GLX_MESA_swap_control") != NULL)) {
        mesa(0u);
    }
}

// ------------------------------------------------------------------------------------------------
// Drawing
// ------------------------------------------------------------------------------------------------

static void enter(tG2X11 * w) {
    g2_draw_enter(w->doc);

    if (glXGetCurrentContext() != w->context) {
        glXMakeCurrent(gDisplay, w->window, w->context);
    }
}

static void draw_now(tG2X11 * w) {
    w->dirty      = false;
    w->redrawSeen = atomic_load(&gRedrawAsked);

    if ((w->shown == false) || (w->width < 1) || (w->height < 1)) {
        return;
    }
    enter(w);
    gLastDrawn    = w;
    g2_draw_frame(w->width, w->height, 1.0);
    glXSwapBuffers(gDisplay, w->window);
}

// The click-region registry is one per process and holds whichever editor drew last, as in g2ViewWin.c
static void enter_for_input(tG2X11 * w) {
    enter(w);
    gInputView = w;

    if (gLastDrawn != w) {
        draw_now(w);
    }
}

// ------------------------------------------------------------------------------------------------
// Input
// ------------------------------------------------------------------------------------------------

static void push_modifiers(unsigned int state) {
    uint32_t bits = (uint32_t)eModifierNone;

    if ((state & ShiftMask) != 0) {
        bits |= (uint32_t)eModifierShift;
    }

    if ((state & Mod4Mask) != 0) {
        bits |= (uint32_t)eModifierCmd;    // Super, as GLFW maps it for the application
    }

    if ((state & Mod1Mask) != 0) {
        bits |= (uint32_t)eModifierAlt;
    }

    if ((state & ControlMask) != 0) {
        bits |= (uint32_t)eModifierCtrl;
    }
    set_modifier_state(bits);
}

static int glfw_key_for_keysym(KeySym sym) {
    switch (sym) {
        case XK_Escape:    return GLFW_KEY_ESCAPE;
        case XK_Return:
        case XK_KP_Enter:  return GLFW_KEY_ENTER;
        case XK_BackSpace: return GLFW_KEY_BACKSPACE;
        case XK_Tab:       return GLFW_KEY_TAB;
        case XK_Delete:    return GLFW_KEY_DELETE;
        case XK_Left:      return GLFW_KEY_LEFT;
        case XK_Right:     return GLFW_KEY_RIGHT;
        case XK_Up:        return GLFW_KEY_UP;
        case XK_Down:      return GLFW_KEY_DOWN;
        case XK_Home:      return GLFW_KEY_HOME;
        case XK_End:       return GLFW_KEY_END;
        case XK_Prior:     return GLFW_KEY_PAGE_UP;
        case XK_Next:      return GLFW_KEY_PAGE_DOWN;
        default:           return GLFW_KEY_UNKNOWN;
    }
}

// Latin-1 keysyms are their own code points, and Unicode ones carry theirs below 0x01000000
static unsigned int codepoint_for_keysym(KeySym sym) {
    if (((sym >= 0x20) && (sym <= 0x7E)) || ((sym >= 0xA0) && (sym <= 0xFF))) {
        return (unsigned int)sym;
    }

    if ((sym & 0xFF000000) == 0x01000000) {
        return (unsigned int)(sym & 0x00FFFFFF);
    }

    switch (sym) {
        case XK_KP_Add:      return '+';
        case XK_KP_Subtract: return '-';
        default:             return 0u;
    }
}

// notes §5
static void key_press(tG2X11 * w, XKeyEvent * event, bool isRepeat) {
    char         text[16];
    KeySym       sym       = NoSymbol;

    XLookupString(event, text, sizeof(text), &sym, NULL);

    int          key       = glfw_key_for_keysym(sym);
    unsigned int character = (key == GLFW_KEY_UNKNOWN) ? codepoint_for_keysym(sym) : 0u;

    if ((key != GLFW_KEY_UNKNOWN) && g2_input_popup_key_glfw(key, 0u, isRepeat)) {
        w->dirty = true;
        return;
    }

    if ((event->state & ControlMask) != 0) {
        unsigned int plain = codepoint_for_keysym(XLookupKeysym(event, 0));

        if ((plain != 0u) && g2_input_key((int)plain, true)) {
            w->dirty = true;
        }
        return;
    }

    if ((character != 0u) && (g2_input_popup_key_glfw(GLFW_KEY_UNKNOWN, character, isRepeat)
                              || g2_input_key((int)character, false))) {
        w->dirty = true;
    }
}

static void button_press(tG2X11 * w, XButtonEvent * event) {
    double x = (double)event->x;
    double y = (double)event->y;

    switch (event->button) {
        case Button1:
            XSetInputFocus(gDisplay, w->window, RevertToParent, event->time);
            w->lastX   = event->x;
            w->lastY   = event->y;
            w->pressed = true;
            w->ticking = true;
            g2_input_mouse_event(x, y, eClickPress);
            break;

        case Button4:
            g2_input_scroll(x, y, 0.0, WHEEL_SCROLL_STEP);
            break;

        case Button5:
            g2_input_scroll(x, y, 0.0, -WHEEL_SCROLL_STEP);
            break;

        case 6:    // a wheel tilted, or a two-finger swipe, left and right: X.h names no more than five buttons
            g2_input_scroll(x, y, WHEEL_SCROLL_STEP, 0.0);
            break;

        case 7:
            g2_input_scroll(x, y, -WHEEL_SCROLL_STEP, 0.0);
            break;

        default:
            break;
    }
    w->dirty = true;
}

static void button_release(tG2X11 * w, XButtonEvent * event) {
    if (event->button == Button1) {
        w->lastX   = event->x;
        w->lastY   = event->y;
        w->pressed = false;
        g2_input_mouse_event((double)event->x, (double)event->y, eClickRelease);
    } else if (event->button == Button3) {
        g2_input_right_click((double)event->x, (double)event->y);
    } else {
        return;
    }
    w->ticking = true;
    w->dirty   = true;
}

static void motion(tG2X11 * w, XMotionEvent * event) {
    if ((event->state & Button1Mask) == 0) {
        g2_input_hover((double)event->x, (double)event->y);
        w->ticking = true;
    } else if (cursor_is_captured()) {
        g2_input_drag_by((double)(event->x - w->lastX), (double)(event->y - w->lastY));
    } else {
        g2_input_mouse_event((double)event->x, (double)event->y, eClickDrag);
    }
    w->lastX = event->x;
    w->lastY = event->y;
    w->dirty = true;
}

// notes §6
static void recover_lost_release(tG2X11 * w) {
    Window       root  = 0;
    Window       child = 0;
    int          rootX = 0;
    int          rootY = 0;
    int          x     = 0;
    int          y     = 0;
    unsigned int mask  = 0;

    if ((w->pressed == false) || (cursor_is_captured() == false)) {
        return;
    }

    if ((XQueryPointer(gDisplay, w->window, &root, &child, &rootX, &rootY, &x, &y, &mask) == True)
       && ((mask & Button1Mask) != 0)) {
        return;
    }

    if (XPending(gDisplay) > 0) {
        return;    // the release itself may be among them
    }
    w->pressed = false;
    g2_input_mouse_event((double)w->lastX, (double)w->lastY, eClickRelease);
    w->dirty   = true;
}

static void handle(tG2X11 * w, XEvent * event) {
    switch (event->type) {
        case Expose:
            w->dirty = true;
            break;

        case MapNotify:
            w->shown = true;
            w->dirty = true;
            break;

        case UnmapNotify:
            w->shown = false;
            break;

        case ConfigureNotify:
            if ((event->xconfigure.width != w->width) || (event->xconfigure.height != w->height)) {
                w->width  = event->xconfigure.width;
                w->height = event->xconfigure.height;
                w->dirty  = true;
            }
            break;

        case ButtonPress:
            enter_for_input(w);
            push_modifiers(event->xbutton.state);
            button_press(w, &event->xbutton);
            break;

        case ButtonRelease:
            enter_for_input(w);
            push_modifiers(event->xbutton.state);
            button_release(w, &event->xbutton);
            break;

        case MotionNotify:
            enter_for_input(w);
            push_modifiers(event->xmotion.state);
            motion(w, &event->xmotion);
            break;

        case LeaveNotify:
            if (w->pressed == false) {
                enter(w);
                g2_input_pointer_left();
                w->dirty = true;
            }
            break;

        case KeyPress:
            enter_for_input(w);
            push_modifiers(event->xkey.state);
            key_press(w, &event->xkey, gNextIsRepeat);
            gNextIsRepeat = false;
            break;

        case KeyRelease:
            push_modifiers(event->xkey.state);

            // a held key repeats as a release and a press at the same moment (SynthLib synthlibPanelViewX11 notes §6)
            if (XEventsQueued(gDisplay, QueuedAfterReading) > 0) {
                XEvent following;

                XPeekEvent(gDisplay, &following);
                gNextIsRepeat = (following.type == KeyPress) && (following.xkey.keycode == event->xkey.keycode)
                                && (following.xkey.time == event->xkey.time);
            }
            break;

        default:
            break;
    }
    gInputView = NULL;
}

// ------------------------------------------------------------------------------------------------
// The tSynthLibViewX11 calls
// ------------------------------------------------------------------------------------------------

static void view_attach(void * self, unsigned long parent) {
    tG2X11 * w = (tG2X11 *)self;

    XReparentWindow(gDisplay, w->window, (Window)parent, 0, 0);
    XMapWindow(gDisplay, w->window);
    XFlush(gDisplay);
}

static void view_dispatch(void * self) {
    (void)self;    // the connection is shared: every editor's events are read here, each to its own

    while (XPending(gDisplay) > 0) {
        XEvent event;

        XNextEvent(gDisplay, &event);

        for (tG2X11 * w = gViews; w != NULL; w = w->next) {
            if (w->window == event.xany.window) {
                handle(w, &event);
                break;
            }
        }
    }

    for (tG2X11 * w = gViews; w != NULL; w = w->next) {
        if (w->dirty || (w->redrawSeen != atomic_load(&gRedrawAsked))) {
            draw_now(w);
        }
    }
}

static void view_tick(void * self) {
    tG2X11 * w = (tG2X11 *)self;

    if (w->ticking) {
        enter_for_input(w);
        recover_lost_release(w);
        w->ticking = g2_input_drag_tick() || w->pressed;
        w->dirty   = true;
        gInputView = NULL;
    }
    w->evenTick = !w->evenTick;

    enter(w);

    if (w->evenTick || g2_draw_lamps_on()) {
        (void)sound_engine_meters_dirty();

        if ((sound_engine_active() == true) || g2_draw_tip_due()) {
            w->dirty = true;
        }
    }
    view_dispatch(self);
}

static void view_resize(void * self, int pixelWidth, int pixelHeight) {
    tG2X11 * w = (tG2X11 *)self;

    if ((pixelWidth < 1) || (pixelHeight < 1)) {
        return;
    }
    w->width  = pixelWidth;
    w->height = pixelHeight;
    w->dirty  = true;
    XResizeWindow(gDisplay, w->window, (unsigned int)pixelWidth, (unsigned int)pixelHeight);
    XFlush(gDisplay);
}

static void view_destroy(void * self) {
    tG2X11 * w = (tG2X11 *)self;

    for (tG2X11 ** link = &gViews; *link != NULL; link = &(*link)->next) {
        if (*link == w) {
            *link = w->next;
            break;
        }
    }

    cursor_release();    // an editor closed mid-drag must not leave the host without a pointer

    if (gLastDrawn == w) {
        gLastDrawn = NULL;
    }
    gfx_detach_window((void *)(uintptr_t)w->window);

    if (glXGetCurrentContext() == w->context) {
        glXMakeCurrent(gDisplay, None, NULL);
    }
    glXDestroyContext(gDisplay, w->context);    // its textures live on in the root context it shares with

    // the host may have destroyed its window, and ours inside it, already
    int (*previous)(Display *, XErrorEvent *) = XSetErrorHandler(ignore_x_error);

    XDestroyWindow(gDisplay, w->window);
    XSync(gDisplay, False);
    XSetErrorHandler(previous);
    free(w);
}

// ------------------------------------------------------------------------------------------------
// The plug-in's side
// ------------------------------------------------------------------------------------------------

// notes §3
void g2_view_request_redraw(void) {
    atomic_fetch_add(&gRedrawAsked, 1u);
}

// notes §7: a tSynthLibViewX11 *, which SynthLib's VST3 view puts in the host's window
void * g2_view_create(void * doc, double width, double height) {
    if (ensure_display() == false) {
        return NULL;
    }
    tG2X11 *             w          = (tG2X11 *)calloc(1, sizeof(tG2X11));
    XSetWindowAttributes attributes = {0};

    if (w == NULL) {
        return NULL;
    }
    attributes.colormap   = gColormap;
    attributes.event_mask = ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask
                            | PointerMotionMask | LeaveWindowMask | KeyPressMask | KeyReleaseMask;
    w->doc                = doc;
    w->width              = (width >= 1.0) ? (int)width : 1;
    w->height             = (height >= 1.0) ? (int)height : 1;
    w->window             = XCreateWindow(gDisplay, RootWindow(gDisplay, gVisual.screen), 0, 0, (unsigned int)w->width,
                                          (unsigned int)w->height, 0, gVisual.depth, InputOutput, gVisual.visual,
                                          CWColormap | CWBorderPixel | CWBackPixmap | CWEventMask, &attributes);
    w->context            = glXCreateNewContext(gDisplay, gConfig, GLX_RGBA_TYPE, gRootContext, True);

    if (w->context == NULL) {
        XDestroyWindow(gDisplay, w->window);
        free(w);
        return NULL;
    }
    enter(w);    // before g2_draw_init(), which sets up the current document's top bar
    no_vsync(w);
    gfx_backend_choose(eRenderBackendOpenGL);
    gfx_attach_window((void *)(uintptr_t)w->window);
    g2_draw_init();

    w->view.window   = (unsigned long)w->window;
    w->view.fd       = ConnectionNumber(gDisplay);
    w->view.self     = w;
    w->view.attach   = view_attach;
    w->view.dispatch = view_dispatch;
    w->view.tick     = view_tick;
    w->view.resize   = view_resize;
    w->view.destroy  = view_destroy;
    w->dirty         = true;
    w->next          = gViews;
    gViews           = w;
    return &w->view;
}

void g2_view_destroy(void * view) {
    tSynthLibViewX11 * x11 = (tSynthLibViewX11 *)view;

    x11->destroy(x11->self);
}

#endif // __linux__
