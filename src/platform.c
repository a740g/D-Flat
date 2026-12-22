/* platform.c - D-Flat platform layer: OS windowing, input events,
   clipboard, OpenGL context, GL text renderer and the VGA cell grid. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#    include <windows.h>
#endif

#include "df_screen.h"
#include "keys.h"

#include "platform.h"

#if !defined(DF_PLATFORM_NATIVE_H)
#    define DF_PLATFORM_NATIVE_H
#    if defined(DF_OPENGL)
typedef union df_gfx_context {
#        ifdef DF_OPENGL
    DF_GlContext *native;
#        endif

} df_gfx_context;

typedef DF_ENUM(uint32_t, df_gfx_context_type){df_gfx_native_open_gl = DF_BIT(0)};
#    endif

/*! source data for the window (used by the APIs) */
#    ifdef DF_WINDOWS

#        ifndef WIN32_LEAN_AND_MEAN
#            define WIN32_LEAN_AND_MEAN
#        endif
#        ifndef OEMRESOURCE
#            define OEMRESOURCE
#        endif

#        include <windows.h>

struct DF_NativeImage {
    HBITMAP bitmap;
    uint8_t *bitmapBits;
    DF_Format format;
    HDC hdcMem;
};

#        ifdef DF_OPENGL
struct DF_GlContext {
    HGLRC ctx;
    int32_t format;
};
#        endif

struct DF_WindowSrc {
    HWND window;                                                                /*!< source window */
    HDC hdc;                                                                    /*!< source HDC */
    int32_t maxSizeW, maxSizeH, minSizeW, minSizeH, aspectRatioW, aspectRatioH; /*!< for setting max/min resize (DF_WINDOWS) */
    bool actionFrame; /* frame after a caption button was toggled (e.g. minimize, maximize or close) */
    WCHAR highSurrogate;
#        if defined(DF_OPENGL)
    df_gfx_context ctx;
    df_gfx_context_type gfxType;
#        endif
};

#    elif defined(DF_UNIX)
#        ifdef DF_X11
#            include <X11/Xlib.h>
#            include <X11/Xutil.h>

#            include <X11/Xresource.h>
#            include <X11/extensions/Xrandr.h>

#            ifndef df_xdnd_version
#                define df_xdnd_version 5
#            endif
#        endif

struct DF_NativeImage {
#        ifdef DF_X11
    XImage *bitmap;
#        endif
    uint8_t *buffer;
    DF_Format format;
};

#        if defined(DF_OPENGL)
struct DF_GlContext {
#            ifdef DF_X11
    struct __GLXcontextRec *ctx; /*!< source graphics context */
    void *config;
    Window window;
#            endif
};
#        endif

struct DF_WindowSrc {
    int32_t x, y, w, h;
#        if defined(DF_OPENGL)
    df_gfx_context ctx;
    df_gfx_context_type gfxType;
#        endif
#        ifdef DF_X11
    Window window; /*!< source window */
    Window parent; /*!< parent window */
    GC gc;
    XIC ic;
    uint64_t flashEnd;
#            ifdef DF_ADVANCED_SMOOTH_RESIZE
    int64_t counter_value;
    XID counter;
#            endif
#        endif /* DF_X11 */
};

#    elif defined(DF_MACOS)
#        include <CoreVideo/CoreVideo.h>

struct DF_NativeImage {
    DF_Format format;
    uint8_t *buffer;
    void *rep;
};

#        ifdef DF_OPENGL
struct DF_GlContext {
    void *ctx;
    void *format;
};
#        endif

struct DF_WindowSrc {
    void *window;
    void *view; /* apple viewpoint thingy */
    void *mouse;
    void *delegate;
#        if defined(DF_OPENGL)
    df_gfx_context ctx;
    df_gfx_context_type gfxType;
#        endif
};

#    endif

struct DF_Surface {
    uint8_t *data;
    int32_t w, h;
    DF_Format format;
    df_convert_image_data_func convertFunc;
    DF_NativeImage native;
};

/*! internal window data that is not specific to the OS */
typedef struct DF_WindowInternal {
    /*! which key df_os_window_should_close checks. Settting this to DF_KEY_NULL disables the feature. */
    DF_Key exitKey;
    int32_t lastMouseX, lastMouseY; /*!< last cusor point (for raw mouse data) */

    bool shouldClose;
    bool rawMouse;
    bool captureMouse;
    bool inFocus;
    bool mouseInside;
    DF_Keymod mod;
    DF_EventFlag enabledEvents;
    uint32_t flags;   /*!< windows flags (for DF to check and modify) */
    DF_Chrome chrome; /*!< OS window chrome mask (decorations) */
    int32_t oldX, oldY, oldW, oldH;
    bool oldBorderless;
    DF_Monitor *monitor;
    DF_MonitorMode oldMode, newMode;
} DF_WindowInternal;

struct DF_Window {
    DF_WindowSrc src;           /*!< src window data */
    DF_WindowInternal internal; /*!< internal window data that is not specific to the OS */
    void *userPtr;              /* ptr for user data */
    int32_t x, y, w, h;         /*!< position and size of the window */
}; /*!< window structure for the window */

typedef struct {
    bool current;
    bool prev;
} DF_KEY_STATE;

struct DF_MonitorNode {
    DF_Monitor mon;
    bool disconnected;
    DF_MonitorNode *next;
#    if defined(DF_X11)
    RROutput rrOutput;
    RRCrtc crtc;
#    endif
#    ifdef DF_WINDOWS
    HMONITOR hMonitor;
    WCHAR adapterName[32];
    WCHAR deviceName[32];
#    endif
#    ifdef DF_MACOS
    void *screen;
    CGDirectDisplayID display;
    uint32_t uintNum;
    CFArrayRef allModes;
#    endif
};

typedef struct df_monitor_list {
    DF_MonitorNode *head;
    DF_MonitorNode *cur;
} df_monitor_list;

typedef struct df_monitors {
    df_monitor_list list;
    size_t count;

    DF_MonitorNode *primary;
#    if (DF_PREALLOCATED_MONITORS)
    df_monitor_list freeList;
    DF_MonitorNode data[DF_PREALLOCATED_MONITORS];
#    endif
} df_monitors;

struct DF_Info {
    DF_Window *root;

    df_debug_func debugCallbackSrc;
    df_generic_func callbacks[DF_EVENT_COUNT];
    DF_Event events[df_max_events]; /* A circular buffer (FIFO), using eventBottom/Len  */

    int32_t eventBottom;
    int32_t eventLen;
    bool queueEvents;
    bool polledEvents;

    uint32_t apiKeycodes[DF_KEY_FINAL];
#    if defined(DF_X11)
    DF_Key keycodes[256];
#    elif defined(DF_WINDOWS)
    DF_Key keycodes[512];
#    elif defined(DF_MACOS)
    DF_Key keycodes[128];
#    endif

    bool stopCheckEvents_bool;
    uint64_t timerOffset;

    DF_DataTransfer *clipboard;

    bool dndBuild;
    DF_DataDropNode *dndRoot;
    DF_DataDropNode *dndCur;
    bool dataDrop;
    bool dataDragging;
    int32_t dropX, dropY;

#    ifdef DF_X11
    const char *className;
    Display *display;
    XContext context;
    Window helperWindow;
    XErrorEvent *x11Error;
    int32_t xrandrEventBase;
    XIM im;
    Window x11Source;
    long x11Version;
    int32_t x11Format;
    DF_DataTransferType x11TransferType;
    Atom _NET_WORKAREA, _NET_CURRENT_DESKTOP, _NET_WM_STATE_MAXIMIZED_VERT, _NET_WM_STATE_MAXIMIZED_HORZ, _NET_WM_BYPASS_COMPOSITOR, _NET_WM_STATE,
        _MOTIF_WM_HINTS, WM_DELETE_WINDOW, _NET_WM_SYNC_REQUEST_COUNTER, _NET_WM_SYNC_REQUEST, ATOM_PAIR, MULTIPLE, TARGETS, SAVE_TARGETS, UTF8_STRING,
        XdndAware, XdndTypeList, XdndSelection, XdndEnter, XdndPosition, XdndStatus, XdndLeave, XdndDrop, XdndFinished, XdndActionCopy, WM_PROTOCOLS, WM_STATE,
        _NET_WM_STATE_FULLSCREEN, _NET_WM_STATE_ABOVE, NET_WM_WINDOW_OPACITY, _NET_WM_NAME, _NET_WM_ICON, XSEL_DATA, CLIPBOARD, CLIPBOARD_MANAGER, XtextUriList,
        XtextPlain;
#    endif
#    ifdef DF_WINDOWS
    HINSTANCE instance;
    WNDCLASSW wndClass;
    HWND helperWindow;
    wchar_t wideClassName[256];
#    endif
    df_monitors monitors;

#    ifdef DF_UNIX
    int eventWait_forceStop[3];
    DF_DataTransfer *unixClipboard;
#    endif

#    ifdef DF_MACOS
    void *NSApp;
    int64_t flash;
    void *customViewClasses[2]; /* NSView and NSOpenGLView  */
    void *customNSAppDelegateClass;
    void *customWindowDelegateClass;
    void *customWindowClass;
    void *customNSAppDelegate;
    void *tisBundle;
#    endif

#    ifdef DF_OPENGL
    void *nativeGL_handle;
    df_proc (*glGetProcAddress)(const char *);
#    endif
    bool rawMouse; /* global raw mouse toggle */

    DF_KEY_STATE mouseButtons[DF_MOUSE_FINAL];
    DF_KEY_STATE keyboard[DF_KEY_FINAL];
    float scrollX, scrollY;
    float vectorX, vectorY;
};
#endif /* DF_PLATFORM_NATIVE_H */

#ifndef DF_NO_MATH
#    include <math.h>
#endif

#if defined(DF_MACOS) || defined(DF_UNIX)
#    include <dlfcn.h>
#endif

/* global private API */

/* for C++ / C89 */
static DF_Window *df_create_window_platform(const char *name, DF_WindowFlags flags, DF_Window *win);
static void df_os_window_close_platform(DF_Window *win);
static void df_os_window_show_platform(DF_Window *win);
static void df_os_window_move_platform(DF_Window *win, int32_t x, int32_t y);
static void df_os_window_resize_platform(DF_Window *win, int32_t w, int32_t h);
static void df_os_window_set_flags_internal(DF_Window *win, DF_WindowFlags flags, DF_WindowFlags cmpFlags);

void DF_INIT_KEYCODES(void);
void DF_INIT_KEYCODES_PLATFORM(void);
static void df_reset_prev_state(void);
static void df_reset_key(void);
void DF_KEY_UPDATE_KEY_MODS_EX(DF_Window *win, bool capital, bool numlock, bool control, bool alt, bool shift, bool super, bool scroll);
void DF_KEY_UPDATE_KEY_MODS(DF_Window *win, bool capital, bool numlock, bool scroll);
void DF_KEY_UPDATE_KEY_MOD(DF_Window *win, DF_Keymod mod, bool value);

bool df_load_gl(void);
void df_unload_gl(void);

static void df_monitors_refresh(void);
static DF_MonitorNode *df_monitors_add(const DF_Monitor *mon);
static void df_monitors_remove(DF_MonitorNode *node, DF_MonitorNode *prev);
static void df_monitor_node_free(DF_MonitorNode *node);

void DF_WINDOW_MAXIMIZED_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h);
void DF_WINDOW_MINIMIZED_CALLBACK(DF_Window *win);
void DF_WINDOW_RESTORED_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h);
void DF_WINDOW_MOVED_CALLBACK(DF_Window *win, int32_t x, int32_t y);
void DF_WINDOW_RESIZED_CALLBACK(DF_Window *win, int32_t w, int32_t h);
void DF_WINDOW_CLOSE_CALLBACK(DF_Window *win);
void DF_MOUSE_ICON_MOTION_CALLBACK(DF_Window *win, int32_t x, int32_t y);
static void df_raw_motion_callback(DF_Window *win, float x, float y);
void DF_WINDOW_REFRESH_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h);
void DF_WINDOW_FOCUS_CALLBACK(DF_Window *win, bool inFocus);
void DF_MOUSE_ICON_NOTIFY_CALLBACK(DF_Window *win, int32_t x, int32_t y, bool status);
static void df_data_drop_callback(DF_Window *win, const char *data, size_t length, DF_DataTransferType dataType);
static void df_data_drag_callback(DF_Window *win, DF_DataTransferType dataType, DF_DndActionType action, int32_t x, int32_t y);
void DF_KEY_CHAR_CALLBACK(DF_Window *win, uint32_t codepoint);
void DF_KEY_CALLBACK(DF_Window *win, DF_Key key, DF_Keymod mod, bool repeat, bool press);
void DF_MOUSE_ICON_BUTTON_CALLBACK(DF_Window *win, DF_MouseButton button, bool press);
void DF_MOUSE_ICON_SCROLL_CALLBACK(DF_Window *win, float x, float y);
static void df_scale_updated_callback(DF_Window *win, float scaleX, float scaleY) __attribute__((unused));
static void df_monitor_callback(DF_Window *win, const DF_Monitor *monitor, bool connected);

static void df_set_bit(uint32_t *var, uint32_t mask, bool set);
static void df_split_bpp(uint32_t bpp, DF_MonitorMode *mode);

static void df_copy_image_data64(uint8_t *dest_data, int32_t w, int32_t h, DF_Format dest_format, uint8_t *src_data, DF_Format src_format, bool is64bit,
                                 df_convert_image_data_func func);

#if defined(DF_OPENGL)
typedef struct df_attrib_stack {
    int32_t *attribs;
    size_t count;
    size_t max;
} df_attrib_stack;

static void df_attrib_stack_init(df_attrib_stack *stack, int32_t *attribs, size_t max);
static void df_attrib_stack_push_attrib(df_attrib_stack *stack, int32_t attrib);
static void df_attrib_stack_push_attribs(df_attrib_stack *stack, int32_t attrib1, int32_t attrib2);

static bool df_extension_supported_str(const char *extensions, const char *ext, size_t len);
#endif

#ifndef DF_OPENGL
bool df_load_gl(void) {
    return false;
}

void df_unload_gl(void) {}
#endif

#ifdef DF_X11
bool DF_XCreateWindow(XVisualInfo visual, const char *name, DF_WindowFlags flags, DF_Window *win);
char *DF_XGetWindowName(Window window);
#endif
#ifdef DF_MACOS
static void df_osx_init_view(DF_Window *win, void *view);

#    ifdef DF_OPENGL
void df_copy_context_osx_open_gl(DF_GlContext *ctx, DF_GlContext *newCtx);
#    endif
#endif
/* end of global private API defs */

static DF_Info *df_plat = NULL;

void df_set_info(DF_Info *info) {
    df_plat = info;
}

DF_Info *df_get_info(void) {
    return df_plat;
}

const DF_DataTransfer *df_read_clipboard(DF_DataTransferType requestedType) {
    DF_DataTransfer data_check;
    bool ret = df_read_clipboard_ptr(requestedType, NULL, 0, &data_check);
    if (ret == false || data_check.length == 0)
        return df_plat->clipboard;

    uint8_t *cont_data = (uint8_t *)DF_ALLOC(sizeof(DF_DataTransfer) + (size_t)data_check.length);
    DF_ASSERT(cont_data != NULL);

    DF_DataTransfer *data = (DF_DataTransfer *)(void *)cont_data;
    ret = df_read_clipboard_ptr(requestedType, (uint8_t *)&cont_data[sizeof(DF_DataTransfer) - 1], data_check.length, data);

    if (ret == false || data->length == 0) {
        DF_FREE(cont_data);
        data = NULL;
    } else if (df_plat->clipboard) {
        DF_FREE(df_plat->clipboard);
    }

    df_plat->clipboard = data;

    return df_plat->clipboard;
}

const DF_DataTransfer *df_read_clipboard_string(void) {
    return df_read_clipboard(DF_DATA_TEXT);
}

bool df_read_clipboard_string_ptr(uint8_t *buffer, size_t capacity, DF_DataTransfer *data) {
    return df_read_clipboard_ptr(DF_DATA_TEXT, buffer, capacity, data);
}

/* generic DF defines */
void DF_INIT_KEYCODES(void) {
    DF_MEMZERO(df_plat->keycodes, sizeof(df_plat->keycodes));
    DF_INIT_KEYCODES_PLATFORM();
    size_t i, y;
    for (i = DF_KEY_SPACE; i < DF_KEY_COUNT; i++) {
        for (y = 0; y < (sizeof(df_plat->keycodes) / sizeof(DF_Key)); y++) {
            if (df_plat->keycodes[y] == i) {
                df_plat->apiKeycodes[i] = (uint32_t)y;
                break;
            }
        }
    }

    df_reset_key();
}

static DF_Key df_key_from_native(uint32_t keycode) {
    /* make sure the key isn't out of bounds */
    if (keycode > (sizeof(df_plat->keycodes) / sizeof(DF_Key)))
        return 0;

    return df_plat->keycodes[keycode];
}

static void df_reset_key(void) {
    DF_MEMZERO(df_plat->keyboard, sizeof(df_plat->keyboard));
}

/*
        this is the end of keycode data
*/

df_generic_func df_set_event_callback(DF_EventType type, df_generic_func func) {
    DF_ASSERT(type > DF_EVENT_NONE && type < DF_EVENT_COUNT);
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

    df_generic_func old = df_plat->callbacks[type];
    df_plat->callbacks[type] = func;

    return old;
}

void df_event_queue_push_and_call(const DF_Event *event) {
    DF_ASSERT(event->type > DF_EVENT_NONE && event->type < DF_EVENT_COUNT);
    if (df_plat->callbacks[event->type])
        (df_plat->callbacks[event->type])(event);
    df_event_queue_push(event);
}

void DF_WINDOW_MAXIMIZED_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h) {
    win->internal.flags |= DF_WINDOW_MAXIMIZE;
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;

    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MAXIMIZED_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_WINDOW_MAXIMIZED;
    event.update.x = x;
    event.update.y = y;
    event.update.w = w;
    event.update.h = h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_MINIMIZED_CALLBACK(DF_Window *win) {
    win->internal.flags |= DF_WINDOW_MINIMIZE;

    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MINIMIZED_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_WINDOW_MINIMIZED;
    event.update.x = win->x;
    event.update.y = win->y;
    event.update.w = win->w;
    event.update.h = win->h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_RESTORED_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h) {
    win->internal.flags &= ~(uint32_t)DF_WINDOW_MINIMIZE;
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;

    if (df_os_window_is_maximized(win) == false)
        win->internal.flags &= ~(uint32_t)DF_WINDOW_MAXIMIZE;

    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_RESTORED_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_WINDOW_RESTORED;
    event.update.x = x;
    event.update.y = y;
    event.update.w = w;
    event.update.h = h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_MOVED_CALLBACK(DF_Window *win, int32_t x, int32_t y) {
    win->x = x;
    win->y = y;
    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MOVED_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_WINDOW_MOVED;
    event.update.x = x;
    event.update.y = y;
    event.update.w = win->w;
    event.update.h = win->h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_RESIZED_CALLBACK(DF_Window *win, int32_t w, int32_t h) {
    win->w = w;
    win->h = h;

    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_RESIZED_FLAG))
        return;
    DF_Event event;
    event.type = DF_EVENT_WINDOW_RESIZED;
    event.update.x = win->x;
    event.update.y = win->y;
    event.update.w = w;
    event.update.h = h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_CLOSE_CALLBACK(DF_Window *win) {
    win->internal.shouldClose = true;

    DF_Event event;
    event.type = DF_EVENT_WINDOW_CLOSE;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_MOTION_CALLBACK(DF_Window *win, int32_t x, int32_t y) {
    win->internal.lastMouseX = x;
    win->internal.lastMouseY = y;

    if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_MOTION_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_MOUSE_MOTION;
    event.mouse.x = x;
    event.mouse.y = y;
    event.mouse.inWindow = win->internal.mouseInside;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

static void df_raw_motion_callback(DF_Window *win, float x, float y) {
    df_plat->vectorX = x;
    df_plat->vectorY = y;
    if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_RAW_MOTION_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_MOUSE_RAW_MOTION;
    event.delta.x = x;
    event.delta.y = y;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_REFRESH_CALLBACK(DF_Window *win, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_REFRESH_FLAG))
        return;
    DF_Event event;
    event.type = DF_EVENT_WINDOW_REFRESH;
    event.update.x = x;
    event.update.y = y;
    event.update.w = w;
    event.update.h = h;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_WINDOW_FOCUS_CALLBACK(DF_Window *win, bool inFocus) {
    win->internal.inFocus = inFocus;

    DF_Event event;
    event.common.win = win;
    event.focus.state = inFocus;

    if (inFocus == true) {
        event.type = DF_EVENT_WINDOW_FOCUS_IN;
    } else if (inFocus == false) {
        size_t key;
        for (key = DF_KEY_SPACE; key < DF_KEY_COUNT; key++) {
            if (df_is_key_down((uint8_t)key) == false)
                continue;

            df_plat->keyboard[key].current = false;
            if ((win->internal.enabledEvents & DF_BIT(DF_EVENT_KEY_RELEASED))) {
                DF_KEY_CALLBACK(win, (uint8_t)key, win->internal.mod, false, false);
            }
        }

        df_reset_key();
        event.type = DF_EVENT_WINDOW_FOCUS_OUT;
    }

    event.common.win = win;

    df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_NOTIFY_CALLBACK(DF_Window *win, int32_t x, int32_t y, bool status) {
    win->internal.mouseInside = status;
    win->internal.lastMouseX = x;
    win->internal.lastMouseY = y;

    DF_Event event;
    event.common.win = win;
    event.mouse.x = x;
    event.mouse.y = y;
    event.mouse.inWindow = win->internal.mouseInside;

    if (status) {
        if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_ENTER_FLAG))
            return;
        event.type = DF_EVENT_MOUSE_ENTER;
    } else {
        if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_LEAVE_FLAG))
            return;
        event.type = DF_EVENT_MOUSE_LEAVE;
    }

    df_event_queue_push_and_call(&event);
}

static void df_data_drop_callback(DF_Window *win, const char *data, size_t length, DF_DataTransferType dataType) {
    if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG) || !(win->internal.flags & DF_WINDOW_ALLOW_DND))
        return;

    df_plat->dataDrop = true;

    DF_DataDropNode node;
    DF_MEMZERO(&node, sizeof(node));
    node.data = data;
    node.length = length;
    node.type = dataType;
    node.next = NULL;

    DF_Event event;
    event.type = DF_EVENT_DATA_DROP;
    event.drop.value = &node;
    event.drop.win = win;

    if (df_plat->callbacks[event.type])
        (df_plat->callbacks[event.type])(&event);

    if (df_plat->queueEvents == true || df_plat->dndBuild) {
        if (df_plat->dndRoot == NULL) {
            df_plat->dndRoot = (DF_DataDropNode *)DF_ALLOC(sizeof(DF_DataDropNode));
            df_plat->dndCur = df_plat->dndRoot;
        } else if (df_plat->dndCur) {
            df_plat->dndCur->next = (DF_DataDropNode *)DF_ALLOC(sizeof(DF_DataDropNode));
            df_plat->dndCur = df_plat->dndCur->next;
        } else {
            DF_ASSERT(0);
        }

        char *dataCopy = (char *)DF_ALLOC(length);
        DF_MEMCPY(dataCopy, data, length);
        node.data = dataCopy;

        DF_MEMCPY(df_plat->dndCur, &node, sizeof(node));

        event.drop.value = df_plat->dndCur;
        df_event_queue_push(&event);
    }
}

static void df_data_drag_callback(DF_Window *win, DF_DataTransferType dataType, DF_DndActionType action, int32_t x, int32_t y) {
    if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG) || !(win->internal.flags & DF_WINDOW_ALLOW_DND))
        return;

    df_plat->dataDragging = true;
    df_plat->dropX = x;
    df_plat->dropY = y;

    DF_Event event;
    event.type = DF_EVENT_DATA_DRAG;
    event.drag.x = x;
    event.drag.y = y;
    event.drag.action = action;
    event.drag.dataType = dataType;
    event.common.win = win;

    df_event_queue_push_and_call(&event);
}

void DF_KEY_CHAR_CALLBACK(DF_Window *win, uint32_t codepoint) {
    if (!(win->internal.enabledEvents & DF_EVENT_KEY_CHAR_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_KEY_CHAR;
    event.keyChar.value = codepoint;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_KEY_CALLBACK(DF_Window *win, DF_Key key, DF_Keymod mod, bool repeat, bool state) {
    DF_Event event;

    if (state) {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG))
            return;
        event.type = DF_EVENT_KEY_PRESSED;
    } else {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG))
            return;
        event.type = DF_EVENT_KEY_RELEASED;
    }

    df_plat->keyboard[key].prev = df_plat->keyboard[key].current;
    df_plat->keyboard[key].current = state;

    event.key.value = key;
    event.key.repeat = repeat;
    event.key.mod = mod;
    event.key.state = state;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_BUTTON_CALLBACK(DF_Window *win, DF_MouseButton button, bool press) {
    DF_Event event;

    if (press) {
        if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG))
            return;
        event.type = DF_EVENT_MOUSE_BUTTON_PRESSED;
    } else {
        if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG))
            return;
        event.type = DF_EVENT_MOUSE_BUTTON_RELEASED;
    }

    df_plat->mouseButtons[button].prev = df_plat->mouseButtons[button].current;
    df_plat->mouseButtons[button].current = press;

    event.button.value = button;
    event.button.state = press;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_SCROLL_CALLBACK(DF_Window *win, float x, float y) {
    if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_SCROLL_FLAG))
        return;
    df_plat->scrollX = x;
    df_plat->scrollY = y;

    DF_Event event;
    event.type = DF_EVENT_MOUSE_SCROLL;
    event.delta.x = x;
    event.delta.y = y;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

static void df_scale_updated_callback(DF_Window *win, float scaleX, float scaleY) {
    if (!(win->internal.enabledEvents & DF_EVENT_SCALE_UPDATED_FLAG))
        return;

    DF_Event event;
    event.type = DF_EVENT_SCALE_UPDATED;
    event.scale.x = scaleX;
    event.scale.y = scaleY;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

static void df_monitor_callback(DF_Window *win, const DF_Monitor *monitor, bool connected) {
    if (win) {
        if (connected && !(win->internal.enabledEvents & DF_EVENT_MONITOR_CONNECTED_FLAG))
            return;
        if (!connected && !(win->internal.enabledEvents & DF_EVENT_MONITOR_DISCONNECTED_FLAG))
            return;
    }

    DF_Event event;
    event.type = (connected) ? (DF_EventType)(DF_EVENT_MONITOR_CONNECTED) : (DF_EventType)(DF_EVENT_MONITOR_DISCONNECTED);
    event.monitor.monitor = monitor;
    event.monitor.state = connected;
    event.common.win = win;
    df_event_queue_push_and_call(&event);
}

#ifdef DF_DEBUG
#    include <stdio.h>
#endif

void df_debug_callback(DF_DebugType type, DF_ErrorCode code, const char *msg) {
    DF_DebugInfo info;
    info.type = type;
    info.code = code;
    info.msg = msg;

    if (df_plat && df_plat->debugCallbackSrc)
        df_plat->debugCallbackSrc(&info);

#ifdef DF_DEBUG
    switch (type) {
    case DF_DEBUG_INFO:
        DF_PRINTF("DF INFO (%i %i): %s", type, code, msg);
        break;
    case DF_DEBUG_ERROR:
        DF_PRINTF("DF DEBUG (%i %i): %s", type, code, msg);
        break;
    case DF_DEBUG_WARNING:
        DF_PRINTF("DF WARNING (%i %i): %s", type, code, msg);
        break;
    default:
        break;
    }

    DF_PRINTF("\n");
#endif
}

static void df_os_window_check_mode(DF_Window *win);

/*
no more event call back defines
*/

bool df_os_window_get_size(DF_Window *win, int32_t *w, int32_t *h) {
    DF_ASSERT(win);
    if (w)
        *w = win->w;
    if (h)
        *h = win->h;
    return true;
}

uint32_t df_os_window_get_flags(DF_Window *win) {
    DF_ASSERT(win);
    return win->internal.flags;
}

void df_os_window_set_enabled_events(DF_Window *win, DF_EventFlag events) {
    DF_ASSERT(win);
    win->internal.enabledEvents = events;
}

bool df_os_window_allows_dnd(DF_Window *win) {
    return (win->internal.flags & DF_WINDOW_ALLOW_DND) != 0;
}

#ifndef DF_WINDOWS
void df_os_window_set_dnd(DF_Window *win, bool allow) {
    df_set_bit(&win->internal.flags, DF_WINDOW_ALLOW_DND, allow);
}
#endif

bool df_os_window_is_data_dragging(DF_Window *win) {
    DF_UNUSED(win);
    return df_os_window_get_data_drag(win, (int32_t *)NULL, (int32_t *)NULL);
}

bool df_os_window_did_data_drop(DF_Window *win) {
    DF_UNUSED(win);
    return df_os_window_get_data_drop(win) != NULL;
}

bool df_os_window_get_data_drag(DF_Window *win, int32_t *x, int32_t *y) {
    DF_UNUSED(win);
    if (df_plat->dataDragging == false)
        return false;
    if (x)
        *x = df_plat->dropX;
    if (y)
        *y = df_plat->dropY;
    return true;
}

DF_DataDropNode *df_os_window_get_data_drop(DF_Window *win) {
    DF_UNUSED(win);
    if (df_plat->dataDrop == false)
        return NULL;
    return df_plat->dndRoot;
}

void df_set_build_dnd(bool state) {
    df_plat->dndBuild = state;
}

bool df_os_window_get_size_in_pixels(DF_Window *win, int32_t *w, int32_t *h) {
    DF_Monitor *mon = df_os_window_get_monitor(win);
    if (mon == NULL)
        return false;

    if (w)
        *w = (int32_t)((float)win->w * mon->pixelRatio);
    if (h)
        *h = (int32_t)((float)win->h * mon->pixelRatio);

    return true;
}

#if defined(DF_USE_XDL) && defined(DF_X11)
#    define XDL_IMPLEMENTATION
#    include "XDL.h"
#endif

int32_t df_init(const char *className, DF_InitFlags flags) {
    static DF_Info df_plat_global;
    return DF_INIT_PTR(className, flags, &df_plat_global);
}

void df_deinit(void) {
    df_deinit_ptr(df_plat);
}

int32_t DF_INIT_PLATFORM(const char *className, DF_InitFlags flags);
static void df_deinit_platform(void);

int32_t DF_INIT_PTR(const char *className, DF_InitFlags flags, DF_Info *info) {
    if (info == df_plat || info == NULL)
        return 1;

    className = className ? className : "DF";

    df_set_info(info);
    DF_MEMZERO(df_plat, sizeof(DF_Info));

#if (DF_PREALLOCATED_MONITORS)
    df_plat->monitors.freeList.head = &df_plat->monitors.data[0];
    df_plat->monitors.freeList.cur = df_plat->monitors.freeList.head;

    for (size_t i = 1; i < DF_PREALLOCATED_MONITORS; i++) {
        DF_MonitorNode *newNode = &df_plat->monitors.data[i];
        df_plat->monitors.freeList.cur->next = newNode;
        df_plat->monitors.freeList.cur = df_plat->monitors.freeList.cur->next;
    }
#endif

    DF_INIT_KEYCODES();
    int32_t out = DF_INIT_PLATFORM(className, flags);
    if (out != 0) {
        df_debug_callback(DF_DEBUG_ERROR, DF_INFO_GLOBAL, "failed to initialize global context");
        df_deinit_platform();
        DF_MEMZERO(df_plat, sizeof(DF_Info));
        df_set_info(NULL);
        return out;
    }

    df_poll_monitors();

    if (flags & DF_INIT_OPEN_GL) {
        if (df_load_gl() == false) {
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_FAILED_FUNC_LOAD, "Failed to load the OpenGL library");
            return -1;
        }
    }

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_GLOBAL, "global context initialized");

    return out;
}

void df_deinit_ptr(DF_Info *info) {
    if (info == NULL)
        return;

    df_set_info(info);

    df_free_monitors();

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_GLOBAL, "global context deinitialized");
    df_deinit_platform();

    df_unload_gl();

    df_plat->root = NULL;
    df_set_info(NULL);
}

DF_Window *df_os_window_create(const char *name, int32_t x, int32_t y, int32_t w, int32_t h, DF_WindowFlags flags) {
    DF_Window *win = (DF_Window *)DF_ALLOC(sizeof(DF_Window));
    DF_ASSERT(win != NULL);
    DF_Window *ret = df_create_window_ptr(name, x, y, w, h, flags, win);
    if (ret == NULL)
        DF_FREE(win);
    return ret;
}

void df_os_window_close(DF_Window *win) {
    DF_ASSERT(win != NULL);
    df_os_window_close_ptr(win);
    DF_FREE(win);
}

DF_Window *df_create_window_ptr(const char *name, int32_t x, int32_t y, int32_t w, int32_t h, DF_WindowFlags flags, DF_Window *win) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    DF_ASSERT(win != NULL);
    if (name == NULL)
        name = "\0";

#ifndef DF_OPENGL
    if ((flags & DF_WINDOW_OPEN_GL)) {
        df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "cannot create an OpenGL context if DF is not compiled with OpenGL support via DF_OPENGL");
        flags &= (DF_WindowFlags)~DF_WINDOW_OPEN_GL;
    }
#endif
    DF_MEMZERO(win, sizeof(DF_Window));

    /* set and init the new window's data */
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;
    win->internal.flags = flags;
    /* default chrome: everything on; DF_WINDOW_NO_BORDER means no
       decorations at all (the taskbar button is kept, matching the
       historical borderless behavior) */
    win->internal.chrome = (flags & DF_WINDOW_NO_BORDER) ? (DF_Chrome)DF_CHROME_TASKBAR : (DF_Chrome)DF_CHROME_ALL;
    win->internal.enabledEvents = df_all_event_flags;

    DF_Window *ret = df_create_window_platform(name, win->internal.flags, win);
    if (ret == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "failed to create a window");
        return NULL;
    }

    if (df_plat->root == NULL)
        df_plat->root = win;

#ifdef DF_OPENGL
    win->src.gfxType = 0;
    if (flags & DF_WINDOW_OPEN_GL) {
        DF_GlContext *context = df_create_context_open_gl(df_get_global_hints_open_gl());
        if (context)
            df_os_window_set_context_open_gl(win, context);
    }
#endif

    df_os_window_set_flags_internal(win, flags, 0);

    df_os_window_set_name(win, name);
    df_os_window_show(win);

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_WINDOW, "a new window was created");

    return ret;
}

void df_os_window_close_ptr(DF_Window *win) {
    DF_ASSERT(win != NULL);

#ifdef DF_OPENGL
    if ((win->src.gfxType & df_gfx_native_open_gl) && win->src.ctx.native) {
        DF_GlContext *ctx = win->src.ctx.native;
        df_os_window_set_context_open_gl(win, NULL);
        df_delete_context_open_gl(ctx);
    }
#endif

    df_os_window_close_platform(win);

    if (df_plat->root == win)
        df_plat->root = NULL;

    if (df_plat->clipboard != NULL)
        DF_FREE(df_plat->clipboard);
    df_plat->clipboard = NULL;

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_WINDOW, "a window was freed");
}

void df_event_queue_flush(void) {
    df_plat->eventLen = 0;
}

void df_event_queue_push(const DF_Event *event) {
    if (df_plat->queueEvents == false)
        return;
    DF_ASSERT(df_plat->eventLen >= 0);

    if (df_plat->eventLen >= df_max_events) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EVENT_QUEUE, "Event queue limit 'df_max_events' has been reached automatically flushing queue.");
        df_event_queue_flush();
        return;
    }

    int32_t eventTop = (df_plat->eventBottom + df_plat->eventLen) % df_max_events;
    df_plat->eventLen += 1;
    df_plat->events[eventTop] = *event;
}

DF_Event *df_event_queue_pop(void) {
    DF_ASSERT(df_plat->eventLen >= 0 && df_plat->eventLen <= df_max_events);
    DF_Event *ev;

    if (df_plat->eventLen == 0) {
        return NULL;
    }

    ev = &df_plat->events[df_plat->eventBottom];
    df_plat->eventLen -= 1;
    df_plat->eventBottom = (df_plat->eventBottom + 1) % df_max_events;

    return ev;
}

static void df_reset_prev_state(void) {
    size_t i; /*!< reset each previous state  */
    for (i = DF_KEY_SPACE; i < DF_KEY_COUNT; i++)
        df_plat->keyboard[i].prev = df_plat->keyboard[i].current;
    for (i = 0; i < DF_MOUSE_FINAL; i++)
        df_plat->mouseButtons[i].prev = df_plat->mouseButtons[i].current;
    df_plat->scrollX = 0.0f;
    df_plat->scrollY = 0.0f;
    df_plat->vectorX = (float)0.0f;
    df_plat->vectorY = (float)0.0f;
    df_plat->dataDrop = false;
    df_plat->dataDragging = false;

    for (DF_DataDropNode *node = df_plat->dndRoot; node;) {
        DF_DataDropNode *next = node->next;
        DF_FREE(node);
        node = next;
    }
    df_plat->dndRoot = NULL;
    df_plat->dndCur = NULL;
}

bool df_is_key_down(DF_Key key) {
    DF_ASSERT(df_plat != NULL);
    return df_plat->keyboard[key].current;
}

bool df_is_mouse_down(DF_MouseButton button) {
    DF_ASSERT(df_plat != NULL);
    return df_plat->mouseButtons[button].current;
}

bool df_os_window_check_event(DF_Window *win, DF_Event *event) {
    if (df_plat->eventLen == 0 && df_plat->polledEvents == false) {
        df_plat->queueEvents = true;
        df_poll_events();
        df_plat->polledEvents = true;
    }

    if (df_os_window_check_queued_event(win, event) == false) {
        df_plat->polledEvents = false;
        return false;
    }

    return true;
}

bool df_os_window_check_queued_event(DF_Window *win, DF_Event *event) {
    DF_Event *ev;
    DF_ASSERT(win != NULL);
    df_plat->queueEvents = true;
    /* check queued events */
    ev = df_os_window_event_queue_pop(win);
    if (ev == NULL)
        return false;

    *event = *ev;
    return true;
}

DF_Event *df_os_window_event_queue_pop(DF_Window *win) {
    DF_Event *ev = df_event_queue_pop();
    if (ev == NULL)
        return ev;

    for (int32_t i = 1; i < df_plat->eventLen && ev->common.win != win && ev->common.win != NULL; i++) {
        df_event_queue_push(ev);
        ev = df_event_queue_pop();
    }

    if (ev->common.win != win && ev->common.win != NULL) {
        df_event_queue_push(ev);
        return NULL;
    }

    return ev;
}

static void df_os_window_check_mode(DF_Window *win) {
    if (df_os_window_is_minimized(win) && (win->internal.enabledEvents & DF_EVENT_WINDOW_MINIMIZED_FLAG)) {
        DF_WINDOW_MINIMIZED_CALLBACK(win);
    } else if (df_os_window_is_maximized(win) && (win->internal.enabledEvents & DF_EVENT_WINDOW_MAXIMIZED_FLAG)) {
        DF_WINDOW_MAXIMIZED_CALLBACK(win, win->x, win->y, win->w, win->h);
    } else if ((((win->internal.flags & DF_WINDOW_MINIMIZE) && !df_os_window_is_maximized(win)) ||
                (win->internal.flags & DF_WINDOW_MAXIMIZE && !df_os_window_is_maximized(win))) &&
               (win->internal.enabledEvents & DF_EVENT_WINDOW_RESTORED_FLAG)) {
        DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);
    }
}

static void df_os_window_set_flags_internal(DF_Window *win, DF_WindowFlags flags, DF_WindowFlags cmpFlags) {
    if (flags & DF_WINDOW_NO_BORDER)
        df_os_window_set_border(win, 0);
    else if (cmpFlags & DF_WINDOW_NO_BORDER)
        df_os_window_set_border(win, 1);

    if (flags & DF_WINDOW_NO_RESIZE) {
        df_os_window_set_max_size(win, win->w, win->h);
        df_os_window_set_min_size(win, win->w, win->h);
    } else if (cmpFlags & DF_WINDOW_NO_RESIZE) {
        df_os_window_set_max_size(win, 0, 0);
        df_os_window_set_min_size(win, 0, 0);
    }

    win->internal.flags = flags;

    /* a resize-lock change alters the effective chrome: the sizing
       frame and maximize button are masked off while locked */
    if ((flags ^ cmpFlags) & DF_WINDOW_NO_RESIZE)
        df_os_window_update_chrome(win);
}

void df_os_window_set_flags(DF_Window *win, DF_WindowFlags flags) {
    df_os_window_set_flags_internal(win, flags, win->internal.flags);
}

void df_os_window_set_chrome(DF_Window *win, DF_Chrome mask) {
    DF_ASSERT(win != NULL);
    win->internal.chrome = mask;
    /* keep the legacy borderless flag in sync: it means "no
       decorations at all" (the taskbar button doesn't count) */
    df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, ((mask & DF_CHROME_DECOR) == 0) ? true : false);
    df_os_window_update_chrome(win);
}

#ifndef DF_X11
#endif

#ifndef DF_WINDOWS
#endif

#ifndef DF_MACOS
void df_os_window_set_layer_osx(DF_Window *win, void *layer) {
    DF_UNUSED(win);
    DF_UNUSED(layer);
}

void *df_get_layer_osx(void) {
    return NULL;
}
#endif

static void df_set_bit(uint32_t *var, uint32_t mask, bool set) {
    if (set)
        *var |= mask;
    else
        *var &= ~mask;
}

static void df_split_bpp(uint32_t bpp, DF_MonitorMode *mode) {
    if (bpp == 32)
        bpp = 24;
    mode->red = mode->green = mode->blue = (uint8_t)(bpp / 3);

    uint32_t delta = bpp - (mode->red * 3); /* handle leftovers */
    if (delta >= 1)
        mode->green = mode->green + 1;
    if (delta == 2)
        mode->red = mode->red + 1;
}

bool df_monitor_mode_compare(DF_MonitorMode *mon, DF_MonitorMode *mon2, DF_ModeRequest request) {
    DF_ASSERT(mon);
    DF_ASSERT(mon2);

    return (((mon->w == mon2->w && mon->h == mon2->h) || !(request & DF_MONITOR_SCALE)) &&
            ((mon->refreshRate == mon2->refreshRate) || !(request & DF_MONITOR_REFRESH)) &&
            ((mon->red == mon2->red && mon->green == mon2->green && mon->blue == mon2->blue) || !(request & DF_MONITOR_RGB)));
}

DF_Surface *df_create_surface(uint8_t *data, int32_t w, int32_t h, DF_Format format) {
    DF_Surface *surface = (DF_Surface *)DF_ALLOC(sizeof(DF_Surface));
    DF_MEMZERO(surface, sizeof(DF_Surface));
    df_create_surface_ptr(data, w, h, format, surface);
    return surface;
}

void df_surface_free(DF_Surface *surface) {
    df_surface_free_ptr(surface);
    DF_FREE(surface);
}

DF_Surface *df_os_window_create_surface(DF_Window *win, uint8_t *data, int32_t w, int32_t h, DF_Format format) {
    DF_Surface *surface = (DF_Surface *)DF_ALLOC(sizeof(DF_Surface));
    DF_MEMZERO(surface, sizeof(DF_Surface));
    df_os_window_create_surface_ptr(win, data, w, h, format, surface);
    return surface;
}

#ifndef DF_X11
bool df_os_window_create_surface_ptr(DF_Window *win, uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface) {
    DF_UNUSED(win);
    return df_create_surface_ptr(data, w, h, format, surface);
}
#endif

const DF_ColorLayout df_layouts[DF_FORMAT_COUNT] = {
    {0, 1, 2, 3, 3}, /* DF_FORMAT_RGB8 */
    {2, 1, 0, 3, 3}, /* DF_FORMAT_BGR8 */
    {0, 1, 2, 3, 4}, /* DF_FORMAT_RGBA8 */
    {1, 2, 3, 0, 4}, /* DF_FORMAT_ARGB8 */
    {2, 1, 0, 3, 4}, /* DF_FORMAT_BGRA8 */
    {3, 2, 1, 0, 4}, /* DF_FORMAT_ABGR8 */
};

void df_copy_image_data(uint8_t *dest_data, int32_t w, int32_t h, DF_Format dest_format, uint8_t *src_data, DF_Format src_format,
                        df_convert_image_data_func func) {
    df_copy_image_data64(dest_data, w, h, dest_format, src_data, src_format, false, func);
}

static void df_convert_image_data64(uint8_t *dest_data, uint8_t *src_data, const DF_ColorLayout *srcLayout, const DF_ColorLayout *destLayout, size_t count,
                                    bool is64bit);

static void df_convert_image_data64(uint8_t *dest_data, uint8_t *src_data, const DF_ColorLayout *srcLayout, const DF_ColorLayout *destLayout, size_t count,
                                    bool is64bit) {
    uint32_t i, i2 = 0;
    uint8_t rgba[4] = {0};

    for (i = 0; i < count; i++) {
        const uint8_t *src_px = &src_data[i * srcLayout->channels];
        uint8_t *dst_px = &dest_data[i2 * destLayout->channels];
        rgba[0] = src_px[srcLayout->r];
        rgba[1] = src_px[srcLayout->g];
        rgba[2] = src_px[srcLayout->b];
        rgba[3] = (srcLayout->channels == 4) ? src_px[srcLayout->a] : 255;

        dst_px[destLayout->r] = rgba[0];
        dst_px[destLayout->g] = rgba[1];
        dst_px[destLayout->b] = rgba[2];
        if (destLayout->channels == 4)
            dst_px[destLayout->a] = rgba[3];

        i2 += 1 + is64bit;
    }
}

static void df_copy_image_data64(uint8_t *dest_data, int32_t dest_w, int32_t dest_h, DF_Format dest_format, uint8_t *src_data, DF_Format src_format,
                                 bool is64bit, df_convert_image_data_func func) {
    DF_ASSERT(dest_data && src_data);

    uint32_t count = (uint32_t)(dest_w * dest_h);

    if (src_format == dest_format) {
        uint32_t channels = (dest_format >= DF_FORMAT_RGBA8) ? 4 : 3;
        DF_MEMCPY(dest_data, src_data, count * channels);
        return;
    }

    const DF_ColorLayout *srcLayout = &df_layouts[src_format];
    const DF_ColorLayout *destLayout = &df_layouts[dest_format];

    if (is64bit || func == NULL) {
        df_convert_image_data64(dest_data, src_data, srcLayout, destLayout, count, is64bit);
    } else {
        func(dest_data, src_data, srcLayout, destLayout, count);
    }
}

static DF_MonitorNode *df_monitors_add(const DF_Monitor *mon) {
    DF_MonitorNode *node = NULL;

#if (DF_PREALLOCATED_MONITORS)
    node = df_plat->monitors.freeList.head;
    if (node) {
        df_plat->monitors.freeList.head = node->next;
        if (df_plat->monitors.freeList.head == NULL) {
            df_plat->monitors.freeList.cur = NULL;
        }
    } else
#elif !defined(DF_NO_ALLOCATE_MONITORS)
    {
        node = (DF_MonitorNode *)DF_ALLOC(sizeof(DF_MonitorNode));
    }
#endif

        if (node == NULL)
        return NULL;

    node->next = NULL;

    if (df_plat->monitors.list.head == NULL) {
        df_plat->monitors.list.head = node;
    } else {
        df_plat->monitors.list.cur->next = node;
    }

    df_plat->monitors.list.cur = node;

    if (mon)
        node->mon = *mon;
    node->mon.node = node;
    node->disconnected = false;

    df_plat->monitors.count += 1;
    return node;
}

static void df_monitors_remove(DF_MonitorNode *node, DF_MonitorNode *prev) {
    df_plat->monitors.count -= 1;

    df_monitor_node_free(node);

    /* remove node from the list */
    if (prev != node) {
        prev->next = node->next;
    } else { /* node is the head */
        df_plat->monitors.list.head = node->next;
    }

    node->next = NULL;

#if (DF_PREALLOCATED_MONITORS)
    /* check if the monitor was allocated in the heap or not */
    if (node >= df_plat->monitors.data && node <= &df_plat->monitors.data[DF_PREALLOCATED_MONITORS - 1]) {
        /* move node to the free list */
        if (df_plat->monitors.freeList.head == NULL) {
            df_plat->monitors.freeList.head = node;
        } else {
            df_plat->monitors.freeList.cur->next = node;
        }

        df_plat->monitors.freeList.cur = node;
    } else {
#elif !defined(DF_NO_ALLOCATE_MONITORS)
    DF_FREE(node);
#endif
    }
}

static void df_monitors_refresh(void) {
    DF_MonitorNode *prev = df_plat->monitors.list.head;
    for (DF_MonitorNode *node = df_plat->monitors.list.head; node; node = node->next) {
        if (node->disconnected == false)
            continue;

        df_monitor_callback(df_plat->root, &node->mon, false);
        df_monitors_remove(node, prev);
        prev = node;
    }
}

void df_free_monitors(void) {
    DF_MonitorNode *node = df_plat->monitors.list.head;
    while (node != NULL) {
        DF_MonitorNode *next = node->next;
        df_monitors_remove(node, node);
        node = next;
    }
}

DF_Monitor *df_get_primary_monitor(void) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    if (df_plat->monitors.primary == NULL) {
        df_plat->monitors.primary = df_plat->monitors.list.head;
    }

    return &df_plat->monitors.primary->mon;
}

void DF_KEY_UPDATE_KEY_MOD(DF_Window *win, DF_Keymod mod, bool value) {
    if (value)
        win->internal.mod |= mod;
    else
        win->internal.mod &= ~mod;
}

void DF_KEY_UPDATE_KEY_MODS_EX(DF_Window *win, bool capital, bool numlock, bool control, bool alt, bool shift, bool super, bool scroll) {
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_CAPS_LOCK, capital);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_NUM_LOCK, numlock);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_CONTROL, control);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_ALT, alt);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SHIFT, shift);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SUPER, super);
    DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SCROLL_LOCK, scroll);
}

void DF_KEY_UPDATE_KEY_MODS(DF_Window *win, bool capital, bool numlock, bool scroll) {
    DF_KEY_UPDATE_KEY_MODS_EX(win, capital, numlock, df_is_key_down(DF_KEY_CONTROL_L) || df_is_key_down(DF_KEY_CONTROL_R),
                              df_is_key_down(DF_KEY_ALT_L) || df_is_key_down(DF_KEY_ALT_R), df_is_key_down(DF_KEY_SHIFT_L) || df_is_key_down(DF_KEY_SHIFT_R),
                              df_is_key_down(DF_KEY_SUPER_L) || df_is_key_down(DF_KEY_SUPER_R), scroll);
}

static uint32_t df_decode_utf8(const char *string, size_t *starting_index);

static uint32_t df_decode_utf8(const char *string, size_t *starting_index) {
    static const uint32_t offsets[] = {0x00000000u, 0x00003080u, 0x000e2080u, 0x03c82080u, 0xfa082080u, 0x82082080u};

    uint32_t codepoint = (uint8_t)string[(*starting_index)];
    size_t count;
    for (count = 1; (string[count + (*starting_index)] & 0xc0) == 0x80; count++) {
        codepoint = (codepoint << 6) + (uint8_t)string[count + (*starting_index)];
    }

    *starting_index += count;

    DF_ASSERT(count <= 6);
    return codepoint - offsets[count - 1];
}

void df_os_window_show(DF_Window *win) {
    DF_ASSERT(win != NULL);
    df_os_window_show_platform(win);
}

void df_os_window_move(DF_Window *win, int32_t x, int32_t y) {
    DF_ASSERT(win != NULL);
    win->x = x;
    win->y = y;
    df_os_window_move_platform(win, x, y);
}

void df_os_window_resize(DF_Window *win, int32_t w, int32_t h) {
    DF_ASSERT(win != NULL);
    win->w = w;
    win->h = h;

    df_os_window_resize_platform(win, w, h);
}

/*
        graphics API specific code (end of generic code)
        starts here
*/

/*
        OpenGL defines start here   (native GL)
*/

#if defined(DF_OPENGL)

/* OpenGL */
#    define df_default_gl_hints                                                                                                                                \
        {/* Stencil         */ 0,                                                                                                                              \
         /* Samples         */ 0,                                                                                                                              \
         /* Stereo          */ false,                                                                                                                          \
         /* AuxBuffers      */ 0,                                                                                                                              \
         /* DoubleBuffer    */ true,                                                                                                                           \
         /* Red             */ 8,                                                                                                                              \
         /* Green           */ 8,                                                                                                                              \
         /* Blue            */ 8,                                                                                                                              \
         /* Alpha           */ 8,                                                                                                                              \
         /* Depth           */ 24,                                                                                                                             \
         /* AccumRed        */ 0,                                                                                                                              \
         /* AccumGreen      */ 0,                                                                                                                              \
         /* AccumBlue       */ 0,                                                                                                                              \
         /* AccumAlpha      */ 0,                                                                                                                              \
         /* SRGB            */ false,                                                                                                                          \
         /* Robustness      */ false,                                                                                                                          \
         /* Debug           */ false,                                                                                                                          \
         /* NoError         */ false,                                                                                                                          \
         /* ReleaseBehavior */ DF_GL_RELEASE_NONE,                                                                                                             \
         /* Profile         */ DF_GL_CORE,                                                                                                                     \
         /* Major           */ 1,                                                                                                                              \
         /* Minor           */ 0,                                                                                                                              \
         /* Share */ NULL,                                                                                                                                     \
         /* renderer */ DF_GL_ACCELERATED}

static DF_GlHints df_global_hints_open_gl_src = df_default_gl_hints;
static DF_GlHints *df_global_hints_open_gl = &df_global_hints_open_gl_src;

void df_set_global_hints_open_gl(DF_GlHints *hints) {
    df_global_hints_open_gl = hints;
}

DF_GlHints *df_get_global_hints_open_gl(void) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    return df_global_hints_open_gl;
}

static void df_attrib_stack_init(df_attrib_stack *stack, int32_t *attribs, size_t max) {
    stack->attribs = attribs;
    stack->count = 0;
    stack->max = max;
}

static void df_attrib_stack_push_attrib(df_attrib_stack *stack, int32_t attrib) {
    DF_ASSERT(stack->count < stack->max);
    stack->attribs[stack->count] = attrib;
    stack->count += 1;
}

static void df_attrib_stack_push_attribs(df_attrib_stack *stack, int32_t attrib1, int32_t attrib2) {
    df_attrib_stack_push_attrib(stack, attrib1);
    df_attrib_stack_push_attrib(stack, attrib2);
}

static bool df_extension_supported_str(const char *extensions, const char *ext, size_t len) {
    const char *start = extensions;
    const char *where;
    const char *terminator;

    if (extensions == NULL || ext == NULL) {
        return false;
    }

    while (ext[len - 1] == '\0' && len > 3) {
        len--;
    }

    where = DF_STRSTR(extensions, ext);
    while (where) {
        terminator = where + len;
        if ((where == start || *(where - 1) == ' ') && (*terminator == ' ' || *terminator == '\0')) {
            return true;
        }
        where = DF_STRSTR(terminator, ext);
    }

    return false;
}

#endif /* OpenGL */

#ifdef DF_OPENGL

void df_unload_gl(void) {
    if (!df_plat->nativeGL_handle)
        return;
#    ifdef DF_WINDOWS
    FreeLibrary((HMODULE)df_plat->nativeGL_handle);
#    elif defined(DF_UNIX)
    dlclose(df_plat->nativeGL_handle);
#    endif /* OSX doesn't need it's handle freed */

    df_plat->nativeGL_handle = NULL;
    df_plat->glGetProcAddress = NULL;
}

DF_GlContext *df_create_context_open_gl(DF_GlHints *hints) {
    DF_GlContext *ctx = (DF_GlContext *)DF_ALLOC(sizeof(DF_GlContext));
    if (df_create_context_ptr_open_gl(ctx, hints) == false) {
        DF_FREE(ctx);
        return NULL;
    }
    return ctx;
}

DF_GlContext *df_os_window_get_context_open_gl(DF_Window *win) {
    return win->src.ctx.native;
}

void df_delete_context_open_gl(DF_GlContext *ctx) {
    df_delete_context_ptr_open_gl(ctx);
    DF_FREE(ctx);
}

#endif /* OPENGL only */

/* end of DF_GL (OpenGL) */

/*
This is where OS specific stuff starts
*/

/* start of unix (X11) defines */

#ifdef DF_UNIX

#    define df_load_library(x, lib)                                                                                                                            \
        if (x == NULL)                                                                                                                                         \
        x = dlopen(lib, RTLD_LAZY | RTLD_LOCAL)
#    define df_free_library(x)                                                                                                                                 \
        if (x != NULL)                                                                                                                                         \
            dlclose(x);                                                                                                                                        \
        x = NULL;
#    define df_proc_def(proc, name)                                                                                                                            \
        if (name##SRC == NULL && proc != NULL) {                                                                                                               \
            void *ptr = dlsym(proc, #name);                                                                                                                    \
            if (ptr != NULL)                                                                                                                                   \
                DF_MEMCPY(&name##SRC, &ptr, sizeof(PFN_##name));                                                                                               \
        }

#    include <fcntl.h>
#    include <poll.h>
#    include <time.h>
#    include <unistd.h>

static uint64_t df_unix_get_time_ns(void);

static uint64_t df_unix_get_time_ns(void) {
    struct timespec ts;
    static int32_t clock = -1;
    if (clock == -1) {
#    if defined(_POSIX_MONOTONIC_CLOCK)
        if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0)
            clock = CLOCK_MONOTONIC;
        else
#    endif
            clock = CLOCK_REALTIME;
    }

    const uint64_t scale_factor = 1000000000;
    clock_gettime(clock, &ts);
    return (uint64_t)ts.tv_sec * scale_factor + (uint64_t)ts.tv_nsec;
}

void df_wait_for_event(int32_t waitMS) {
    if (waitMS == 0)
        return;

    if (df_plat->eventWait_forceStop[0] == 0 || df_plat->eventWait_forceStop[1] == 0) {
        if (pipe(df_plat->eventWait_forceStop) != -1) {
            fcntl(df_plat->eventWait_forceStop[0], F_GETFL, 0);
            fcntl(df_plat->eventWait_forceStop[0], F_GETFD, 0);
            fcntl(df_plat->eventWait_forceStop[1], F_GETFL, 0);
            fcntl(df_plat->eventWait_forceStop[1], F_GETFD, 0);
        }
    }

    struct pollfd fds[2];
    fds[0].fd = 0;
    fds[0].events = POLLIN;
    fds[0].revents = 0;
    fds[1].fd = df_plat->eventWait_forceStop[0];
    fds[1].events = POLLIN;
    fds[1].revents = 0;

#    ifdef DF_X11
    fds[0].fd = ConnectionNumber(df_plat->display);
#    endif

    uint64_t start = df_unix_get_time_ns();
#    ifdef DF_X11
    while (XPending(df_plat->display) == 0) {
        if (poll(fds, 1, waitMS) <= 0)
            break;

        if (waitMS != DF_EVENT_WAIT_NEXT) {
            waitMS -= (int32_t)(df_unix_get_time_ns() - start) / (int32_t)1e+6;
        }
    }
#    endif

    /* drain any data in the stop request */
    if (df_plat->eventWait_forceStop[2]) {
        char data[64];
        DF_MEMZERO(data, sizeof(data));
        (void)!read(df_plat->eventWait_forceStop[0], data, sizeof(data));

        df_plat->eventWait_forceStop[2] = 0;
    }
}

static char *df_strtok(char *str, const char *delimStr);

#    ifdef DF_X11
int32_t DF_INIT_PLATFORM_X11(const char *className, DF_InitFlags flags);
static void df_deinit_platform_x11(void);
#    endif
#    ifdef DF_X11
static void df_load_x11(void);
#    endif
static void df_load_x11(void) {}

/*
 * Sadly we have to use magic linux keycodes
 * We can't use X11 functions for keycodes, but they use the same values so there's no use redeffing them
 * We can't use linux enums, because the headers don't exist on BSD
 */
void DF_INIT_KEYCODES_PLATFORM(void) {
    df_plat->keycodes[49] = DF_KEY_BACKTICK;
    df_plat->keycodes[19] = DF_KEY_0;
    df_plat->keycodes[10] = DF_KEY_1;
    df_plat->keycodes[11] = DF_KEY_2;
    df_plat->keycodes[12] = DF_KEY_3;
    df_plat->keycodes[13] = DF_KEY_4;
    df_plat->keycodes[14] = DF_KEY_5;
    df_plat->keycodes[15] = DF_KEY_6;
    df_plat->keycodes[16] = DF_KEY_7;
    df_plat->keycodes[17] = DF_KEY_8;
    df_plat->keycodes[18] = DF_KEY_9;
    df_plat->keycodes[65] = DF_KEY_SPACE;
    df_plat->keycodes[38] = DF_KEY_A;
    df_plat->keycodes[56] = DF_KEY_B;
    df_plat->keycodes[54] = DF_KEY_C;
    df_plat->keycodes[40] = DF_KEY_D;
    df_plat->keycodes[26] = DF_KEY_E;
    df_plat->keycodes[41] = DF_KEY_F;
    df_plat->keycodes[42] = DF_KEY_G;
    df_plat->keycodes[43] = DF_KEY_H;
    df_plat->keycodes[31] = DF_KEY_I;
    df_plat->keycodes[44] = DF_KEY_J;
    df_plat->keycodes[45] = DF_KEY_K;
    df_plat->keycodes[46] = DF_KEY_L;
    df_plat->keycodes[58] = DF_KEY_M;
    df_plat->keycodes[57] = DF_KEY_N;
    df_plat->keycodes[32] = DF_KEY_O;
    df_plat->keycodes[33] = DF_KEY_P;
    df_plat->keycodes[24] = DF_KEY_Q;
    df_plat->keycodes[27] = DF_KEY_R;
    df_plat->keycodes[39] = DF_KEY_S;
    df_plat->keycodes[28] = DF_KEY_T;
    df_plat->keycodes[30] = DF_KEY_U;
    df_plat->keycodes[55] = DF_KEY_V;
    df_plat->keycodes[25] = DF_KEY_W;
    df_plat->keycodes[53] = DF_KEY_X;
    df_plat->keycodes[29] = DF_KEY_Y;
    df_plat->keycodes[52] = DF_KEY_Z;
    df_plat->keycodes[60] = DF_KEY_PERIOD;
    df_plat->keycodes[59] = DF_KEY_COMMA;
    df_plat->keycodes[61] = DF_KEY_SLASH;
    df_plat->keycodes[34] = DF_KEY_BRACKET;
    df_plat->keycodes[35] = DF_KEY_CLOSE_BRACKET;
    df_plat->keycodes[47] = DF_KEY_SEMICOLON;
    df_plat->keycodes[48] = DF_KEY_APOSTROPHE;
    df_plat->keycodes[51] = DF_KEY_BACK_SLASH;
    df_plat->keycodes[36] = DF_KEY_RETURN;
    df_plat->keycodes[119] = DF_KEY_DELETE;
    df_plat->keycodes[77] = DF_KEY_NUM_LOCK;
    df_plat->keycodes[106] = DF_KEY_PAD_SLASH;
    df_plat->keycodes[63] = DF_KEY_PAD_MULTIPLY;
    df_plat->keycodes[86] = DF_KEY_PAD_PLUS;
    df_plat->keycodes[82] = DF_KEY_PAD_MINUS;
    df_plat->keycodes[87] = DF_KEY_PAD1;
    df_plat->keycodes[88] = DF_KEY_PAD2;
    df_plat->keycodes[89] = DF_KEY_PAD3;
    df_plat->keycodes[83] = DF_KEY_PAD4;
    df_plat->keycodes[84] = DF_KEY_PAD5;
    df_plat->keycodes[85] = DF_KEY_PAD6;
    df_plat->keycodes[79] = DF_KEY_PAD7;
    df_plat->keycodes[80] = DF_KEY_PAD8;
    df_plat->keycodes[81] = DF_KEY_PAD9;
    df_plat->keycodes[90] = DF_KEY_PAD0;
    df_plat->keycodes[91] = DF_KEY_PAD_PERIOD;
    df_plat->keycodes[104] = DF_KEY_PAD_RETURN;
    df_plat->keycodes[20] = DF_KEY_MINUS;
    df_plat->keycodes[21] = DF_KEY_EQUALS;
    df_plat->keycodes[22] = DF_KEY_BACK_SPACE;
    df_plat->keycodes[23] = DF_KEY_TAB;
    df_plat->keycodes[66] = DF_KEY_CAPS_LOCK;
    df_plat->keycodes[50] = DF_KEY_SHIFT_L;
    df_plat->keycodes[37] = DF_KEY_CONTROL_L;
    df_plat->keycodes[64] = DF_KEY_ALT_L;
    df_plat->keycodes[133] = DF_KEY_SUPER_L;
    df_plat->keycodes[105] = DF_KEY_CONTROL_R;
    df_plat->keycodes[134] = DF_KEY_SUPER_R;
    df_plat->keycodes[62] = DF_KEY_SHIFT_R;
    df_plat->keycodes[108] = DF_KEY_ALT_R;
    df_plat->keycodes[67] = DF_KEY_F1;
    df_plat->keycodes[68] = DF_KEY_F2;
    df_plat->keycodes[69] = DF_KEY_F3;
    df_plat->keycodes[70] = DF_KEY_F4;
    df_plat->keycodes[71] = DF_KEY_F5;
    df_plat->keycodes[72] = DF_KEY_F6;
    df_plat->keycodes[73] = DF_KEY_F7;
    df_plat->keycodes[74] = DF_KEY_F8;
    df_plat->keycodes[75] = DF_KEY_F9;
    df_plat->keycodes[76] = DF_KEY_F10;
    df_plat->keycodes[95] = DF_KEY_F11;
    df_plat->keycodes[96] = DF_KEY_F12;
    df_plat->keycodes[111] = DF_KEY_UP;
    df_plat->keycodes[116] = DF_KEY_DOWN;
    df_plat->keycodes[113] = DF_KEY_LEFT;
    df_plat->keycodes[114] = DF_KEY_RIGHT;
    df_plat->keycodes[118] = DF_KEY_INSERT;
    df_plat->keycodes[115] = DF_KEY_END;
    df_plat->keycodes[112] = DF_KEY_PAGE_UP;
    df_plat->keycodes[117] = DF_KEY_PAGE_DOWN;
    df_plat->keycodes[9] = DF_KEY_ESCAPE;
    df_plat->keycodes[110] = DF_KEY_HOME;
    df_plat->keycodes[78] = DF_KEY_SCROLL_LOCK;
    df_plat->keycodes[107] = DF_KEY_PRINT_SCREEN;
    df_plat->keycodes[128] = DF_KEY_PAUSE;
    df_plat->keycodes[191] = DF_KEY_F13;
    df_plat->keycodes[192] = DF_KEY_F14;
    df_plat->keycodes[193] = DF_KEY_F15;
    df_plat->keycodes[194] = DF_KEY_F16;
    df_plat->keycodes[195] = DF_KEY_F17;
    df_plat->keycodes[196] = DF_KEY_F18;
    df_plat->keycodes[197] = DF_KEY_F19;
    df_plat->keycodes[198] = DF_KEY_F20;
    df_plat->keycodes[199] = DF_KEY_F21;
    df_plat->keycodes[200] = DF_KEY_F22;
    df_plat->keycodes[201] = DF_KEY_F23;
    df_plat->keycodes[202] = DF_KEY_F24;
    df_plat->keycodes[203] = DF_KEY_F25;
    df_plat->keycodes[142] = DF_KEY_PAD_EQUAL;
    df_plat->keycodes[161] = DF_KEY_WORLD1; /* non-US key #1 */
    df_plat->keycodes[162] = DF_KEY_WORLD2; /* non-US key #2 */
    df_plat->keycodes[135] = DF_KEY_MENU;
}

int32_t DF_INIT_PLATFORM(const char *className, DF_InitFlags flags) {
#    ifdef DF_X11
    df_load_x11();
    return DF_INIT_PLATFORM_X11(className, flags);
#    else
    return 0;
#    endif
}

static void df_deinit_platform(void) {
    if (df_plat->eventWait_forceStop[0] || df_plat->eventWait_forceStop[1]) {
        close(df_plat->eventWait_forceStop[0]);
        close(df_plat->eventWait_forceStop[1]);
    }
#    ifdef DF_X11
    df_deinit_platform_x11();
#    endif
}

static size_t df_unix_stringlen(const char *name);

static size_t df_unix_stringlen(const char *name) {
    size_t i = 0;
    while (name[i]) {
        i++;
    }
    return i;
}

static char *df_strtok(char *str, const char *delimStr);

static char *df_strtok(char *str, const char *delimStr) {
    static char *static_str = NULL;

    if (str != NULL)
        static_str = str;

    if (static_str == NULL) {
        return NULL;
    }

    while (*static_str != '\0') {
        bool delim = 0;
        const char *d;
        for (d = delimStr; *d != '\0'; d++) {
            if (*static_str == *d) {
                delim = 1;
                break;
            }
        }
        if (!delim)
            break;
        static_str++;
    }

    if (*static_str == '\0')
        return NULL;

    char *token_start = static_str;
    while (*static_str != '\0') {
        int delim = 0;
        const char *d;
        for (d = delimStr; *d != '\0'; d++) {
            if (*static_str == *d) {
                delim = 1;
                break;
            }
        }

        if (delim) {
            *static_str = '\0';
            static_str++;
            break;
        }
        static_str++;
    }

    return token_start;
}

#    ifdef DF_X11
static void df_unix_parse_uri(DF_Window *win, char *data);

static void df_unix_parse_uri(DF_Window *win, char *data) {
    const char *prefix = (const char *)"file://";
    char *line;
    while ((line = (char *)df_strtok(data, "\r\n"))) {
        data = NULL;

        if (line[0] == '#')
            continue;

        char *l;
        for (l = line; 1; l++) {
            if ((l - line) > 7)
                break;
            else if (*l != prefix[(l - line)])
                break;
            else if (*l == '\0' && prefix[(l - line)] == '\0') {
                line += 7;
                while (*line != '/')
                    line++;
                break;
            } else if (*l == '\0')
                break;
        }

        size_t len = df_unix_stringlen(line);
        char *path = (char *)DF_ALLOC(len + 1);

        size_t index = 0;
        while (*line) {
            if (line[0] == '%' && line[1] && line[2]) {
                char digits[3] = {0};
                digits[0] = line[1];
                digits[1] = line[2];
                digits[2] = '\0';
                path[index] = (char)DF_STRTOL(digits, NULL, 16);
                line += 2;
            } else {
                if (index >= len) {
                    break;
                }

                path[index] = *line;
            }

            index++;
            line++;
        }

        path[len] = '\0';
        df_data_drop_callback(win, (const char *)path, len + 1, DF_DATA_FILE);
        DF_FREE(path);
    }
}
#    endif

#    if !defined(DF_X11) && defined(DF_OPENGL)
bool df_load_gl(void) {
    return false;
}
#    endif

#endif /* end of X11 defines */

/*


Start of *nix defines


*/

#ifdef DF_X11
#    define DF_FUNC(func) func

#    ifdef df_x11_debug
#        define df_x11_crash_on_error
#    endif

#    include <dlfcn.h>
#    include <unistd.h>

#    include <limits.h> /* for data limits (mainly used in drag and drop functions) */
#    include <poll.h>

#    if !defined(DF_NO_X11_CURSOR) && defined(DF_X11)
#        include <X11/Xcursor/Xcursor.h>
#    endif

#    include <X11/Xatom.h>
#    include <X11/extensions/sync.h>
#    include <X11/keysymdef.h>

#    include <X11/XKBlib.h>     /* for converting keycode to string */
#    include <X11/cursorfont.h> /* for hiding */
#    include <X11/extensions/XInput2.h>
#    include <X11/extensions/shape.h>
#    include <X11/extensions/shapeconst.h>

#    ifdef DF_OPENGL
#        ifndef __gl_h_
#            define __gl_h_
#            define DF_GL_NDEF
#            define GLubyte unsigned char
#            define GLenum unsigned int
#            define GLint int
#            define GLuint unsigned int
#            define GLsizei int
#            define GLfloat float
#            define GLvoid void
#            define GLbitfield unsigned int
#            define GLintptr ptrdiff_t
#            define GLsizeiptr ptrdiff_t
#            define GLboolean unsigned char
#        endif

#        include <GL/glx.h> /* GLX defs, xlib.h, gl.h */
#        ifndef GLX_MESA_swap_control
#            define GLX_MESA_swap_control
#        endif

#        ifdef DF_GL_NDEF
#            undef __gl_h_
#            undef GLubyte
#            undef GLenum
#            undef GLint
#            undef GLuint
#            undef GLsizei
#            undef GLfloat
#            undef GLvoid
#            undef GLbitfield
#            undef GLintptr
#            undef GLsizeiptr
#            undef GLboolean
#        endif
typedef GLXContext (*DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB_PROC)(Display *, GLXFBConfig, GLXContext, Bool, const int *);
typedef const char *(*DF_GL_X_QUERY_EXTENSIONS_STRING_PROC)(Display *dpy, int screen);
typedef XVisualInfo *(*DF_GL_X_CHOOSE_VISUAL_PROC)(Display *, int, int *);
typedef GLXContext (*DF_GL_X_CREATE_CONTEXT_PROC)(Display *, XVisualInfo *, GLXContext, Bool);
typedef Bool (*DF_GL_X_MAKE_CURRENT_PROC)(Display *, GLXDrawable, GLXContext);
typedef GLXContext (*DF_GL_X_GET_CURRENT_CONTEXT_PROC)(void);
typedef GLXContext (*DF_GL_X_GET_CURRENT_DRAWABLE_PROC)(void);
typedef void (*DF_GL_X_SWAP_BUFFERS_PROC)(Display *, GLXDrawable);
typedef PFNGLXSWAPINTERVALEXTPROC DF_GL_X_SWAP_INTERVAL_EXT_PROC;
typedef __GLXextFuncPtr (*DF_GL_X_GET_PROC_ADDRESS_PROC)(const uint8_t *procname);
typedef PFNGLXGETVISUALFROMFBCONFIGPROC DF_GL_X_GET_VISUAL_FROM_FB_CONFIG_PROC;
typedef PFNGLXGETFBCONFIGATTRIBPROC DF_GL_X_GET_FB_CONFIG_ATTRIB_PROC;
typedef __GLXextFuncPtr (*DF_GL_X_GET_PROC_ADDRESS_ARB_PROC)(const uint8_t *);
typedef PFNGLXCHOOSEFBCONFIGPROC DF_GL_X_CHOOSE_FB_CONFIG_PROC;
typedef void (*DF_GL_X_DESTROY_CONTEXT_PROC)(Display *dpy, GLXContext ctx);
typedef GLXWindow (*DF_GL_X_CREATE_WINDOW_PROC)(Display *, GLXFBConfig, Window, const int *);
typedef void (*DF_GL_X_DESTROY_WINDOW_PROC)(Display *, GLXWindow);
typedef int (*df_glx_mesa_swap_control_proc)(int);
typedef int (*df_glx_sgi_swap_control_proc)(int);

DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB_PROC DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB;
DF_GL_X_QUERY_EXTENSIONS_STRING_PROC DF_GL_X_QUERY_EXTENSIONS_STRING;
DF_GL_X_CHOOSE_VISUAL_PROC DF_GL_X_CHOOSE_VISUAL;
DF_GL_X_CREATE_CONTEXT_PROC DF_GL_X_CREATE_CONTEXT;
DF_GL_X_MAKE_CURRENT_PROC DF_GL_X_MAKE_CURRENT;
DF_GL_X_GET_CURRENT_CONTEXT_PROC DF_GL_X_GET_CURRENT_CONTEXT;
DF_GL_X_GET_CURRENT_DRAWABLE_PROC DF_GL_X_GET_CURRENT_DRAWABLE;
DF_GL_X_SWAP_BUFFERS_PROC DF_GL_X_SWAP_BUFFERS;
DF_GL_X_SWAP_INTERVAL_EXT_PROC DF_GL_X_SWAP_INTERVAL_EXT;
DF_GL_X_GET_VISUAL_FROM_FB_CONFIG_PROC DF_GL_X_GET_VISUAL_FROM_FB_CONFIG;
DF_GL_X_GET_FB_CONFIG_ATTRIB_PROC DF_GL_X_GET_FB_CONFIG_ATTRIB;
DF_GL_X_GET_PROC_ADDRESS_ARB_PROC DF_GL_X_GET_PROC_ADDRESS_ARB;
DF_GL_X_CHOOSE_FB_CONFIG_PROC DF_GL_X_CHOOSE_FB_CONFIG;
DF_GL_X_DESTROY_CONTEXT_PROC DF_GL_X_DESTROY_CONTEXT;
DF_GL_X_CREATE_WINDOW_PROC DF_GL_X_CREATE_WINDOW;
DF_GL_X_DESTROY_WINDOW_PROC DF_GL_X_DESTROY_WINDOW;
df_glx_mesa_swap_control_proc df_glx_mesa_swap_control;
df_glx_sgi_swap_control_proc df_glx_sgi_swap_control;

bool df_load_gl(void) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    if (df_plat->nativeGL_handle && df_plat->glGetProcAddress != NULL) {
        return true;
    }

    const char *glxSonames[] = {
#        if defined(__CYGWIN__)
        "libGL-1.so",
#        elif defined(__OpenBSD__) || defined(__NetBSD__)
        "libGL.so",
#        else
        "libGLX.so.0",
        "libGL.so.1",
        "libGL.so",
#        endif
    };

    for (int i = 0; sizeof(glxSonames) / sizeof(char *); i++) {
        df_plat->nativeGL_handle = dlopen(glxSonames[i], RTLD_LAZY | RTLD_LOCAL);
        if (df_plat->nativeGL_handle)
            break;
    }

    void *ptr = dlsym(df_plat->nativeGL_handle, "glXGetProcAddress");
    DF_ASSERT(ptr != NULL);
    DF_MEMCPY(&df_plat->glGetProcAddress, &ptr, sizeof(void *));
#        define DF_GL_PROC_DEF(var, type, sym)                                                                                                                 \
            if (var == NULL)                                                                                                                                   \
                var = (type)df_plat->glGetProcAddress(sym);

    DF_GL_PROC_DEF(DF_GL_X_CHOOSE_VISUAL, DF_GL_X_CHOOSE_VISUAL_PROC, "glXChooseVisual");
    DF_GL_PROC_DEF(DF_GL_X_CREATE_CONTEXT, DF_GL_X_CREATE_CONTEXT_PROC, "glXCreateContext");
    DF_GL_PROC_DEF(DF_GL_X_MAKE_CURRENT, DF_GL_X_MAKE_CURRENT_PROC, "glXMakeCurrent");
    DF_GL_PROC_DEF(DF_GL_X_GET_CURRENT_CONTEXT, DF_GL_X_GET_CURRENT_CONTEXT_PROC, "glXGetCurrentContext");
    DF_GL_PROC_DEF(DF_GL_X_GET_CURRENT_DRAWABLE, DF_GL_X_GET_CURRENT_DRAWABLE_PROC, "glXGetCurrentDrawable");
    DF_GL_PROC_DEF(DF_GL_X_SWAP_BUFFERS, DF_GL_X_SWAP_BUFFERS_PROC, "glXSwapBuffers");
    DF_GL_PROC_DEF(DF_GL_X_GET_VISUAL_FROM_FB_CONFIG, DF_GL_X_GET_VISUAL_FROM_FB_CONFIG_PROC, "glXGetVisualFromFBConfig");
    DF_GL_PROC_DEF(DF_GL_X_GET_FB_CONFIG_ATTRIB, DF_GL_X_GET_FB_CONFIG_ATTRIB_PROC, "glXGetFBConfigAttrib");
    DF_GL_PROC_DEF(DF_GL_X_GET_PROC_ADDRESS_ARB, DF_GL_X_GET_PROC_ADDRESS_ARB_PROC, "glXGetProcAddressARB");
    DF_GL_PROC_DEF(DF_GL_X_CHOOSE_FB_CONFIG, DF_GL_X_CHOOSE_FB_CONFIG_PROC, "glXChooseFBConfig");
    DF_GL_PROC_DEF(DF_GL_X_DESTROY_CONTEXT, DF_GL_X_DESTROY_CONTEXT_PROC, "glXDestroyContext");
    DF_GL_PROC_DEF(DF_GL_X_CREATE_WINDOW, DF_GL_X_CREATE_WINDOW_PROC, "glXCreateWindow");
    DF_GL_PROC_DEF(DF_GL_X_DESTROY_WINDOW, DF_GL_X_DESTROY_WINDOW_PROC, "glXDestroyWindow");
    DF_GL_PROC_DEF(DF_GL_X_QUERY_EXTENSIONS_STRING, DF_GL_X_QUERY_EXTENSIONS_STRING_PROC, "glXQueryExtensionsString");
    DF_GL_PROC_DEF(DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB, DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB_PROC, "glXCreateContextAttribsARB");
    DF_GL_PROC_DEF(df_glx_sgi_swap_control, df_glx_sgi_swap_control_proc, "GLX_SGI_swap_control");
    DF_GL_PROC_DEF(df_glx_mesa_swap_control, df_glx_mesa_swap_control_proc, "GLX_MESA_swap_control");
    DF_GL_PROC_DEF(DF_GL_X_SWAP_INTERVAL_EXT, DF_GL_X_SWAP_INTERVAL_EXT_PROC, "glXSwapIntervalEXT");

    if (DF_GL_X_SWAP_INTERVAL_EXT == NULL) {
        if (df_glx_mesa_swap_control == NULL && df_glx_sgi_swap_control == NULL) {
            df_debug_callback(DF_DEBUG_WARNING, DF_INFO_OPEN_GL, "Failed to load swap interval function");
        } else {
            df_debug_callback(DF_DEBUG_WARNING, DF_INFO_OPEN_GL, "Failed to load swap interval function, fallingback to the native swapinterval function");
        }
    }
#        undef DF_GL_PROC_DEF

    return true;
}
#    endif

/* atoms needed for drag and drop */
#    if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
typedef XcursorImage *(*PFN_XcursorImageCreate)(int, int);
typedef void (*PFN_XcursorImageDestroy)(XcursorImage *);
typedef Cursor (*PFN_XcursorImageLoadCursor)(Display *, const XcursorImage *);
#    endif

#    if !defined(DF_NO_X11_XI_PRELOAD)
typedef int (*PFN_XISelectEvents)(Display *, Window, XIEventMask *, int);
PFN_XISelectEvents XISelectEventsSRC = NULL;
#        define XISelectEvents XISelectEventsSRC

void *X11Xihandle = NULL;
#    endif

#    if !defined(DF_NO_X11_EXT_PRELOAD)
typedef void (*PFN_XSyncIntToValue)(XSyncValue *, int);
PFN_XSyncIntToValue XSyncIntToValueSRC = NULL;
#        define XSyncIntToValue XSyncIntToValueSRC

typedef Status (*PFN_XSyncSetCounter)(Display *, XSyncCounter, XSyncValue);
PFN_XSyncSetCounter XSyncSetCounterSRC = NULL;
#        define XSyncSetCounter XSyncSetCounterSRC

typedef XSyncCounter (*PFN_XSyncCreateCounter)(Display *, XSyncValue);
PFN_XSyncCreateCounter XSyncCreateCounterSRC = NULL;
#        define XSyncCreateCounter XSyncCreateCounterSRC

typedef void (*PFN_XShapeCombineMask)(Display *, Window, int, int, int, Pixmap, int);
PFN_XShapeCombineMask XShapeCombineMaskSRC;
#        define XShapeCombineMask XShapeCombineMaskSRC

typedef void (*PFN_XShapeCombineRegion)(Display *, Window, int, int, int, Region, int);
PFN_XShapeCombineRegion XShapeCombineRegionSRC;
#        define XShapeCombineRegion XShapeCombineRegionSRC
void *X11XEXThandle = NULL;
#    endif

#    if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
PFN_XcursorImageLoadCursor XcursorImageLoadCursorSRC = NULL;
PFN_XcursorImageCreate XcursorImageCreateSRC = NULL;
PFN_XcursorImageDestroy XcursorImageDestroySRC = NULL;

#        define XcursorImageLoadCursor XcursorImageLoadCursorSRC
#        define XcursorImageCreate XcursorImageCreateSRC
#        define XcursorImageDestroy XcursorImageDestroySRC

void *X11Cursorhandle = NULL;
#    endif

static bool df_wait_for_show_event_x11(DF_Window *win);

static bool df_wait_for_show_event_x11(DF_Window *win) {
    XEvent dummy;
    while (!XCheckTypedWindowEvent(df_plat->display, win->src.window, VisibilityNotify, &dummy)) {
        df_wait_for_event(100);
    }

    return true;
}

static void df_x11_ic_callback(XIC ic, char *clientData, char *callData);

static void df_x11_ic_callback(XIC ic, char *clientData, char *callData) {
    DF_UNUSED(ic);
    DF_UNUSED(callData);
    DF_Window *win = (DF_Window *)(void *)clientData;
    win->src.ic = NULL;
}

static void df_x11_im_callback(XIM im, char *clientData, char *callData);

static void df_x11_im_callback(XIM im, char *clientData, char *callData) {
    DF_UNUSED(im);
    DF_UNUSED(clientData);
    DF_UNUSED(callData);
    df_plat->im = NULL;
}

static void df_x11_im_init_callback(Display *display, XPointer clientData, XPointer callData);

static void df_x11_im_init_callback(Display *display, XPointer clientData, XPointer callData) {
    DF_UNUSED(display);
    DF_UNUSED(clientData);
    DF_UNUSED(callData);

    if (df_plat->im) {
        return;
    }

    df_plat->im = XOpenIM(df_plat->display, 0, NULL, NULL);
    if (df_plat->im == NULL) {
        return;
    }

    bool found = false;
    XIMStyles *styles = NULL;

    if (XGetIMValues(df_plat->im, XNQueryInputStyle, &styles, NULL) != NULL) {
        found = false;
    } else {
        for (unsigned int i = 0; i < styles->count_styles; i++) {
            if (styles->supported_styles[i] == (XIMPreeditNothing | XIMStatusNothing)) {
                found = true;
                break;
            }
        }

        XFree(styles);
    }

    if (found == false) {
        XCloseIM(df_plat->im);
        df_plat->im = NULL;
    }

    XIMCallback callback;
    callback.callback = (XIMProc)df_x11_im_callback;
    callback.client_data = NULL;
    XSetIMValues(df_plat->im, XNDestroyCallback, &callback, NULL);
}

static DF_Format df_x_image_get_format(XImage *image);

static DF_Format df_x_image_get_format(XImage *image) {
    switch (image->bits_per_pixel) {
    case 24:
        if (image->red_mask == 0xFF0000 && image->green_mask == 0x00FF00 && image->blue_mask == 0x0000FF)
            return DF_FORMAT_RGB8;
        if (image->red_mask == 0x0000FF && image->green_mask == 0x00FF00 && image->blue_mask == 0xFF0000)
            return DF_FORMAT_BGR8;
        break;
    case 32:
        if (image->red_mask == 0x00FF0000 && image->green_mask == 0x0000FF00 && image->blue_mask == 0x000000FF)
            return DF_FORMAT_BGRA8;
        if (image->red_mask == 0x000000FF && image->green_mask == 0x0000FF00 && image->blue_mask == 0x00FF0000)
            return DF_FORMAT_RGBA8;
        if (image->red_mask == 0x0000FF00 && image->green_mask == 0x00FF0000 && image->blue_mask == 0xFF000000)
            return DF_FORMAT_ABGR8;
        if (image->red_mask == 0x00FF0000 && image->green_mask == 0x0000FF00 && image->blue_mask == 0x000000FF)
            return DF_FORMAT_ARGB8; /* ambiguous without alpha */
        break;
    }
    return DF_FORMAT_ARGB8;
}

bool df_os_window_create_surface_ptr(DF_Window *win, uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface) {
    DF_ASSERT(surface != NULL);
    surface->data = data;
    surface->w = w;
    surface->h = h;
    surface->format = format;

    XWindowAttributes attrs;
    if (XGetWindowAttributes(df_plat->display, win->src.window, &attrs) == 0) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "Failed to get window attributes.");
        return false;
    }

    surface->native.bitmap =
        XCreateImage(df_plat->display, attrs.visual, (uint32_t)attrs.depth, ZPixmap, 0, NULL, (uint32_t)surface->w, (uint32_t)surface->h, 32, 0);

    surface->native.buffer = (uint8_t *)DF_ALLOC((size_t)(w * h * 4));
    surface->native.format = df_x_image_get_format(surface->native.bitmap);

    if (surface->native.bitmap == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "Failed to create XImage.");
        return false;
    }

    surface->native.format = DF_FORMAT_BGRA8;
    return true;
}

bool DF_FUNC(df_create_surface_ptr)(uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface) {
    return df_os_window_create_surface_ptr(df_plat->root, data, w, h, format, surface);
}

void DF_FUNC(df_os_window_blit_surface)(DF_Window *win, DF_Surface *surface) {
    DF_ASSERT(surface != NULL);
    surface->native.bitmap->data = (char *)surface->native.buffer;
    df_copy_image_data((uint8_t *)surface->native.buffer, surface->w, DF_MIN(win->h, surface->h), surface->native.format, surface->data, surface->format,
                       surface->convertFunc);

    XPutImage(df_plat->display, win->src.window, win->src.gc, surface->native.bitmap, 0, 0, 0, 0, (uint32_t)DF_MIN(win->w, surface->w),
              (uint32_t)DF_MIN(win->h, surface->h));
    surface->native.bitmap->data = NULL;
    return;
}

void DF_FUNC(df_surface_free_ptr)(DF_Surface *surface) {
    DF_ASSERT(surface != NULL);
    DF_FREE(surface->native.buffer);
    XDestroyImage(surface->native.bitmap);
    return;
}

void DF_FUNC(df_os_window_set_border)(DF_Window *win, bool border) {
    DF_ASSERT(win != NULL);
    if (border)
        win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
    else
        win->internal.chrome = (DF_Chrome)(win->internal.chrome & (uint32_t)~DF_CHROME_DECOR);
    df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
    DF_FUNC(df_os_window_update_chrome)(win);
}

/* Motif window-manager hint bits (mwm.h): functions the WM may offer */
#    define df_mwm_func_resize (1L << 0)
#    define df_mwm_func_move (1L << 1)
#    define df_mwm_func_minimize (1L << 2)
#    define df_mwm_func_maximize (1L << 3)
#    define df_mwm_func_close (1L << 4)

void DF_FUNC(df_os_window_update_chrome)(DF_Window *win) {
    DF_ASSERT(win != NULL);
    if (win->src.window == 0)
        return; /* GL windows get their X window later */

    DF_Chrome chrome = win->internal.chrome;
    /* a resize-locked window offers no sizing frame or maximize */
    if (win->internal.flags & DF_WINDOW_NO_RESIZE)
        chrome = (DF_Chrome)(chrome & (uint32_t)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));

    struct __x11WindowHints {
        unsigned long flags, functions, decorations;
        long input_mode;
        unsigned long status;
    } hints;

    DF_MEMZERO(&hints, sizeof(hints));
    hints.flags = 1 | 2; /* functions + decorations fields valid */

    /* functions: tell the WM which frame actions are allowed;
       support is best-effort and varies per window manager */
    unsigned long functions = 0;
    if (chrome & DF_CHROME_FRAME)
        functions |= df_mwm_func_resize;
    functions |= df_mwm_func_move; /* moving is not a chrome element */
    if (chrome & DF_CHROME_MINIMIZE)
        functions |= df_mwm_func_minimize;
    if (chrome & DF_CHROME_MAXIMIZE)
        functions |= df_mwm_func_maximize;
    if (chrome & DF_CHROME_CLOSE)
        functions |= df_mwm_func_close;
    hints.functions = functions;

    /* decorations: all-or-nothing — per-element decoration bits are
       WM-defined and unreliable; functions carry the granularity */
    hints.decorations = (chrome & DF_CHROME_DECOR) ? 1 : 0;

    XChangeProperty(df_plat->display, win->src.window, df_plat->_MOTIF_WM_HINTS, df_plat->_MOTIF_WM_HINTS, 32, PropModeReplace, (uint8_t *)&hints,
                    (sizeof(hints) / sizeof(long)));
}

static void df_os_window_get_visual(XVisualInfo *visual, bool transparent);

static void df_os_window_get_visual(XVisualInfo *visual, bool transparent) {
    visual->visual = DefaultVisual(df_plat->display, DefaultScreen(df_plat->display));
    visual->depth = DefaultDepth(df_plat->display, DefaultScreen(df_plat->display));
    if (transparent) {
        XMatchVisualInfo(df_plat->display, DefaultScreen(df_plat->display), 32, TrueColor, visual); /*!< for RGBA backgrounds */
        if (visual->depth != 32)
            df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "Failed to load a 32-bit depth.");
    }
}

int DF_XErrorHandler(Display *display, XErrorEvent *ev);

int DF_XErrorHandler(Display *display, XErrorEvent *ev) {
    char errorText[512];
    XGetErrorText(display, ev->error_code, errorText, sizeof(errorText));

    char buf[1024];
    DF_SNPRINTF(buf, sizeof(buf), "[X Error] %s\n  Error code: %d\n  Request code: %d\n  Minor code: %d\n  Serial: %lu\n", errorText, ev->error_code,
                ev->request_code, ev->minor_code, ev->serial);

    df_debug_callback(DF_DEBUG_ERROR, DF_ERR_X11, buf);
    df_plat->x11Error = ev;

#    ifdef df_x11_crash_on_error
    DF_ASSERT(0);
#    endif

    return 0;
}

char *DF_XGetWindowName(Window window) {
    Atom actualType;
    int actualFormat;
    unsigned long nitems, bytesAfter;
    char *name = NULL;

    if (XGetWindowProperty(df_plat->display, window, df_plat->_NET_WM_NAME, 0, (~0L), False, df_plat->UTF8_STRING, &actualType, &actualFormat, &nitems,
                           &bytesAfter, (uint8_t **)&name) == Success &&
        name) {
        return name;
    }

    if (XFetchName(df_plat->display, window, &name) != Success)
        return NULL;
    return name;
}

bool DF_XCreateWindow(XVisualInfo visual, const char *name, DF_WindowFlags flags, DF_Window *win) {
    int64_t event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask | FocusChangeMask |
                         LeaveWindowMask | EnterWindowMask | ExposureMask | VisibilityChangeMask | PropertyChangeMask;

    /* make X window attrubutes */
    XSetWindowAttributes swa;
    DF_MEMZERO(&swa, sizeof(swa));

    win->src.parent = DefaultRootWindow(df_plat->display);

    Colormap cmap;
    swa.colormap = cmap = XCreateColormap(df_plat->display, win->src.parent, visual.visual, AllocNone);
    swa.event_mask = event_mask;
    swa.background_pixmap = None;

    /* create the window */
    win->src.window = XCreateWindow(df_plat->display, win->src.parent, win->x, win->y, (uint32_t)win->w, (uint32_t)win->h, 0, visual.depth, InputOutput,
                                    visual.visual, CWBorderPixel | CWColormap | CWEventMask, &swa);

    if (win->src.window == 0)
        return false;

    win->src.flashEnd = 0;

    XFreeColors(df_plat->display, cmap, NULL, 0, 0);

    XSaveContext(df_plat->display, win->src.window, df_plat->context, (XPointer)win);

    win->src.gc = XCreateGC(df_plat->display, win->src.window, 0, NULL);

    if (df_plat->im) {
        XIMCallback callback;
        callback.callback = (XIMProc)df_x11_ic_callback;
        callback.client_data = (XPointer)win;

        win->src.ic = XCreateIC(df_plat->im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, win->src.window, XNFocusWindow,
                                win->src.window, XNDestroyCallback, &callback, NULL);
    }

    /* In your .desktop app, if you set the property
        StartupWMClass=DF that will assoicate the launcher icon
         with your application - robrohan */

    XClassHint hint;
    hint.res_name = (char *)(name ? name : "DF");
    hint.res_class = (char *)df_plat->className;
    XSetClassHint(df_plat->display, win->src.window, &hint);

    XWMHints hints;
    DF_MEMZERO(&hints, sizeof(hints));
    hints.flags = StateHint;
    hints.initial_state = NormalState;

    XSetWMHints(df_plat->display, win->src.window, &hints);

    XSelectInput(df_plat->display, (Drawable)win->src.window, event_mask); /*!< tell X11 what events we want */

    /* make it so the user can't close the window until the program does */
    XSetWMProtocols(df_plat->display, (Drawable)win->src.window, &df_plat->WM_DELETE_WINDOW, 1);
    /* set the background */
    df_os_window_set_name(win, name);

    if (!(flags & DF_WINDOW_NO_POSITION))
        XMoveWindow(df_plat->display, (Drawable)win->src.window, win->x, win->y); /*!< move the window to it's proper cords */

    if (flags & DF_WINDOW_ALLOW_DND) { /* init drag and drop atoms and turn on drag and drop for this window */
        win->internal.flags |= DF_WINDOW_ALLOW_DND;

        /* actions */
        const uint8_t version = 5;

        XChangeProperty(df_plat->display, win->src.window, df_plat->XdndAware, 4, 32, PropModeReplace, &version, 1); /*!< turns on drag and drop */
    }

#    ifdef DF_ADVANCED_SMOOTH_RESIZE
    Atom protcols[2] = {df_plat->_NET_WM_SYNC_REQUEST, df_plat->WM_DELETE_WINDOW};
    XSetWMProtocols(df_plat->display, win->src.window, protcols, 2);

    XSyncValue initial_value;
    XSyncIntToValue(&initial_value, 0);
    win->src.counter = XSyncCreateCounter(df_plat->display, initial_value);

    XChangeProperty(df_plat->display, win->src.window, df_plat->_NET_WM_SYNC_REQUEST_COUNTER, XA_CARDINAL, 32, PropModeReplace, (uint8_t *)&win->src.counter,
                    1);
#    endif

    win->src.x = win->x;
    win->src.y = win->y;
    win->src.w = win->w;
    win->src.h = win->h;

    XSetWindowBackground(df_plat->display, win->src.window, None);
    XClearWindow(df_plat->display, win->src.window);

    /* stupid hack to make resizing the window less bad */
    XSetWindowBackgroundPixmap(df_plat->display, win->src.window, None);

    return true;
}

static DF_Window *DF_FUNC(df_create_window_platform)(const char *name, DF_WindowFlags flags, DF_Window *win) {
    if (flags & DF_WINDOW_OPEN_GL) {
        win->src.window = 0;
        return win;
    }

    XVisualInfo visual;
    df_os_window_get_visual(&visual, (win->internal.flags & DF_WINDOW_TRANSPARENT) != 0);
    if (DF_XCreateWindow(visual, name, flags, win) == false)
        return NULL;
    /* apply chrome hints (functions/decorations) for partial masks;
       a no-op write for the default all-on mask */
    DF_FUNC(df_os_window_update_chrome)(win);
    return win; /*return newly created window */
}

void DF_XHandleClipboardSelection(XEvent *event);

void DF_XHandleClipboardSelection(XEvent *event) {
    DF_UNUSED(event);
    const XSelectionRequestEvent *request = &event->xselectionrequest;
    Atom formats[2] = {0};
    formats[0] = df_plat->UTF8_STRING;
    formats[1] = XA_STRING;
    const int formatCount = sizeof(formats) / sizeof(formats[0]);

    if (request->target == df_plat->TARGETS) {
        Atom targets[4] = {0};
        targets[0] = df_plat->TARGETS;
        targets[1] = df_plat->MULTIPLE;
        targets[2] = df_plat->UTF8_STRING;
        targets[3] = XA_STRING;

        XChangeProperty(df_plat->display, request->requestor, request->property, XA_ATOM, 32, PropModeReplace, (uint8_t *)targets,
                        sizeof(targets) / sizeof(Atom));
    } else if (request->target == df_plat->MULTIPLE) {
        Atom *targets = NULL;

        Atom actualType = 0;
        int actualFormat = 0;
        unsigned long count = 0, bytesAfter = 0;

        XGetWindowProperty(df_plat->display, request->requestor, request->property, 0, LONG_MAX, False, df_plat->ATOM_PAIR, &actualType, &actualFormat, &count,
                           &bytesAfter, (uint8_t **)&targets);

        unsigned long i;
        for (i = 0; i < (uint32_t)count; i += 2) {
            if (targets[i] == df_plat->UTF8_STRING || targets[i] == XA_STRING)
                XChangeProperty(df_plat->display, request->requestor, targets[i + 1], targets[i], 8, PropModeReplace,
                                (const unsigned char *)df_plat->unixClipboard->data, (int32_t)df_plat->unixClipboard->length);
            else
                targets[i + 1] = None;
        }

        XChangeProperty(df_plat->display, request->requestor, request->property, df_plat->ATOM_PAIR, 32, PropModeReplace, (uint8_t *)targets, (int32_t)count);

        XFlush(df_plat->display);
        XFree(targets);
    } else if (request->target == df_plat->SAVE_TARGETS)
        XChangeProperty(df_plat->display, request->requestor, request->property, 0, 32, PropModeReplace, NULL, 0);
    else {
        int i;
        for (i = 0; i < formatCount; i++) {
            if (request->target != formats[i])
                continue;
            XChangeProperty(df_plat->display, request->requestor, request->property, request->target, 8, PropModeReplace,
                            (uint8_t *)df_plat->unixClipboard->data, (int32_t)df_plat->unixClipboard->length);
        }
    }

    XEvent reply = {SelectionNotify};
    reply.xselection.property = request->property;
    reply.xselection.display = request->display;
    reply.xselection.requestor = request->requestor;
    reply.xselection.selection = request->selection;
    reply.xselection.target = request->target;
    reply.xselection.time = request->time;

    XSendEvent(df_plat->display, request->requestor, False, 0, &reply);
    XFlush(df_plat->display);
}

int32_t DF_XHandleClipboardSelectionHelper(void);

void DF_XHandleEvent(void);

void DF_XHandleEvent(void) {
    static float deltaX = 0.0f;
    static float deltaY = 0.0f;

    XEvent E;
    DF_MEMZERO(&E, sizeof(E));

    XNextEvent(df_plat->display, &E);

    if (E.type != GenericEvent) {
        deltaX = 0.0f;
        deltaY = 0.0f;
    }

    if (E.type == df_plat->xrandrEventBase + RRNotify) {
        df_poll_monitors();
        return;
    }

    switch (E.type) {
    case SelectionRequest:
        DF_XHandleClipboardSelection(&E);
        return;
    case GenericEvent: {
        XGetEventData(df_plat->display, &E.xcookie);
        switch (E.xcookie.evtype) {
        case XI_RawMotion: {
            XIRawEvent *raw = (XIRawEvent *)E.xcookie.data;
            if (raw->valuators.mask_len == 0) {
                XFreeEventData(df_plat->display, &E.xcookie);
                return;
            }

            int32_t index = 0;
            if (XIMaskIsSet(raw->valuators.mask, 0) != 0) {
                deltaX += (float)raw->raw_values[index];
                index += 1;
            }

            if (XIMaskIsSet(raw->valuators.mask, 1) != 0)
                deltaY += (float)raw->raw_values[index];

            df_plat->vectorX = (float)deltaX;
            df_plat->vectorY = (float)deltaY;
            df_raw_motion_callback(df_plat->root, df_plat->vectorX, df_plat->vectorY);
        }
        default:
            break;
        }

        XFreeEventData(df_plat->display, &E.xcookie);
        return;
    }
    }

    DF_Window *win = NULL;
    if (XFindContext(df_plat->display, E.xany.window, df_plat->context, (XPointer *)&win) != 0) {
        return;
    }

    /*
            Repeated key presses are sent as a release followed by another press at the same time.
            We want to convert that into a single key press event with the repeat flag set
    */

    bool keyRepeat = false;

    if (E.type == KeyRelease && XEventsQueued(df_plat->display, QueuedAfterReading)) {
        XEvent NE;
        XPeekEvent(df_plat->display, &NE);
        if (NE.type == KeyPress && E.xkey.time == NE.xkey.time && E.xkey.keycode == NE.xkey.keycode) {
            /* Use the next KeyPress event */
            XNextEvent(df_plat->display, &E);
            keyRepeat = true;
        }
    }

    switch (E.type) {
    case KeyPress: {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG))
            return;
        DF_Key value = (uint8_t)df_key_from_native(E.xkey.keycode);

        XkbStateRec state;
        XkbGetState(df_plat->display, XkbUseCoreKbd, &state);
        DF_KEY_UPDATE_KEY_MODS(win, (state.locked_mods & LockMask), (state.locked_mods & Mod2Mask), (state.locked_mods & Mod3Mask));

        if (win->src.ic && XFilterEvent(&E, None) == False) {
            char buffer[100];
            char *chars = buffer;

            Status status;
            size_t count = (size_t)Xutf8LookupString(win->src.ic, &E.xkey, buffer, sizeof(buffer) - 1, NULL, &status);

            if (status == XBufferOverflow) {
                chars = (char *)DF_ALLOC(count + 1);
                count = (size_t)Xutf8LookupString(win->src.ic, &E.xkey, chars, (int)count, NULL, &status);
            }

            if (status == XLookupChars || status == XLookupBoth) {
                chars[count] = '\0';
                for (size_t index = 0; index < count; DF_KEY_CHAR_CALLBACK(win, df_decode_utf8(&chars[index], &index)))
                    ;
            }

            if (chars != buffer)
                DF_FREE(chars);
        } else {
            Window root = DefaultRootWindow(df_plat->display);
            Window ret_root, ret_child;
            int root_x, root_y, win_x, win_y;
            unsigned int mask;
            XQueryPointer(df_plat->display, root, &ret_root, &ret_child, &root_x, &root_y, &win_x, &win_y, &mask);
            KeySym sym = (KeySym)XkbKeycodeToKeysym(df_plat->display, (KeyCode)E.xkey.keycode, 0, (KeyCode)mask & ShiftMask ? 1 : 0);

            if ((mask & LockMask) && sym >= XK_a && sym <= XK_z)
                sym = (mask & ShiftMask) ? sym + 32 : sym - 32;
            if ((uint8_t)sym != (uint32_t)sym)
                sym = 0;

            DF_KEY_CHAR_CALLBACK(win, (uint8_t)sym);
        }

        DF_KEY_CALLBACK(win, value, win->internal.mod, keyRepeat, true);
        break;
    }
    case KeyRelease: {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG))
            return;

        DF_Key value = (uint8_t)df_key_from_native(E.xkey.keycode);

        XkbStateRec state;
        XkbGetState(df_plat->display, XkbUseCoreKbd, &state);
        DF_KEY_UPDATE_KEY_MODS(win, (state.locked_mods & LockMask), (state.locked_mods & Mod2Mask), (state.locked_mods & Mod3Mask));

        DF_KEY_CALLBACK(win, value, win->internal.mod, false, false);
        break;
    }
    case ButtonPress: {
        bool scroll = false;
        if (E.xbutton.button >= Button4 && E.xbutton.button <= 7) {
            scroll = true;
        }

        float scrollX = 0.0f;
        float scrollY = 0.0f;
        DF_MouseButton value = 0;

        switch (E.xbutton.button) {
        case Button1:
            value = DF_MOUSE_LEFT;
            break;
        case Button2:
            value = DF_MOUSE_MIDDLE;
            break;
        case Button3:
            value = DF_MOUSE_RIGHT;
            break;
        case Button4:
            scrollY = 1.0;
            break;
        case Button5:
            scrollY = -1.0;
            break;
        case 6:
            scrollX = 1.0f;
            break;
        case 7:
            scrollX = -1.0f;
            break;
        default:
            value = (uint8_t)E.xbutton.button - Button1 - 4;
            break;
        }

        if (scroll) {
            DF_MOUSE_ICON_SCROLL_CALLBACK(win, scrollX, scrollY);
            break;
        }

        DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, true);
        break;
    }
    case ButtonRelease: {
        if (E.xbutton.button >= Button4 && E.xbutton.button <= 7)
            break;

        DF_MouseButton value = 0;
        switch (E.xbutton.button) {
        case Button1:
            value = DF_MOUSE_LEFT;
            break;
        case Button2:
            value = DF_MOUSE_MIDDLE;
            break;
        case Button3:
            value = DF_MOUSE_RIGHT;
            break;
        default:
            value = (uint8_t)E.xbutton.button - Button1 - 4;
            break;
        }

        DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, false);
        break;
    }
    case MotionNotify:
        DF_MOUSE_ICON_MOTION_CALLBACK(win, E.xmotion.x, E.xmotion.y);
        break;

    case Expose: {
        DF_WINDOW_REFRESH_CALLBACK(win, E.xexpose.x, E.xexpose.y, E.xexpose.width, E.xexpose.height);

#    ifdef DF_ADVANCED_SMOOTH_RESIZE
        XSyncValue value;
        XSyncIntToValue(&value, (int32_t)win->src.counter_value);
        XSyncSetCounter(df_plat->display, win->src.counter, value);
#    endif
        break;
    }

    case PropertyNotify:
        if (E.xproperty.state != PropertyNewValue)
            break;

        if (E.xproperty.atom == df_plat->WM_STATE) {
            if (df_os_window_is_minimized(win) && !(win->internal.flags & DF_EVENT_WINDOW_MINIMIZED)) {
                DF_WINDOW_MINIMIZED_CALLBACK(win);
                break;
            }
        } else if (E.xproperty.atom == df_plat->_NET_WM_STATE) {
            if (df_os_window_is_maximized(win) && !(win->internal.flags & DF_WINDOW_MAXIMIZE)) {
                DF_WINDOW_MAXIMIZED_CALLBACK(win, win->x, win->y, win->w, win->h);
                break;
            }
        }

        df_os_window_check_mode(win);
        break;
    case MapNotify:
    case UnmapNotify:
        df_os_window_check_mode(win);
        break;
    case ClientMessage: {
        /* if the client closed the window */
        if (E.xclient.data.l[0] == (long)df_plat->WM_DELETE_WINDOW) {
            DF_WINDOW_CLOSE_CALLBACK(win);
            break;
        }
#    ifdef DF_ADVANCED_SMOOTH_RESIZE
        if (E.xclient.message_type == df_plat->WM_PROTOCOLS && (Atom)E.xclient.data.l[0] == df_plat->_NET_WM_SYNC_REQUEST) {
            DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
            win->src.counter_value = 0;
            win->src.counter_value |= E.xclient.data.l[2];
            win->src.counter_value |= (E.xclient.data.l[3] << 32);

            XSyncValue value;
            XSyncIntToValue(&value, (int32_t)win->src.counter_value);
            XSyncSetCounter(df_plat->display, win->src.counter, value);
            break;
        }
#    endif
        if ((win->internal.flags & DF_WINDOW_ALLOW_DND) == 0 || df_plat->x11Version > df_xdnd_version) {
            return;
        }

        int32_t dragX = 0;
        int32_t dragY = 0;

        if (E.xclient.message_type == df_plat->XdndEnter) {
            unsigned long count;
            Atom *formats;
            Atom real_formats[3];
            Bool list = E.xclient.data.l[1] & 1;

            df_plat->x11Source = (Window)E.xclient.data.l[0];
            df_plat->x11Version = E.xclient.data.l[1] >> 24;
            df_plat->x11Format = None;
            if (list) {
                Atom actualType;
                int32_t actualFormat;
                unsigned long bytesAfter;

                XGetWindowProperty(df_plat->display, df_plat->x11Source, df_plat->XdndTypeList, 0, LONG_MAX, False, 4, &actualType, &actualFormat, &count,
                                   &bytesAfter, (uint8_t **)&formats);
            } else {
                count = 0;

                size_t i;
                for (i = 2; i < (2 + 3); i++) {
                    if (E.xclient.data.l[i] != None) {
                        real_formats[count] = (unsigned long int)E.xclient.data.l[i];
                        count += 1;
                    }
                }

                formats = real_formats;
            }

            size_t i;
            for (i = 0; i < count; i++) {
                if (formats[i] == df_plat->XtextUriList)
                    df_plat->x11TransferType = DF_DATA_FILE;
                else if (formats[i] == df_plat->XtextPlain)
                    df_plat->x11TransferType = DF_DATA_TEXT;
                else
                    continue;

                df_plat->x11Format = (int)formats[i];
                break;
            }

            if (list && formats) {
                XFree(formats);
            }

            df_data_drag_callback(win, df_plat->x11TransferType, DF_DND_ACTION_ENTER, dragX, dragY);
        } else if (E.xclient.message_type == df_plat->XdndPosition) {
            const int32_t xabs = (E.xclient.data.l[2] >> 16) & 0xffff;
            const int32_t yabs = (E.xclient.data.l[2]) & 0xffff;
            Window dummy;
            int32_t xpos, ypos;

            XTranslateCoordinates(df_plat->display, XDefaultRootWindow(df_plat->display), win->src.window, xabs, yabs, &xpos, &ypos, &dummy);

            dragX = xpos;
            dragY = ypos;

            DF_MOUSE_ICON_MOTION_CALLBACK(win, xpos, ypos);
            XEvent reply = {ClientMessage};
            reply.xclient.window = df_plat->x11Source;
            reply.xclient.message_type = df_plat->XdndStatus;
            reply.xclient.format = 32;
            reply.xclient.data.l[0] = (long)win->src.window;
            reply.xclient.data.l[2] = 0;
            reply.xclient.data.l[3] = 0;

            if (df_plat->x11Format) {
                reply.xclient.data.l[1] = 1;
                if (df_plat->x11Version >= 2)
                    reply.xclient.data.l[4] = (long)df_plat->XdndActionCopy;
            }

            XSendEvent(df_plat->display, df_plat->x11Source, False, NoEventMask, &reply);
            XFlush(df_plat->display);

            df_data_drag_callback(win, df_plat->x11TransferType, DF_DND_ACTION_MOVE, dragX, dragY);
        } else if (E.xclient.message_type == df_plat->XdndLeave) {
            df_data_drag_callback(win, df_plat->x11TransferType, DF_DND_ACTION_EXIT, dragX, dragY);
        } else if (E.xclient.message_type == df_plat->XdndDrop) {
            if (df_plat->x11Format) {
                Time time = (df_plat->x11Version >= 1) ? (Time)E.xclient.data.l[2] : CurrentTime;
                XConvertSelection(df_plat->display, df_plat->XdndSelection, (Atom)df_plat->x11Format, df_plat->XdndSelection, win->src.window, time);
            } else if (df_plat->x11Version >= 2) {
                XEvent reply = {ClientMessage};
                reply.xclient.window = df_plat->x11Source;
                reply.xclient.message_type = df_plat->XdndFinished;
                reply.xclient.format = 32;
                reply.xclient.data.l[0] = (long)win->src.window;
                reply.xclient.data.l[1] = 0;
                reply.xclient.data.l[2] = None;

                XSendEvent(df_plat->display, df_plat->x11Source, False, NoEventMask, &reply);
                XFlush(df_plat->display);
            }
        }
    } break;
    case SelectionNotify: {
        /* this is only for checking for xdnd drops */
        if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG) || E.xselection.property != df_plat->XdndSelection ||
            !(win->internal.flags & DF_WINDOW_ALLOW_DND))
            return;
        char *data;
        unsigned long result;

        Atom actualType;
        int32_t actualFormat;
        unsigned long bytesAfter;

        XGetWindowProperty(df_plat->display, E.xselection.requestor, E.xselection.property, 0, LONG_MAX, False, E.xselection.target, &actualType, &actualFormat,
                           &result, &bytesAfter, (uint8_t **)&data);

        if (result != 0) {
            df_unix_parse_uri(win, data);

            if (data)
                XFree(data);
        }

        if (df_plat->x11Version >= 2) {
            XEvent reply = {ClientMessage};
            reply.xclient.window = df_plat->x11Source;
            reply.xclient.message_type = df_plat->XdndFinished;
            reply.xclient.format = 32;
            reply.xclient.data.l[0] = (long)win->src.window;
            reply.xclient.data.l[1] = (long int)result;
            reply.xclient.data.l[2] = (long int)df_plat->XdndActionCopy;
            XSendEvent(df_plat->display, df_plat->x11Source, False, NoEventMask, &reply);
            XFlush(df_plat->display);
        }
        break;
    }
    case FocusIn:
        if (win->src.ic)
            XSetICFocus(win->src.ic);
        DF_WINDOW_FOCUS_CALLBACK(win, 1);
        break;
    case FocusOut:
        if (win->src.ic)
            XUnsetICFocus(win->src.ic);
        DF_WINDOW_FOCUS_CALLBACK(win, 0);
        break;
    case EnterNotify: {
        DF_MOUSE_ICON_NOTIFY_CALLBACK(win, E.xcrossing.x, E.xcrossing.y, true);
        break;
    }

    case LeaveNotify: {
        DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, false);
        break;
    }
    case ReparentNotify:
        win->src.parent = E.xreparent.parent;
        break;
    case ConfigureNotify: {
        /* detect resize */
        if (E.xconfigure.width != win->src.w || E.xconfigure.height != win->src.h) {
            df_os_window_check_mode(win);
            win->src.w = E.xconfigure.width;
            win->src.h = E.xconfigure.height;
            DF_WINDOW_RESIZED_CALLBACK(win, E.xconfigure.width, E.xconfigure.height);
        }

        int32_t x = E.xconfigure.x;
        int32_t y = E.xconfigure.y;

        /*
         if the event came from the server and we're not a direct child of the root window then
         we're using local coords which need to be translated into screen coords
        */
        Window root = DefaultRootWindow(df_plat->display);
        if (E.xany.send_event == 0 && win->src.parent != root) {
            Window dummy = 0;
            XTranslateCoordinates(df_plat->display, win->src.parent, root, x, y, &x, &y, &dummy);
        }

        /* detect move */
        if (x != win->src.x || y != win->src.y) {
            win->src.x = x;
            win->src.y = y;
            DF_WINDOW_MOVED_CALLBACK(win, x, y);
        }
        return;
    }
    default:
        break;
    }

    XFlush(df_plat->display);
}

bool DF_FUNC(df_os_window_fetch_size)(DF_Window *win, int32_t *w, int32_t *h) {
    XWindowAttributes attribs;
    XGetWindowAttributes(df_plat->display, win->src.window, &attribs);

    win->w = attribs.width;
    win->h = attribs.height;

    return df_os_window_get_size(win, w, h);
}

void DF_FUNC(df_poll_events)(void) {
    df_reset_prev_state();

    XPending(df_plat->display);
    /* if there is no unread queued events, get a new one */
    while (QLength(df_plat->display)) {
        DF_XHandleEvent();
    }
}

static void DF_FUNC(df_os_window_move_platform)(DF_Window *win, int32_t x, int32_t y) {
    XMoveWindow(df_plat->display, win->src.window, x, y);
}

static void DF_FUNC(df_os_window_resize_platform)(DF_Window *win, int32_t w, int32_t h) {
    if (df_os_window_is_hidden(win) == false) {
        XResizeWindow(df_plat->display, win->src.window, (uint32_t)w, (uint32_t)h);
    }
    if ((win->internal.flags & DF_WINDOW_NO_RESIZE)) {
        XSizeHints sh;
        sh.flags = (1L << 4) | (1L << 5);
        sh.min_width = sh.max_width = (int32_t)w;
        sh.min_height = sh.max_height = (int32_t)h;

        XSetWMSizeHints(df_plat->display, (Drawable)win->src.window, &sh, XA_WM_NORMAL_HINTS);
    }

    return;
}

void DF_FUNC(df_os_window_set_min_size)(DF_Window *win, int32_t w, int32_t h) {
    DF_ASSERT(win != NULL);

    long flags;
    XSizeHints hints;
    DF_MEMZERO(&hints, sizeof(XSizeHints));

    XGetWMNormalHints(df_plat->display, win->src.window, &hints, &flags);

    hints.flags |= PMinSize;

    hints.min_width = (int32_t)w;
    hints.min_height = (int32_t)h;

    XSetWMNormalHints(df_plat->display, win->src.window, &hints);
    return;
}

void DF_FUNC(df_os_window_set_max_size)(DF_Window *win, int32_t w, int32_t h) {
    DF_ASSERT(win != NULL);

    long flags;
    XSizeHints hints;
    DF_MEMZERO(&hints, sizeof(XSizeHints));

    XGetWMNormalHints(df_plat->display, win->src.window, &hints, &flags);

    hints.flags |= PMaxSize;

    hints.max_width = (int32_t)w;
    hints.max_height = (int32_t)h;

    XSetWMNormalHints(df_plat->display, win->src.window, &hints);
    return;
}

void DF_FUNC(df_os_window_set_name)(DF_Window *win, const char *name) {
    DF_ASSERT(win != NULL);
    if (name == NULL)
        name = "\0";

    Xutf8SetWMProperties(df_plat->display, win->src.window, name, name, NULL, 0, NULL, NULL, NULL);
    XStoreName(df_plat->display, win->src.window, name);

    XChangeProperty(df_plat->display, win->src.window, df_plat->_NET_WM_NAME, df_plat->UTF8_STRING, 8, PropModeReplace, (uint8_t *)name,
                    (int)df_unix_stringlen(name));
}

#    ifndef DF_NO_PASSTHROUGH
#    endif /* DF_NO_PASSTHROUGH */

static void DF_FUNC(df_os_window_show_platform)(DF_Window *win) {

    if (df_os_window_is_hidden(win) == false) {
        return;
    }

    XMapWindow(df_plat->display, win->src.window);

    df_wait_for_show_event_x11(win);

    df_os_window_move(win, win->x, win->y);
    df_os_window_resize(win, win->w, win->h);
    return;
}

bool DF_FUNC(df_read_clipboard_ptr)(DF_DataTransferType requestedType, uint8_t *buffer, size_t capacity, DF_DataTransfer *dataTransfer) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    DF_ASSERT(dataTransfer != NULL);

    if (requestedType != DF_DATA_TEXT)
        return false;
    dataTransfer->data = (char *)buffer;

    if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) == df_plat->helperWindow) {
        dataTransfer->length = df_plat->unixClipboard->length;
        if (buffer != NULL && df_plat->unixClipboard->data != NULL) {
            if (df_plat->unixClipboard->length > capacity)
                return false;

            DF_MEMCPY((char *)buffer, df_plat->unixClipboard->data, df_plat->unixClipboard->length);
        }

        dataTransfer->type = DF_DATA_TEXT;
        return true;
    }

    XEvent event;
    int format;
    unsigned long N, size;
    char *data;
    Atom target;

    XConvertSelection(df_plat->display, df_plat->CLIPBOARD, df_plat->UTF8_STRING, df_plat->XSEL_DATA, df_plat->helperWindow, CurrentTime);
    XSync(df_plat->display, 0);
    while (1) {
        XNextEvent(df_plat->display, &event);
        if (event.type != SelectionNotify)
            continue;

        if (event.xselection.selection != df_plat->CLIPBOARD || event.xselection.property == 0)
            return false;
        break;
    }

    XGetWindowProperty(event.xselection.display, event.xselection.requestor, event.xselection.property, 0L, (~0L), 0, AnyPropertyType, &target, &format, &size,
                       &N, (uint8_t **)&data);

    bool ret = true;

    size_t length = size;
    if (data[size - 1] != '\0')
        length += 1;

    if (size > capacity && buffer != NULL)
        ret = false;
    else if ((target == df_plat->UTF8_STRING || target == XA_STRING) && buffer != NULL) {
        DF_MEMCPY(buffer, data, size);
        buffer[length - 1] = '\0';

        XFree(data);
    } else if (buffer != NULL)
        ret = false;

    XDeleteProperty(event.xselection.display, event.xselection.requestor, event.xselection.property);

    dataTransfer->length = length;
    dataTransfer->type = DF_DATA_TEXT;
    return ret;
}

int32_t DF_XHandleClipboardSelectionHelper(void) {
    XEvent event;
    XPending(df_plat->display);

    if (QLength(df_plat->display) || XEventsQueued(df_plat->display, QueuedAlready) + XEventsQueued(df_plat->display, QueuedAfterReading))
        XNextEvent(df_plat->display, &event);
    else
        return 0;

    switch (event.type) {
    case SelectionRequest:
        DF_XHandleClipboardSelection(&event);
        return 0;
    case SelectionNotify:
        if (event.xselection.target == df_plat->SAVE_TARGETS)
            return 0;
        break;
    default:
        break;
    }

    return 0;
}

bool DF_FUNC(df_write_clipboard)(const DF_DataTransfer *data) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

    /* request ownership of the clipboard section and request to convert it, this means its our job to convert it */
    XSetSelectionOwner(df_plat->display, df_plat->CLIPBOARD, df_plat->helperWindow, CurrentTime);
    if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) != df_plat->helperWindow) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_CLIPBOARD, "X11 failed to become owner of clipboard selection");
        return false;
    }

    if (df_plat->unixClipboard) {
        DF_FREE(df_plat->unixClipboard);
        df_plat->unixClipboard = NULL;
    }

    size_t length = data->length;
    if (data->data[data->length - 1] != '\0') {
        length += 1;
    }

    df_plat->unixClipboard = (DF_DataTransfer *)DF_ALLOC(sizeof(DF_DataTransfer) + data->length);
    DF_ASSERT(df_plat->unixClipboard != NULL);

    char *data_ptr = &((char *)(void *)df_plat->unixClipboard)[sizeof(DF_DataTransfer) - 1];
    DF_MEMCPY(data_ptr, data->data, data->length);
    data_ptr[length - 1] = '\0';

    df_plat->unixClipboard->data = (const char *)data_ptr;
    df_plat->unixClipboard->type = DF_DATA_TEXT;
    df_plat->unixClipboard->length = length;
    return true;
}

bool DF_FUNC(df_os_window_is_hidden)(DF_Window *win) {
    DF_ASSERT(win != NULL);
    XWindowAttributes windowAttributes;
    XGetWindowAttributes(df_plat->display, win->src.window, &windowAttributes);

    return (windowAttributes.map_state != IsViewable);
}

bool DF_FUNC(df_os_window_is_minimized)(DF_Window *win) {
    DF_ASSERT(win != NULL);

    Atom actual_type;
    int32_t actual_format;
    unsigned long nitems, bytes_after;
    unsigned char *prop_data;

    int32_t status = XGetWindowProperty(df_plat->display, win->src.window, df_plat->WM_STATE, 0, 2, False, AnyPropertyType, &actual_type, &actual_format,
                                        &nitems, &bytes_after, &prop_data);

    if (status == Success && nitems >= 1 && prop_data == (unsigned char *)IconicState) {
        XFree(prop_data);
        return true;
    }

    if (prop_data != NULL)
        XFree(prop_data);

    XWindowAttributes windowAttributes;
    XGetWindowAttributes(df_plat->display, win->src.window, &windowAttributes);
    return windowAttributes.map_state != IsViewable;
}

bool DF_FUNC(df_os_window_is_maximized)(DF_Window *win) {
    DF_ASSERT(win != NULL);

    Atom actual_type;
    int32_t actual_format;
    unsigned long nitems, bytes_after;
    unsigned char *prop_data;

    int32_t status = XGetWindowProperty(df_plat->display, win->src.window, df_plat->_NET_WM_STATE, 0, 1024, False, XA_ATOM, &actual_type, &actual_format,
                                        &nitems, &bytes_after, &prop_data);

    if (status != Success) {
        if (prop_data != NULL)
            XFree(prop_data);

        return false;
    }

    uint64_t i;
    for (i = 0; i < nitems; i++) {
        if (prop_data[i] == df_plat->_NET_WM_STATE_MAXIMIZED_VERT || prop_data[i] == df_plat->_NET_WM_STATE_MAXIMIZED_HORZ) {
            XFree(prop_data);
            return true;
        }
    }

    if (prop_data != NULL)
        XFree(prop_data);

    return false;
}

void DF_XGetSystemContentDPI(float *dpi);

void DF_XGetSystemContentDPI(float *dpi) {
    if (dpi == NULL)
        return;
    float dpiOutput = 96.0f;

    char *rms = XResourceManagerString(df_plat->display);
    if (rms == NULL)
        return;

    XrmDatabase db = XrmGetStringDatabase(rms);
    if (db == NULL)
        return;

    XrmValue value;
    char *type = NULL;

    if (XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &value) && type && DF_STRNCMP(type, "String", 7) == 0)
        dpiOutput = (float)DF_ATOF(value.addr);
    XrmDestroyDatabase(db);

    if (dpi)
        *dpi = dpiOutput;
}

XRRModeInfo *DF_XGetMode(XRRCrtcInfo *ci, XRRScreenResources *res, RRMode mode, DF_MonitorMode *foundMode);

XRRModeInfo *DF_XGetMode(XRRCrtcInfo *ci, XRRScreenResources *res, RRMode mode, DF_MonitorMode *foundMode) {
    XRRModeInfo *mi = None;
    for (int32_t j = 0; j < res->nmode; j++) {
        if (res->modes[j].id == mode)
            mi = &res->modes[j];
    }

    if (mi == None)
        return NULL;

    if ((mi->modeFlags & RR_Interlace) != 0)
        return NULL;

    foundMode->w = (int32_t)mi->width;
    foundMode->h = (int32_t)mi->height;
    if (ci->rotation == RR_Rotate_90 || ci->rotation == RR_Rotate_270) {
        foundMode->w = (int32_t)mi->height;
        foundMode->h = (int32_t)mi->width;
    } else {
        foundMode->w = (int32_t)mi->width;
        foundMode->h = (int32_t)mi->height;
    }

    df_split_bpp((uint32_t)DefaultDepth(df_plat->display, DefaultScreen(df_plat->display)), foundMode);

    foundMode->src = (void *)mode;

    foundMode->refreshRate = 0;
    if (mi->hTotal == 0 || mi->vTotal == 0)
        return mi;

    uint32_t vTotal = mi->vTotal;

    if (mi->modeFlags & RR_DoubleScan) {
        vTotal *= 2;
    }

    if (mi->modeFlags & RR_Interlace) {
        vTotal /= 2;
    }

    int32_t numerator = (int32_t)mi->dotClock;
    int32_t denominator = (int32_t)(mi->hTotal * vTotal);
    float refreshRate = 0;

    if (denominator <= 0) {
        denominator = 1;
    }

    refreshRate = ((float)numerator / (float)denominator);

    foundMode->refreshRate = DF_ROUNDF((refreshRate * 100)) / 100.0f;
    return mi;
}

void DF_FUNC(df_poll_monitors)(void) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

    Window root = XDefaultRootWindow(df_plat->display);
    XRRScreenResources *res = XRRGetScreenResourcesCurrent(df_plat->display, root);
    if (res == 0) {
        return;
    }

    RROutput primary = XRRGetOutputPrimary(df_plat->display, root);

    for (DF_MonitorNode *node = df_plat->monitors.list.head; node; node = node->next) {
        node->disconnected = true;
    }

    for (int32_t i = 0; i < res->noutput; i++) {
        DF_MonitorNode *node = NULL;
        for (node = df_plat->monitors.list.head; node; node = node->next) {
            if (node->rrOutput == res->outputs[i]) {
                break;
            }
        }

        DF_Monitor monitor;

        XRROutputInfo *info = XRRGetOutputInfo(df_plat->display, res, res->outputs[i]);
        if (info == NULL)
            continue;
        if (info->connection != RR_Connected || info->crtc == None) {
            XRRFreeOutputInfo(info);
            continue;
        }

        XRRCrtcInfo *ci = XRRGetCrtcInfo(df_plat->display, res, info->crtc);

        if (ci == NULL) {
            continue;
        }

        float physW = (float)info->mm_width / 25.4f;
        float physH = (float)info->mm_height / 25.4f;

        DF_STRNCPY(monitor.name, info->name, sizeof(monitor.name) - 1);
        monitor.name[sizeof(monitor.name) - 1] = '\0';

        if (physW > 0.0f && physH > 0.0f) {
            monitor.physW = physW;
            monitor.physH = physH;
        } else {
            monitor.physW = (float)((float)ci->width / 96.f);
            monitor.physH = (float)((float)ci->height / 96.f);
        }

        monitor.x = ci->x;
        monitor.y = ci->y;

        float dpi = 96.0f;
        DF_XGetSystemContentDPI(&dpi);

        monitor.scaleX = dpi / 96.0f;
        monitor.scaleY = dpi / 96.0f;

        monitor.pixelRatio = dpi >= 192.0f ? 2.0f : 1.0f;

        XRRModeInfo *mi = DF_XGetMode(ci, res, ci->mode, &monitor.mode);

        if (mi == NULL) {
            break;
        }

        XRRFreeCrtcInfo(ci);

        RROutput rrOutput = res->outputs[i];
        RRCrtc crtc = info->crtc;

        XRRFreeOutputInfo(info);
        info = NULL;

        if (node) {
            node->disconnected = false;
            if (node->rrOutput == primary) {
                df_plat->monitors.primary = node;
            }

            continue;
        } else {
            node = df_monitors_add(&monitor);
            if (node == NULL)
                break;

            node->rrOutput = rrOutput;
            node->crtc = crtc;

            if (node->rrOutput == primary) {
                df_plat->monitors.primary = node;
            }

            df_monitor_callback(df_plat->root, &node->mon, true);
        }
    }

    XRRFreeScreenResources(res);

    df_monitors_refresh();
}

static void DF_FUNC(df_monitor_node_free)(DF_MonitorNode *node) {
    DF_ASSERT(node);
}

size_t DF_FUNC(df_monitor_get_modes_ptr)(DF_Monitor *monitor, DF_MonitorMode **modes) {
    DF_ASSERT(monitor != NULL);
    size_t count = 0;

    XRRScreenResources *res = XRRGetScreenResourcesCurrent(df_plat->display, DefaultRootWindow(df_plat->display));
    if (res == NULL)
        return 0;

    XRRCrtcInfo *ci = XRRGetCrtcInfo(df_plat->display, res, monitor->node->crtc);
    XRROutputInfo *oi = XRRGetOutputInfo(df_plat->display, res, monitor->node->rrOutput);
    count = (size_t)oi->nmode;

    int i;
    for (i = 0; modes && i < oi->nmode; i++) {
        XRRModeInfo *mi = DF_XGetMode(ci, res, oi->modes[i], &((*modes)[i]));
        DF_UNUSED(mi);
    }

    XRRFreeOutputInfo(oi);
    XRRFreeCrtcInfo(ci);
    XRRFreeScreenResources(res);

    return count;
}

DF_Monitor *DF_FUNC(df_os_window_get_monitor)(DF_Window *win) {
    DF_ASSERT(win != NULL);

    XWindowAttributes attrs;
    if (!XGetWindowAttributes(df_plat->display, win->src.window, &attrs)) {
        return NULL;
    }

    for (DF_MonitorNode *node = df_plat->monitors.list.head; node; node = node->next) {
        if ((attrs.x < node->mon.x + node->mon.mode.w) && (attrs.x + attrs.width > node->mon.x) && (attrs.y < node->mon.y + node->mon.mode.h) &&
            (attrs.y + attrs.height > node->mon.y))
            return &node->mon;
    }

    return &df_plat->monitors.list.head->mon;
}

#    ifdef DF_OPENGL
bool DF_FUNC(df_create_context_ptr_open_gl)(DF_GlContext *context, DF_GlHints *hints) {
    DF_ASSERT(df_plat);
    DF_ASSERT(context);
    DF_ASSERT(hints);

    /* for checking extensions later */
    const char sRGBARBstr[] = "GLX_ARB_framebuffer_sRGB";
    const char sRGBEXTstr[] = "GLX_EXT_framebuffer_sRGB";
    const char noErorrStr[] = "GLX_ARB_create_context_no_error";
    const char flushStr[] = "GLX_ARB_context_flush_control";
    const char robustStr[] = "GLX_ARB_create_context_robustness";

    /*  This is required so that way the user can create their own OpenGL context after df_os_window_create is used */
    bool transparent = (hints->depth == 32);

    /* start by creating a GLX config / X11 Viusal */
    XVisualInfo visual;
    GLXFBConfig bestFbc;

    int32_t visual_attribs[40];
    df_attrib_stack stack;
    df_attrib_stack_init(&stack, visual_attribs, 40);
    df_attrib_stack_push_attribs(&stack, GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR);
    df_attrib_stack_push_attribs(&stack, GLX_X_RENDERABLE, 1);
    df_attrib_stack_push_attribs(&stack, GLX_RENDER_TYPE, GLX_RGBA_BIT);
    df_attrib_stack_push_attribs(&stack, GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT);
    df_attrib_stack_push_attribs(&stack, GLX_DOUBLEBUFFER, 1);
    df_attrib_stack_push_attribs(&stack, GLX_ALPHA_SIZE, hints->alpha);
    df_attrib_stack_push_attribs(&stack, GLX_DEPTH_SIZE, hints->depth);
    df_attrib_stack_push_attribs(&stack, GLX_STENCIL_SIZE, hints->stencil);
    df_attrib_stack_push_attribs(&stack, GLX_STEREO, hints->stereo);
    df_attrib_stack_push_attribs(&stack, GLX_AUX_BUFFERS, hints->auxBuffers);
    df_attrib_stack_push_attribs(&stack, GLX_RED_SIZE, hints->red);
    df_attrib_stack_push_attribs(&stack, GLX_GREEN_SIZE, hints->green);
    df_attrib_stack_push_attribs(&stack, GLX_BLUE_SIZE, hints->blue);
    df_attrib_stack_push_attribs(&stack, GLX_ACCUM_RED_SIZE, hints->accumRed);
    df_attrib_stack_push_attribs(&stack, GLX_ACCUM_GREEN_SIZE, hints->accumGreen);
    df_attrib_stack_push_attribs(&stack, GLX_ACCUM_BLUE_SIZE, hints->accumBlue);
    df_attrib_stack_push_attribs(&stack, GLX_ACCUM_ALPHA_SIZE, hints->accumAlpha);

    if (hints->sRGB) {
        if (df_extension_supported_platform_open_gl(sRGBARBstr, sizeof(sRGBARBstr)))
            df_attrib_stack_push_attribs(&stack, GLX_FRAMEBUFFER_SRGB_CAPABLE_ARB, hints->sRGB);
        if (df_extension_supported_platform_open_gl(sRGBEXTstr, sizeof(sRGBEXTstr)))
            df_attrib_stack_push_attribs(&stack, GLX_FRAMEBUFFER_SRGB_CAPABLE_EXT, hints->sRGB);
    }

    df_attrib_stack_push_attribs(&stack, 0, 0);

    /* find the configs */
    int32_t fbcount;
    GLXFBConfig *fbc = DF_GL_X_CHOOSE_FB_CONFIG(df_plat->display, DefaultScreen(df_plat->display), visual_attribs, &fbcount);
    if (fbc == NULL)
        return false;

    int32_t best_fbc = -1;
    int32_t best_depth = 0;
    int32_t best_samples = 0;

    if (fbcount == 0) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to find any valid GLX visual configs.");
        return false;
    }

    /* search through all found configs to find the best match */
    int32_t i;
    for (i = 0; i < fbcount; i++) {
        XVisualInfo *vi = DF_GL_X_GET_VISUAL_FROM_FB_CONFIG(df_plat->display, fbc[i]);
        if (vi == NULL)
            continue;

        int32_t samp_buf, samples;
        DF_GL_X_GET_FB_CONFIG_ATTRIB(df_plat->display, fbc[i], GLX_SAMPLE_BUFFERS, &samp_buf);
        DF_GL_X_GET_FB_CONFIG_ATTRIB(df_plat->display, fbc[i], GLX_SAMPLES, &samples);

        if (best_fbc == -1)
            best_fbc = i;
        if ((!(transparent) || vi->depth == 32) && best_depth == 0) {
            best_fbc = i;
            best_depth = vi->depth;
        }
        if ((!(transparent) || vi->depth == 32) && samples <= hints->samples && samples > best_samples) {
            best_fbc = i;
            best_depth = vi->depth;
            best_samples = samples;
        }
        XFree(vi);
    }

    if (best_fbc == -1) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to get a valid GLX visual.");
        return false;
    }

    /* we found a config */
    bestFbc = fbc[best_fbc];
    context->config = bestFbc;

    if (best_samples < hints->samples)
        df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "Failed to load a matching sample count.");

    XFree(fbc);

    /* create the actual OpenGL context  */
    int32_t context_attribs[40];
    df_attrib_stack_init(&stack, context_attribs, 40);

    int32_t mask = 0;
    int32_t flags = 0;

    switch (hints->profile) {
    case DF_GL_ES:
        mask |= GLX_CONTEXT_ES_PROFILE_BIT_EXT;
        break;
    case DF_GL_COMPATIBILITY:
        mask |= GLX_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB;
        break;
    case DF_GL_CORE:
        mask |= GLX_CONTEXT_CORE_PROFILE_BIT_ARB;
        break;
    default:
        mask |= GLX_CONTEXT_CORE_PROFILE_BIT_ARB;
        break;
    }

    df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_PROFILE_MASK_ARB, mask);

    if (hints->profile == DF_GL_FORWARD_COMPATIBILITY)
        flags |= GLX_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;
    if (hints->debug)
        flags |= GLX_CONTEXT_DEBUG_BIT_ARB;
    if (hints->robustness && df_extension_supported_platform_open_gl(robustStr, sizeof(robustStr)))
        flags |= GLX_CONTEXT_ROBUST_ACCESS_BIT_ARB;
    if (flags) {
        df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_FLAGS_ARB, flags);
    }

    if (hints->minor || hints->major) {
        df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_MAJOR_VERSION_ARB, hints->major);
        df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_MINOR_VERSION_ARB, hints->minor);
    }

    if (df_extension_supported_platform_open_gl(flushStr, sizeof(flushStr))) {
        if (hints->releaseBehavior == DF_GL_RELEASE_FLUSH) {
            df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_RELEASE_BEHAVIOR_ARB, GLX_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB);
        } else if (hints->releaseBehavior == DF_GL_RELEASE_NONE) {
            df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_RELEASE_BEHAVIOR_ARB, GLX_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB);
        }
    }

    if (df_extension_supported_platform_open_gl(noErorrStr, sizeof(noErorrStr))) {
        df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_OPENGL_NO_ERROR_ARB, hints->noError);
    }

    df_attrib_stack_push_attribs(&stack, 0, 0);

    /*  create the context */
    GLXContext ctx = NULL;
    if (hints->share) {
        ctx = hints->share->ctx;
    }

    if (DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT,
                          "Failed to load proc address 'glXCreateContextAttribsARB', loading a generic OpenGL context.");
        context->ctx = DF_GL_X_CREATE_CONTEXT(df_plat->display, &visual, ctx, True);
    } else {
        df_plat->x11Error = NULL;
        context->ctx = DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB(df_plat->display, bestFbc, ctx, True, context_attribs);
        if (df_plat->x11Error || context->ctx == NULL) {
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to create an OpenGL context with AttribsARB, loading a generic OpenGL context.");
            context->ctx = DF_GL_X_CREATE_CONTEXT(df_plat->display, &visual, ctx, True);
        }
    }

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context initalized.");
    return true;
}

void DF_FUNC(df_delete_context_ptr_open_gl)(DF_GlContext *ctx) {
    DF_GL_X_DESTROY_CONTEXT(df_plat->display, ctx->ctx);
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

bool DF_FUNC(df_os_window_set_context_open_gl)(DF_Window *win, DF_GlContext *context) {
    DF_ASSERT(win);

    if (context == NULL && win->src.ctx.native != NULL) {
#        ifndef DF_NO_GLXWINDOW
        if (win->src.ctx.native->window != win->src.window) {
            DF_GL_X_DESTROY_WINDOW(df_plat->display, win->src.ctx.native->window);
        }
#        endif

        win->src.ctx.native = NULL;
        df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
        return true;
    }

    /* basic DF int */
    win->src.ctx.native = context;
    win->src.gfxType = df_gfx_native_open_gl;

    /*  This is required so that way the user can create their own OpenGL context after df_os_window_create is used */
    bool showWindow = false;

    char *name = NULL;
    if (win->src.window) {
        showWindow = (df_os_window_is_minimized(win) == false);
        name = DF_XGetWindowName(win->src.window);
        df_os_window_close_platform(win);
    }

    XVisualInfo *vi = DF_GL_X_GET_VISUAL_FROM_FB_CONFIG(df_plat->display, (GLXFBConfig)context->config);

    /* use the visual to create a new window */
    if (DF_XCreateWindow(*vi, name ? name : "", win->internal.flags, win) == false)
        return false;
    if (name != NULL)
        XFree(name);

    if (showWindow) {
        df_os_window_show(win);
    }

#        ifndef DF_NO_GLXWINDOW
    win->src.ctx.native->window = DF_GL_X_CREATE_WINDOW(df_plat->display, (GLXFBConfig)context->config, win->src.window, NULL);
#        else
    win->src.ctx.native->window = win->src.window;
#        endif

    DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext)win->src.ctx.native->ctx);
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");

    df_os_window_swap_interval_open_gl(win, 0);

    return true;
}

bool DF_FUNC(df_extension_supported_platform_open_gl)(const char *extension, size_t len) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    const char *extensions = DF_GL_X_QUERY_EXTENSIONS_STRING(df_plat->display, XDefaultScreen(df_plat->display));
    return (extensions != NULL) && df_extension_supported_str(extensions, extension, len);
}

df_proc DF_FUNC(df_get_proc_address_open_gl)(const char *procname) {
    return df_plat->glGetProcAddress((const char *)procname);
}

void DF_FUNC(df_os_window_make_current_context_open_gl)(DF_Window *win) {
    if (win)
        DF_ASSERT(win->src.ctx.native);
    if (win == NULL)
        DF_GL_X_MAKE_CURRENT(NULL, (Drawable)NULL, (GLXContext)NULL);
    else
        DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext)win->src.ctx.native->ctx);
    return;
}

void *DF_FUNC(df_get_current_context_open_gl)(void) {
    return DF_GL_X_GET_CURRENT_CONTEXT();
}

void *DF_FUNC(df_get_current_surface_open_gl)(void) {
    return DF_GL_X_GET_CURRENT_DRAWABLE();
}

void DF_FUNC(df_os_window_swap_buffers_open_gl)(DF_Window *win) {
    DF_ASSERT(win->src.ctx.native);
    DF_GL_X_SWAP_BUFFERS(df_plat->display, win->src.ctx.native->window);
}

void DF_FUNC(df_os_window_swap_interval_open_gl)(DF_Window *win, int32_t swapInterval) {
    DF_ASSERT(win != NULL);
    if (DF_GL_X_SWAP_INTERVAL_EXT) {
        DF_GL_X_SWAP_INTERVAL_EXT(df_plat->display, win->src.ctx.native->window, swapInterval);
    } else if (df_glx_mesa_swap_control || df_glx_sgi_swap_control) {
        void *ctx = df_get_current_context_open_gl();
        void *surf = df_get_current_surface_open_gl();
        if (ctx != win->src.ctx.native->ctx || (Drawable)surf != win->src.ctx.native->window)
            DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext)win->src.ctx.native->ctx);

        if (df_glx_mesa_swap_control)
            df_glx_mesa_swap_control(swapInterval);
        else if (df_glx_sgi_swap_control) {
            if (swapInterval > 0) {
                df_glx_sgi_swap_control(swapInterval);
            } else {
                df_debug_callback(DF_DEBUG_WARNING, DF_ERR_OPEN_GL_CONTEXT, "Failed to disable swap interval, not supported with GLX_SGI_swap_control");
            }
        }

        if (ctx != win->src.ctx.native->ctx || (Drawable)surf != win->src.ctx.native->window)
            DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)surf, (GLXContext)ctx);
    } else {
        df_debug_callback(DF_DEBUG_WARNING, DF_ERR_OPEN_GL_CONTEXT, "Failed to load swap interval function");
    }
}
#    endif /* DF_OPENGL */

int32_t DF_INIT_PLATFORM_X11(const char *className, DF_InitFlags flags) {
    df_plat->className = className;
    DF_UNUSED(flags);

#    ifdef DF_USE_XDL
    XDL_init();
#    endif

    XInitThreads(); /*!< init X11 threading */
    df_plat->display = XOpenDisplay(0);

#    ifdef df_x11_debug
    XSynchronize(df_plat->display, True);
#    endif

    if (df_plat->display == NULL)
        return -1;

#    define df_load_atom(name) df_plat->name = XInternAtom(df_plat->display, #name, False)
    df_load_atom(_NET_CURRENT_DESKTOP);
    df_load_atom(_NET_WM_STATE_MAXIMIZED_VERT);
    df_load_atom(_NET_WM_STATE_MAXIMIZED_HORZ);
    df_load_atom(_NET_WM_BYPASS_COMPOSITOR);
    df_load_atom(_NET_WM_STATE);
    df_load_atom(_NET_WM_STATE_MAXIMIZED_VERT);
    df_load_atom(_NET_WM_STATE_MAXIMIZED_HORZ);
    df_load_atom(_MOTIF_WM_HINTS);
    df_load_atom(WM_DELETE_WINDOW);
    df_load_atom(_NET_WM_SYNC_REQUEST_COUNTER);
    df_load_atom(_NET_WM_SYNC_REQUEST);
    df_load_atom(ATOM_PAIR);
    df_load_atom(MULTIPLE);
    df_load_atom(TARGETS);
    df_load_atom(SAVE_TARGETS);
    df_load_atom(UTF8_STRING);
    df_load_atom(XdndAware);
    df_load_atom(XdndTypeList);
    df_load_atom(XdndSelection);
    df_load_atom(XdndEnter);
    df_load_atom(XdndPosition);
    df_load_atom(XdndStatus);
    df_load_atom(XdndLeave);
    df_load_atom(XdndDrop);
    df_load_atom(XdndFinished);
    df_load_atom(XdndActionCopy);
    df_load_atom(_NET_WM_SYNC_REQUEST);
    df_load_atom(WM_PROTOCOLS);
    df_load_atom(WM_STATE);
    df_load_atom(_NET_WM_STATE);
    df_load_atom(_NET_WM_STATE_FULLSCREEN);
    df_load_atom(_NET_WM_STATE_ABOVE);
    df_load_atom(NET_WM_WINDOW_OPACITY);
    df_load_atom(_NET_WM_STATE);
    df_load_atom(_NET_WM_STATE_ABOVE);
    df_load_atom(_NET_WM_NAME);
    df_load_atom(_NET_WM_ICON);
    df_load_atom(UTF8_STRING);
    df_load_atom(XSEL_DATA);
    df_load_atom(UTF8_STRING);
    df_load_atom(CLIPBOARD);
    df_load_atom(CLIPBOARD_MANAGER);
    df_load_atom(XtextUriList);
    df_load_atom(XtextPlain);
#    undef df_load_atom

    df_plat->context = XUniqueContext();
    if (df_plat->context == 0)
        return -1;

    XSetWindowAttributes wa;
    DF_MEMZERO(&wa, sizeof(wa));
    wa.event_mask = PropertyChangeMask;
    df_plat->helperWindow = XCreateWindow(df_plat->display, XDefaultRootWindow(df_plat->display), 0, 0, 1, 1, 0, 0, InputOnly,
                                          DefaultVisual(df_plat->display, DefaultScreen(df_plat->display)), CWEventMask, &wa);

    if (df_plat->helperWindow == 0)
        return -1;

#    if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
#        if defined(__CYGWIN__)
    df_load_library(X11Cursorhandle, "libXcursor-1.so");
#        elif defined(__OpenBSD__) || defined(__NetBSD__)
    df_load_library(X11Cursorhandle, "libXcursor.so");
#        else
    df_load_library(X11Cursorhandle, "libXcursor.so.1");
#        endif
    df_proc_def(X11Cursorhandle, XcursorImageCreate);
    df_proc_def(X11Cursorhandle, XcursorImageDestroy);
    df_proc_def(X11Cursorhandle, XcursorImageLoadCursor);
#    endif

#    if !defined(DF_NO_X11_XI_PRELOAD)
#        if defined(__CYGWIN__)
    df_load_library(X11Xihandle, "libXi-6.so");
#        elif defined(__OpenBSD__) || defined(__NetBSD__)
    df_load_library(X11Xihandle, "libXi.so");
#        else
    df_load_library(X11Xihandle, "libXi.so.6");
#        endif
    df_proc_def(X11Xihandle, XISelectEvents);
#    endif

#    if !defined(DF_NO_X11_EXT_PRELOAD)
#        if defined(__CYGWIN__)
    df_load_library(X11XEXThandle, "libXext-6.so");
#        elif defined(__OpenBSD__) || defined(__NetBSD__)
    df_load_library(X11XEXThandle, "libXext.so");
#        else
    df_load_library(X11XEXThandle, "libXext.so.6");
#        endif
    df_proc_def(X11XEXThandle, XSyncCreateCounter);
    df_proc_def(X11XEXThandle, XSyncIntToValue);
    df_proc_def(X11XEXThandle, XSyncSetCounter);
    df_proc_def(X11XEXThandle, XShapeCombineRegion);
    df_proc_def(X11XEXThandle, XShapeCombineMask);
#    endif

    df_plat->unixClipboard = NULL;

    XkbComponentNamesRec rec;
    XkbDescPtr desc = XkbGetMap(df_plat->display, 0, XkbUseCoreKbd);
    XkbDescPtr evdesc;
    XSetErrorHandler(DF_XErrorHandler);
    XSync(df_plat->display, False);

    uint8_t old[256];

    XkbGetNames(df_plat->display, XkbKeyNamesMask, desc);

    DF_MEMZERO(&rec, sizeof(rec));
    char evdev[] = "evdev";
    rec.keycodes = evdev;
    evdesc = XkbGetKeyboardByName(df_plat->display, XkbUseCoreKbd, &rec, XkbGBN_KeyNamesMask, XkbGBN_KeyNamesMask, False);
    /* memo: DF_KEY_CODES[x11 keycode] = DF key code */
    if (evdesc != NULL && desc != NULL) {
        int i, j;
        for (i = 0; i < (int)sizeof(old); i++) {
            old[i] = df_plat->keycodes[i];
            df_plat->keycodes[i] = 0;
        }
        for (i = evdesc->min_key_code; i <= evdesc->max_key_code; i++) {
            for (j = desc->min_key_code; j <= desc->max_key_code; j++) {
                if (DF_STRNCMP(evdesc->names->keys[i].name, desc->names->keys[j].name, XkbKeyNameLength) == 0) {
                    df_plat->keycodes[j] = old[i];
                    break;
                }
            }
        }
        XkbFreeKeyboard(desc, 0, True);
        XkbFreeKeyboard(evdesc, 0, True);
    }

    XSetLocaleModifiers("");
    XRegisterIMInstantiateCallback(df_plat->display, NULL, NULL, NULL, df_x11_im_init_callback, NULL);

    int32_t errorBase;
    if (XRRQueryExtension(df_plat->display, &df_plat->xrandrEventBase, &errorBase)) {
        XRRSelectInput(df_plat->display, RootWindow(df_plat->display, DefaultScreen(df_plat->display)), RROutputChangeNotifyMask);
    }

    return 0;
}

static void df_deinit_platform_x11(void) {
    if (df_plat->display != NULL) {
        /* to save the clipboard on the x server after the window is closed */
        if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) == df_plat->helperWindow) {
            XConvertSelection(df_plat->display, df_plat->CLIPBOARD_MANAGER, df_plat->SAVE_TARGETS, None, df_plat->helperWindow, CurrentTime);
            while (DF_XHandleClipboardSelectionHelper())
                ;
        }

        XUnregisterIMInstantiateCallback(df_plat->display, NULL, NULL, NULL, df_x11_im_init_callback, NULL);
    }

    if (df_plat->im) {
        XCloseIM(df_plat->im);
        df_plat->im = NULL;
    }

    if (df_plat->unixClipboard) {
        DF_FREE(df_plat->unixClipboard);
        df_plat->unixClipboard = NULL;
    }

    if (df_plat->helperWindow)
        XDestroyWindow(df_plat->display, (Drawable)df_plat->helperWindow); /*!< close the window */

    if (df_plat->display)
        XCloseDisplay(df_plat->display); /*!< kill connection to the x server */
    df_plat->display = NULL;

#    if !defined(DF_NO_X11_CURSOR_PRELOAD) && !defined(DF_NO_X11_CURSOR)
    df_free_library(X11Cursorhandle);
#    endif
#    if !defined(DF_NO_X11_XI_PRELOAD)
    df_free_library(X11Xihandle);
#    endif

#    ifdef DF_USE_XDL
    XDL_close();
#    endif

#    if !defined(DF_NO_X11_EXT_PRELOAD)
    df_free_library(X11XEXThandle);
#    endif
}

static void DF_FUNC(df_os_window_close_platform)(DF_Window *win) {
    if (win->src.ic) {
        XDestroyIC(win->src.ic);
        win->src.ic = NULL;
    }

    XFreeGC(df_plat->display, win->src.gc);
    XDeleteContext(df_plat->display, win->src.window, df_plat->context);
    XDestroyWindow(df_plat->display, (Drawable)win->src.window); /*!< close the window */
    return;
}

#endif
/*
        End of *nix
*/

/*

        Start of Windows defines


*/

#ifdef DF_WINDOWS
#    ifndef OCR_NORMAL
#        define OCR_NORMAL 32512
#        define OCR_IBEAM 32513
#        define OCR_WAIT 32514
#        define OCR_CROSS 32515
#        define OCR_UP 32516
#        define OCR_SIZENWSE 32642
#        define OCR_SIZENESW 32643
#        define OCR_SIZEWE 32644
#        define OCR_SIZENS 32645
#        define OCR_SIZEALL 32646
#        define OCR_NO 32648
#        define OCR_HAND 32649
#        define OCR_APPSTARTING 32650
#    endif

#    include <locale.h>
#    include <shellapi.h>
#    include <shellscalingapi.h>
#    include <wchar.h>
#    include <windowsx.h>
#    include <winuser.h>

#    ifndef WM_DPICHANGED
#        define WM_DPICHANGED 0x02E0
#    endif

#    define df_load_library(x, lib)                                                                                                                            \
        if (x == NULL) {                                                                                                                                       \
            x = LoadLibraryA(lib);                                                                                                                             \
            DF_ASSERT(x != NULL);                                                                                                                              \
        }
#    define df_proc_def(proc, name)                                                                                                                            \
        if (name##SRC == NULL && proc != NULL) {                                                                                                               \
            name##SRC = (PFN_##name)(df_proc)GetProcAddress((proc), (#name));                                                                                  \
            DF_ASSERT(name##SRC != NULL);                                                                                                                      \
        }

HMODULE df_shcore_dll = NULL;
typedef HRESULT(WINAPI *PFN_GetDpiForMonitor)(HMONITOR, MONITOR_DPI_TYPE, UINT *, UINT *);
PFN_GetDpiForMonitor GetDpiForMonitorSRC = NULL;
#    define GetDpiForMonitor GetDpiForMonitorSRC

HMODULE df_winmm_dll = NULL;
typedef uint32_t(WINAPI *PFN_timeBeginPeriod)(uint32_t);
typedef PFN_timeBeginPeriod PFN_timeEndPeriod;
PFN_timeBeginPeriod timeBeginPeriodSRC, timeEndPeriodSRC;
#    define timeBeginPeriod timeBeginPeriodSRC
#    define timeEndPeriod timeEndPeriodSRC

HMODULE df_dwm_dll = NULL;

typedef struct {
    DWORD dwFlags;
    int fEnable;
    HRGN hRgnBlur;
    int fTransitionOnMaximized;
} df_dwm_blurbehind;

typedef HRESULT(WINAPI *PFN_DwmEnableBlurBehindWindow)(HWND, const df_dwm_blurbehind *);
PFN_DwmEnableBlurBehindWindow DwmEnableBlurBehindWindowSRC = NULL;

typedef HRESULT(WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
PFN_DwmSetWindowAttribute DwmSetWindowAttributeSRC = NULL;

/* effective chrome mask: the stored mask minus the elements a
   resize-locked window must not offer (sizing frame, maximize) */
static DF_Chrome df_winapi_effective_chrome(DF_Window *win, DF_WindowFlags flags);

static DF_Chrome df_winapi_effective_chrome(DF_Window *win, DF_WindowFlags flags) {
    DF_Chrome chrome = win->internal.chrome;
    if (flags & DF_WINDOW_NO_RESIZE)
        chrome = (DF_Chrome)(chrome & (uint32_t)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));
    return chrome;
}

static DWORD df_winapi_window_get_style(DF_Window *win, DF_WindowFlags flags);

static DWORD df_winapi_window_get_style(DF_Window *win, DF_WindowFlags flags) {
    DWORD style = WS_CLIPSIBLINGS | WS_CLIPCHILDREN;

    DF_Chrome chrome = df_winapi_effective_chrome(win, flags);
    if ((chrome & DF_CHROME_DECOR) == 0) {
        /* fully chromeless */
        style |= WS_POPUP;
    } else {
        if (chrome & DF_CHROME_CAPTION)
            style |= WS_CAPTION;
        if (chrome & DF_CHROME_FRAME)
            style |= WS_THICKFRAME;
        if (chrome & DF_CHROME_MINIMIZE)
            style |= WS_MINIMIZEBOX;
        if (chrome & DF_CHROME_MAXIMIZE)
            style |= WS_MAXIMIZEBOX;
        if (chrome & DF_CHROME_CLOSE)
            style |= WS_SYSMENU;
    }

    return style;
}

static DWORD df_winapi_window_get_ex_style(DF_Window *win, DF_WindowFlags flags);

static DWORD df_winapi_window_get_ex_style(DF_Window *win, DF_WindowFlags flags) {
    DWORD style = 0;
    DF_Chrome chrome = df_winapi_effective_chrome(win, flags);

    /* a window without the taskbar chrome bit becomes a tool window:
       no taskbar button and no alt-tab entry */
    if (chrome & DF_CHROME_TASKBAR)
        style |= WS_EX_APPWINDOW;
    else
        style |= WS_EX_TOOLWINDOW;

    return style;
}

static int32_t df_create_utf8_from_wide_string_win32(const WCHAR *source, char *out, size_t max);

static int32_t df_create_utf8_from_wide_string_win32(const WCHAR *source, char *output, size_t max) {
    DF_ASSERT(source != NULL);

    int32_t size = WideCharToMultiByte(CP_UTF8, 0, source, -1, NULL, 0, NULL, NULL);
    if (!size) {
        return false;
    }

    if (output == NULL || max == 0) {
        return size;
    }

    if ((size_t)size > max)
        size = (int32_t)max;

    if (!WideCharToMultiByte(CP_UTF8, 0, source, -1, output, size, NULL, NULL)) {
        return false;
    }

    return size;
}

#    ifdef DF_OPENGL
#        define WGL_ACCELERATION_ARB 0x2003
#        define WGL_FULL_ACCELERATION_ARB 0x2027
#        define WGL_DRAW_TO_WINDOW_ARB 0x2001
#        define WGL_PIXEL_TYPE_ARB 0x2013
#        define WGL_TYPE_RGBA_ARB 0x202b
#        define WGL_SUPPORT_OPENGL_ARB 0x2010
#        define WGL_COLOR_BITS_ARB 0x2014
#        define WGL_DOUBLE_BUFFER_ARB 0x2011
#        define WGL_ALPHA_BITS_ARB 0x201b
#        define WGL_DEPTH_BITS_ARB 0x2022
#        define WGL_STENCIL_BITS_ARB 0x2023
#        define WGL_STEREO_ARB 0x2012
#        define WGL_AUX_BUFFERS_ARB 0x2024
#        define WGL_RED_BITS_ARB 0x2015
#        define WGL_GREEN_BITS_ARB 0x2017
#        define WGL_BLUE_BITS_ARB 0x2019
#        define WGL_ACCUM_RED_BITS_ARB 0x201e
#        define WGL_ACCUM_GREEN_BITS_ARB 0x201f
#        define WGL_ACCUM_BLUE_BITS_ARB 0x2020
#        define WGL_ACCUM_ALPHA_BITS_ARB 0x2021
#        define WGL_COLORSPACE_SRGB_EXT 0x3089
#        define WGL_SAMPLE_BUFFERS_ARB 0x2041
#        define WGL_SAMPLES_ARB 0x2042
#        define WGL_CONTEXT_OPENGL_NO_ERROR_ARB 0x31b3
#        define WGL_CONTEXT_RELEASE_BEHAVIOR_ARB 0x2097
#        define WGL_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB 0x0000
#        define WGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB 0x2098
#        define WGL_CONTEXT_FLAGS_ARB 0x2094
#        define WGL_ACCESS_READ_WRITE_NV 0x00000001
#        define WGL_CONTEXT_ES_PROFILE_BIT_EXT 0x00000004
#        define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#        define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#        define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB 0x00000002
#        define WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 0x00000002
#        define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#        define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#        define WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB 0x20A9
#        define WGL_CONTEXT_RELEASE_BEHAVIOR_ARB 0x2097
#        define WGL_CONTEXT_DEBUG_BIT_ARB 0x00000001
#        define WGL_CONTEXT_ROBUST_ACCESS_BIT_ARB 0x00000004

typedef int (*df_wgl_get_swap_interval_ext_proc)(void);
typedef HGLRC(WINAPI *df_wgl_create_context_attribs_arb_proc)(HDC hdc, HGLRC hglrc, const int *attribList);
typedef HGLRC(WINAPI *df_wgl_create_context_proc)(HDC);
typedef BOOL(WINAPI *df_wgl_delete_context_proc)(HGLRC);
typedef PROC(WINAPI *df_wgl_get_proc_address_proc)(LPCSTR);
typedef BOOL(WINAPI *df_wgl_make_current_proc)(HDC, HGLRC);
typedef HGLRC(WINAPI *df_wgl_get_current_context_proc)(void);
typedef HDC(WINAPI *df_wgl_get_current_dc_proc)(void);
typedef BOOL(WINAPI *df_wgl_share_lists_proc)(HGLRC, HGLRC);
typedef HRESULT(APIENTRY *df_wgl_choose_pixel_format_arb_proc)(HDC hdc, const int *piAttribIList, const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats,
                                                               UINT *nNumFormats);
typedef BOOL(APIENTRY *df_wgl_swap_interval_ext_proc)(int interval);

df_wgl_create_context_proc df_wgl_create_context;
df_wgl_delete_context_proc df_wgl_delete_context;
df_wgl_make_current_proc df_wgl_make_current;
df_wgl_get_current_dc_proc df_wgl_get_current_dc;
df_wgl_get_current_context_proc df_wgl_get_current_context;
df_wgl_share_lists_proc df_wgl_share_lists;
df_wgl_create_context_attribs_arb_proc df_wgl_create_context_attribs_arb;
df_wgl_get_swap_interval_ext_proc df_wgl_get_swap_interval_ext;
df_wgl_choose_pixel_format_arb_proc df_wgl_choose_pixel_format_arb;
df_wgl_swap_interval_ext_proc df_wgl_swap_interval_ext;

bool df_load_gl(void) {
    DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
    if (df_plat->nativeGL_handle && df_plat->glGetProcAddress != NULL) {
        return true;
    }

    df_load_library(df_plat->nativeGL_handle, "opengl32.dll");
    df_plat->glGetProcAddress = (df_proc (*)(const char *))(df_proc)GetProcAddress((HMODULE)df_plat->nativeGL_handle, "wglGetProcAddress");
    DF_ASSERT(df_plat->glGetProcAddress);

#        define df_wgl_proc(var, type, sym)                                                                                                                    \
            if (var == NULL)                                                                                                                                   \
                var = (type)df_get_proc_address_open_gl(sym);

    df_wgl_proc(df_wgl_create_context, df_wgl_create_context_proc, "wglCreateContext");
    df_wgl_proc(df_wgl_delete_context, df_wgl_delete_context_proc, "wglDeleteContext");
    df_wgl_proc(df_wgl_make_current, df_wgl_make_current_proc, "wglMakeCurrent");
    df_wgl_proc(df_wgl_get_current_dc, df_wgl_get_current_dc_proc, "wglGetCurrentDC");
    df_wgl_proc(df_wgl_get_current_context, df_wgl_get_current_context_proc, "wglGetCurrentContext");
    df_wgl_proc(df_wgl_share_lists, df_wgl_share_lists_proc, "wglShareLists");

    HWND dummyWin = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t *)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);
    HDC dummy_dc = GetDC(dummyWin);
    uint32_t pfd_flags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;

    PIXELFORMATDESCRIPTOR pfd = {sizeof(pfd), 1, pfd_flags, PFD_TYPE_RGBA, 32, 8, PFD_MAIN_PLANE, 32, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0, 32, 8, 0, PFD_MAIN_PLANE, 0,
                                 0,           0, 0};

    int dummy_pixel_format = ChoosePixelFormat(dummy_dc, &pfd);
    SetPixelFormat(dummy_dc, dummy_pixel_format, &pfd);

    HGLRC dummy_context = df_wgl_create_context(dummy_dc);

    HGLRC cur = df_wgl_get_current_context();
    df_wgl_make_current(dummy_dc, dummy_context);

    df_wgl_proc(df_wgl_create_context_attribs_arb, df_wgl_create_context_attribs_arb_proc, "wglCreateContextAttribsARB");
    df_wgl_proc(df_wgl_choose_pixel_format_arb, df_wgl_choose_pixel_format_arb_proc, "wglChoosePixelFormatARB");
    df_wgl_proc(df_wgl_swap_interval_ext, df_wgl_swap_interval_ext_proc, "wglSwapIntervalEXT");

#        undef df_wgl_proc

    if (df_wgl_swap_interval_ext == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to load swap interval function");
    }

    df_wgl_make_current(dummy_dc, cur);
    df_wgl_delete_context(dummy_context);
    ReleaseDC(dummyWin, dummy_dc);
    DestroyWindow(dummyWin);

    return true;
}

#    endif

static void df_win32_make_window_transparent(DF_Window *win);

static void df_win32_make_window_transparent(DF_Window *win) {
    if (!(win->internal.flags & DF_WINDOW_TRANSPARENT))
        return;

    if (df_dwm_dll && DwmEnableBlurBehindWindowSRC != NULL) {
        df_dwm_blurbehind bb = {0, 0, 0, 0};
        bb.dwFlags = 0x1;
        bb.fEnable = true;
        bb.hRgnBlur = NULL;
        DwmEnableBlurBehindWindowSRC(win->src.window, &bb);

    } else {
        SetWindowLong(win->src.window, GWL_EXSTYLE, WS_EX_LAYERED);
        SetLayeredWindowAttributes(win->src.window, 0, 128, LWA_ALPHA);
    }
}

static bool df_win32_get_dark_mode_state(void);

static bool df_win32_get_dark_mode_state(void) {
    uint32_t lightMode = 1;
#    if (_WIN32_WINNT >= 0x0600)
    DWORD len = sizeof(lightMode);

    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL,
                 &lightMode, &len);
#    endif

    return (lightMode == 0);
}

static void df_win32_make_window_dark_mode(DF_Window *win, bool state);

static void df_win32_make_window_dark_mode(DF_Window *win, bool state) {
    BOOL value = (state == true) ? true : false;
    if (df_dwm_dll && DwmSetWindowAttributeSRC) {
        DwmSetWindowAttributeSRC(win->src.window, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &value, sizeof(value));
    }
}

LRESULT CALLBACK WndProcW(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

LRESULT CALLBACK WndProcW(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_DISPLAYCHANGE:
        df_poll_monitors();
        break;
    default:
        break;
    }

    if (hWnd == df_plat->helperWindow)
        return DefWindowProcW(hWnd, message, wParam, lParam);

    DF_Window *win = (DF_Window *)GetPropW(hWnd, L"DF");
    if (win == NULL)
        return DefWindowProcW(hWnd, message, wParam, lParam);

    static BYTE keyboardState[256];
    GetKeyboardState(keyboardState);

    RECT frame;
    ZeroMemory(&frame, sizeof(frame));
    DWORD style = df_winapi_window_get_style(win, win->internal.flags);
    DWORD exStyle = df_winapi_window_get_ex_style(win, win->internal.flags);
    AdjustWindowRectEx(&frame, style, false, exStyle);

    switch (message) {
    case WM_CLOSE:
        DF_WINDOW_CLOSE_CALLBACK(win);
        return 0;
    case WM_ACTIVATE: {
        bool inFocus = (LOWORD(wParam) != WA_INACTIVE);
        DF_WINDOW_FOCUS_CALLBACK(win, inFocus);

        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    case WM_MOVE:
        DF_WINDOW_MOVED_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_SIZE: {
        DF_WINDOW_RESIZED_CALLBACK(win, LOWORD(lParam), HIWORD(lParam));
        df_os_window_check_mode(win);
        return 0;
    }
    case WM_MOUSEACTIVATE: {
        if (HIWORD(lParam) == WM_LBUTTONDOWN) {
            if (LOWORD(lParam) != HTCLIENT)
                win->src.actionFrame = true;
        }

        break;
    }
    case WM_CAPTURECHANGED: {
        if (lParam == 0 && win->src.actionFrame) {
            win->src.actionFrame = false;
        }

        break;
    }
    case WM_DPICHANGED: {
        const float scaleX = HIWORD(wParam) / (float)96;
        const float scaleY = LOWORD(wParam) / (float)96;

        df_scale_updated_callback(win, scaleX, scaleY);
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    case WM_SIZING: {
        if (win->src.aspectRatioW == 0 && win->src.aspectRatioH == 0) {
            break;
        }

        RECT *area = (RECT *)lParam;
        int32_t edge = (int32_t)wParam;

        double ratio = (double)win->src.aspectRatioW / (double)win->src.aspectRatioH;

        if (edge == WMSZ_LEFT || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_RIGHT || edge == WMSZ_BOTTOMRIGHT) {
            area->bottom = area->top + (frame.bottom - frame.top) + (int32_t)(((area->right - area->left) - (frame.right - frame.left)) / ratio);
        } else if (edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) {
            area->top = area->bottom - (frame.bottom - frame.top) - (int32_t)(((area->right - area->left) - (frame.right - frame.left)) / ratio);
        } else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM) {
            area->right = area->left + (frame.right - frame.left) + (int32_t)(((area->bottom - area->top) - (frame.bottom - frame.top)) * ratio);
        }

        return true;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lParam;
        /* 0 means "unlimited" on both axes, so min==max==0 must not
           count as a resize lock */
        bool resize =
            (win->src.minSizeW != 0 || win->src.minSizeH != 0) && (win->src.minSizeW == win->src.maxSizeW) && (win->src.minSizeH == win->src.maxSizeH);
        df_set_bit(&win->internal.flags, DF_WINDOW_NO_RESIZE, resize);

        mmi->ptMinTrackSize.x = (LONG)(win->src.minSizeW + (frame.right - frame.left));
        mmi->ptMinTrackSize.y = (LONG)(win->src.minSizeH + (frame.bottom - frame.top));
        if (win->src.maxSizeW == 0 && win->src.maxSizeH == 0)
            return DefWindowProcW(hWnd, message, wParam, lParam);

        mmi->ptMaxTrackSize.x = (LONG)(win->src.maxSizeW + (frame.right - frame.left));
        mmi->ptMaxTrackSize.y = (LONG)(win->src.maxSizeH + (frame.bottom - frame.top));
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    case WM_PAINT: {
        RECT rect;
        if (GetUpdateRect(hWnd, &rect, false)) {
            DF_WINDOW_REFRESH_CALLBACK(win, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
        } else {
            PAINTSTRUCT ps;
            BeginPaint(hWnd, &ps);
            DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
            EndPaint(hWnd, &ps);
        }

        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
#    if (_WIN32_WINNT >= 0x0600)
    case WM_DWMCOMPOSITIONCHANGED:
    case WM_DWMCOLORIZATIONCOLORCHANGED:
        df_win32_make_window_transparent(win);
        break;
#    endif

    case WM_ENTERSIZEMOVE: {
#    ifdef DF_ADVANCED_SMOOTH_RESIZE
        SetTimer(win->src.window, 1, USER_TIMER_MINIMUM, NULL);
        break;
#    endif
        break;
    }
    case WM_EXITSIZEMOVE: {
#    ifdef DF_ADVANCED_SMOOTH_RESIZE
        KillTimer(win->src.window, 1);
        break;
#    endif
        break;
    }
    case WM_TIMER:
        DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
        break;

    case WM_NCLBUTTONDOWN: {
        /* workaround for half-second pause when starting to move window
            see: https://gamedev.net/forums/topic/672094-keeping-things-moving-during-win32-moveresize-events/5254386/
        */
        POINT point = {0, 0};
        if (SendMessage(win->src.window, WM_NCHITTEST, wParam, lParam) != HTCAPTION || GetCursorPos(&point) == false)
            break;

        ScreenToClient(win->src.window, &point);
        PostMessage(win->src.window, WM_MOUSEMOVE, 0, (uint32_t)(point.x) | ((uint32_t)(point.y) << 16));
        break;
    }
    case WM_MOUSELEAVE:
        DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, false);
        break;

    case WM_CHAR:
    case WM_SYSCHAR: {
        if (wParam >= 0xd800 && wParam <= 0xdbff)
            win->src.highSurrogate = (WCHAR)wParam;
        else {
            uint32_t codepoint = 0;

            if (wParam >= 0xdc00 && wParam <= 0xdfff) {
                if (win->src.highSurrogate) {
                    codepoint += (uint32_t)((win->src.highSurrogate - 0xd800) << 10);
                    codepoint += (uint32_t)((WCHAR)wParam - 0xdc00);
                    codepoint += 0x10000;
                }
            } else
                codepoint = (WCHAR)wParam;

            win->src.highSurrogate = 0;
            DF_KEY_CHAR_CALLBACK(win, (uint32_t)codepoint);
        }

        return 0;
    }

    case WM_UNICHAR: {
        if (wParam == UNICODE_NOCHAR) {
            return true;
        }

        DF_KEY_CHAR_CALLBACK(win, (uint32_t)wParam);
        return 0;
    }
    case WM_SYSKEYUP:
    case WM_KEYUP: {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG))
            return DefWindowProcW(hWnd, message, wParam, lParam);
        int32_t scancode = (HIWORD(lParam) & (KF_EXTENDED | 0xff));
        if (!(scancode & 0xff)) {
            scancode = (int32_t)MapVirtualKeyW((UINT)wParam, MAPVK_VK_TO_VSC);
        }
        /* wParam disambiguates E0-prefixed keys: the numpad
           keys have distinct virtual-key codes, so these VKs
           always mean the extended-key variant even when the
           reported scancode lacks the extended bit (injected
           input, or keybd_event with an explicit scan code) */
        switch (wParam) {
        case VK_LEFT:
        case VK_UP:
        case VK_RIGHT:
        case VK_DOWN:
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_DIVIDE:
            scancode |= 0x100;
            break;
        default:
            break;
        }

        switch (scancode) {
        case 0x54:
            scancode = 0x137;
            break; /*  Alt+PrtS */
        case 0x146:
            scancode = 0x45;
            break; /* Ctrl+Pause */
        case 0x136:
            scancode = 0x36;
            break; /*  CJK IME sets the extended bit for right Shift */
        default:
            break;
        }

        DF_Key value = (uint8_t)df_key_from_native((uint32_t)scancode);
        if (value == DF_KEY_NULL && scancode && !(scancode & 0x100))
            value = (uint8_t)df_key_from_native((uint32_t)(scancode | 0x100));

        if (wParam == VK_CONTROL) {
            if (HIWORD(lParam) & KF_EXTENDED)
                value = DF_KEY_CONTROL_R;
            else
                value = DF_KEY_CONTROL_L;
        }

        DF_KEY_UPDATE_KEY_MODS(win, (GetKeyState(VK_CAPITAL) & 0x0001), (GetKeyState(VK_NUMLOCK) & 0x0001), (GetKeyState(VK_SCROLL) & 0x0001));
        DF_KEY_CALLBACK(win, value, win->internal.mod, false, false);
        break;
    }
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG))
            return DefWindowProcW(hWnd, message, wParam, lParam);
        int32_t scancode = (HIWORD(lParam) & (KF_EXTENDED | 0xff));
        if (!(scancode & 0xff)) {
            scancode = (int32_t)MapVirtualKeyW((uint32_t)wParam, MAPVK_VK_TO_VSC);
        }
        /* wParam disambiguates E0-prefixed keys: the numpad
           keys have distinct virtual-key codes, so these VKs
           always mean the extended-key variant even when the
           reported scancode lacks the extended bit (injected
           input, or keybd_event with an explicit scan code) */
        switch (wParam) {
        case VK_LEFT:
        case VK_UP:
        case VK_RIGHT:
        case VK_DOWN:
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_DIVIDE:
            scancode |= 0x100;
            break;
        default:
            break;
        }

        switch (scancode) {
        case 0x54:
            scancode = 0x137;
            break; /*  Alt+PrtS */
        case 0x146:
            scancode = 0x45;
            break; /* Ctrl+Pause */
        case 0x136:
            scancode = 0x36;
            break; /*  CJK IME sets the extended bit for right Shift */
        default:
            break;
        }

        DF_Key value = (uint8_t)df_key_from_native((uint32_t)scancode);
        if (value == DF_KEY_NULL && scancode && !(scancode & 0x100))
            value = (uint8_t)df_key_from_native((uint32_t)(scancode | 0x100));

        if (wParam == VK_CONTROL) {
            if (HIWORD(lParam) & KF_EXTENDED)
                value = DF_KEY_CONTROL_R;
            else
                value = DF_KEY_CONTROL_L;
        }

        bool repeat = df_is_key_down(value);

        DF_KEY_UPDATE_KEY_MODS(win, (GetKeyState(VK_CAPITAL) & 0x0001), (GetKeyState(VK_NUMLOCK) & 0x0001), (GetKeyState(VK_SCROLL) & 0x0001));
        DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);
        break;
    }
    case WM_MOUSEMOVE: {
        if (win->internal.mouseInside == false) {
            DF_MOUSE_ICON_NOTIFY_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
        }

        DF_MOUSE_ICON_MOTION_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        break;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN: {
        DF_MouseButton value = 0;
        if (message == WM_XBUTTONDOWN)
            value = DF_MOUSE_MISC1 + (GET_XBUTTON_WPARAM(wParam) == XBUTTON2);
        else
            value = (message == WM_LBUTTONDOWN) ? (uint8_t)DF_MOUSE_LEFT : (message == WM_RBUTTONDOWN) ? (uint8_t)DF_MOUSE_RIGHT : (uint8_t)DF_MOUSE_MIDDLE;

        SetCapture(win->src.window);
        DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 1);
        break;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP: {
        DF_MouseButton value = 0;
        if (message == WM_XBUTTONUP)
            value = DF_MOUSE_MISC1 + (GET_XBUTTON_WPARAM(wParam) == XBUTTON2);
        else
            value = (message == WM_LBUTTONUP) ? (uint8_t)DF_MOUSE_LEFT : (message == WM_RBUTTONUP) ? (uint8_t)DF_MOUSE_RIGHT : (uint8_t)DF_MOUSE_MIDDLE;

        DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 0);

        DF_MouseButton i = 0;
        for (i = DF_MOUSE_LEFT; i < DF_MOUSE_FINAL && df_is_mouse_down(i) == false; i += 1)
            ;
        if (i == DF_MOUSE_FINAL)
            ReleaseCapture();
        break;
    }
    case WM_MOUSEWHEEL: {
        float scrollY = (float)((int16_t)HIWORD(wParam) / (double)WHEEL_DELTA);
        DF_MOUSE_ICON_SCROLL_CALLBACK(win, 0.0f, scrollY);
        break;
    }
    case 0x020E: { /* WM_MOUSEHWHEEL */
        float scrollX = -(float)((int16_t)HIWORD(wParam) / (double)WHEEL_DELTA);
        DF_MOUSE_ICON_SCROLL_CALLBACK(win, scrollX, 0.0f);
        break;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wParam;
        POINT pt;

        /* Move the mouse to the position of the drop */
        DragQueryPoint(drop, &pt);
        df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_MOVE, pt.x, pt.y);

        if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP))
            return DefWindowProcW(hWnd, message, wParam, lParam);
        size_t count = DragQueryFileW(drop, 0xffffffff, NULL, 0);

        uint32_t i;
        for (i = 0; i < count; i++) {
            UINT length = DragQueryFileW(drop, i, NULL, 0) + 1;
            if (length <= 1)
                continue;

            WCHAR *buffer = (WCHAR *)DF_ALLOC(sizeof(WCHAR) * length);
            DragQueryFileW(drop, i, buffer, length);

            int32_t clength = df_create_utf8_from_wide_string_win32(buffer, NULL, 0);
            if (clength > 0) {
                char *cbuffer = (char *)DF_ALLOC((size_t)clength);
                if (df_create_utf8_from_wide_string_win32(buffer, cbuffer, (size_t)clength) != false) {
                    df_data_drop_callback(win, cbuffer, (size_t)clength, DF_DATA_FILE);
                }
                DF_FREE(cbuffer);
            }

            DF_FREE(buffer);
        }

        DragFinish(drop);

        break;
    }
    default:
        break;
    }

    return DefWindowProcW(hWnd, message, wParam, lParam);
}

void df_os_window_set_dnd(DF_Window *win, bool allow) {
    df_set_bit(&win->internal.flags, DF_WINDOW_ALLOW_DND, allow);
    DragAcceptFiles(win->src.window, allow);
}

bool df_create_surface_ptr(uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface) {
    DF_ASSERT(surface != NULL);
    surface->data = data;
    surface->w = w;
    surface->h = h;
    surface->format = format;

    BITMAPV5HEADER bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = (int32_t)w;
    bi.bV5Height = -((LONG)h);
    bi.bV5Planes = 1;
    bi.bV5BitCount = (format >= DF_FORMAT_RGBA8) ? 32 : 24;
    bi.bV5Compression = BI_RGB;

    surface->native.bitmap = CreateDIBSection(df_plat->root->src.hdc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&surface->native.bitmapBits, NULL, (DWORD)0);

    surface->native.format = (format >= DF_FORMAT_RGBA8) ? (DF_Format)DF_FORMAT_BGRA8 : (DF_Format)DF_FORMAT_BGR8;

    if (surface->native.bitmap == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "Failed to create DIB section.");
        return false;
    }

    surface->native.hdcMem = CreateCompatibleDC(df_plat->root->src.hdc);
    SelectObject(surface->native.hdcMem, surface->native.bitmap);

    return true;
}

void df_surface_free_ptr(DF_Surface *surface) {
    DF_ASSERT(surface != NULL);

    DeleteDC(surface->native.hdcMem);
    DeleteObject(surface->native.bitmap);
}

void df_os_window_blit_surface(DF_Window *win, DF_Surface *surface) {
    /* DIB scanlines are padded to 4-byte (DWORD) boundaries, but
       df_copy_image_data writes tightly packed rows. Copy row by row
       at the real pitch or every row after the first is misaligned
       (visible as diagonal shear/dither once w*channels is not a
       multiple of 4). */
    int32_t copy_h = DF_MIN(win->h, surface->h);
    int32_t src_channels = (surface->format >= DF_FORMAT_RGBA8) ? 4 : 3;
    int32_t dst_channels = (surface->native.format >= DF_FORMAT_RGBA8) ? 4 : 3;
    int32_t pitch = ((surface->w * dst_channels * 8 + 31) / 32) * 4;
    for (int32_t y = 0; y < copy_h; y++) {
        df_copy_image_data(surface->native.bitmapBits + (size_t)y * pitch, surface->w, 1, surface->native.format,
                           surface->data + (size_t)y * surface->w * src_channels, surface->format, surface->convertFunc);
    }
    BitBlt(win->src.hdc, 0, 0, DF_MIN(win->w, surface->w), DF_MIN(win->h, surface->h), surface->native.hdcMem, 0, 0, SRCCOPY);
}

/* we're doing it with magic numbers because some keys are missing  */
void DF_INIT_KEYCODES_PLATFORM(void) {
    df_plat->keycodes[0x00B] = DF_KEY_0;
    df_plat->keycodes[0x002] = DF_KEY_1;
    df_plat->keycodes[0x003] = DF_KEY_2;
    df_plat->keycodes[0x004] = DF_KEY_3;
    df_plat->keycodes[0x005] = DF_KEY_4;
    df_plat->keycodes[0x006] = DF_KEY_5;
    df_plat->keycodes[0x007] = DF_KEY_6;
    df_plat->keycodes[0x008] = DF_KEY_7;
    df_plat->keycodes[0x009] = DF_KEY_8;
    df_plat->keycodes[0x00A] = DF_KEY_9;
    df_plat->keycodes[0x01E] = DF_KEY_A;
    df_plat->keycodes[0x030] = DF_KEY_B;
    df_plat->keycodes[0x02E] = DF_KEY_C;
    df_plat->keycodes[0x020] = DF_KEY_D;
    df_plat->keycodes[0x012] = DF_KEY_E;
    df_plat->keycodes[0x021] = DF_KEY_F;
    df_plat->keycodes[0x022] = DF_KEY_G;
    df_plat->keycodes[0x023] = DF_KEY_H;
    df_plat->keycodes[0x017] = DF_KEY_I;
    df_plat->keycodes[0x024] = DF_KEY_J;
    df_plat->keycodes[0x025] = DF_KEY_K;
    df_plat->keycodes[0x026] = DF_KEY_L;
    df_plat->keycodes[0x032] = DF_KEY_M;
    df_plat->keycodes[0x031] = DF_KEY_N;
    df_plat->keycodes[0x018] = DF_KEY_O;
    df_plat->keycodes[0x019] = DF_KEY_P;
    df_plat->keycodes[0x010] = DF_KEY_Q;
    df_plat->keycodes[0x013] = DF_KEY_R;
    df_plat->keycodes[0x01F] = DF_KEY_S;
    df_plat->keycodes[0x014] = DF_KEY_T;
    df_plat->keycodes[0x016] = DF_KEY_U;
    df_plat->keycodes[0x02F] = DF_KEY_V;
    df_plat->keycodes[0x011] = DF_KEY_W;
    df_plat->keycodes[0x02D] = DF_KEY_X;
    df_plat->keycodes[0x015] = DF_KEY_Y;
    df_plat->keycodes[0x02C] = DF_KEY_Z;
    df_plat->keycodes[0x028] = DF_KEY_APOSTROPHE;
    df_plat->keycodes[0x02B] = DF_KEY_BACK_SLASH;
    df_plat->keycodes[0x033] = DF_KEY_COMMA;
    df_plat->keycodes[0x00D] = DF_KEY_EQUALS;
    df_plat->keycodes[0x029] = DF_KEY_BACKTICK;
    df_plat->keycodes[0x01A] = DF_KEY_BRACKET;
    df_plat->keycodes[0x00C] = DF_KEY_MINUS;
    df_plat->keycodes[0x034] = DF_KEY_PERIOD;
    df_plat->keycodes[0x01B] = DF_KEY_CLOSE_BRACKET;
    df_plat->keycodes[0x027] = DF_KEY_SEMICOLON;
    df_plat->keycodes[0x035] = DF_KEY_SLASH;
    df_plat->keycodes[0x056] = DF_KEY_WORLD1;
    df_plat->keycodes[0x00E] = DF_KEY_BACK_SPACE;
    df_plat->keycodes[0x153] = DF_KEY_DELETE;
    df_plat->keycodes[0x14F] = DF_KEY_END;
    df_plat->keycodes[0x01C] = DF_KEY_ENTER;
    df_plat->keycodes[0x001] = DF_KEY_ESCAPE;
    df_plat->keycodes[0x147] = DF_KEY_HOME;
    df_plat->keycodes[0x152] = DF_KEY_INSERT;
    df_plat->keycodes[0x15D] = DF_KEY_MENU;
    df_plat->keycodes[0x151] = DF_KEY_PAGE_DOWN;
    df_plat->keycodes[0x149] = DF_KEY_PAGE_UP;
    df_plat->keycodes[0x045] = DF_KEY_PAUSE;
    df_plat->keycodes[0x039] = DF_KEY_SPACE;
    df_plat->keycodes[0x00F] = DF_KEY_TAB;
    df_plat->keycodes[0x03A] = DF_KEY_CAPS_LOCK;
    df_plat->keycodes[0x145] = DF_KEY_NUM_LOCK;
    df_plat->keycodes[0x046] = DF_KEY_SCROLL_LOCK;
    df_plat->keycodes[0x03B] = DF_KEY_F1;
    df_plat->keycodes[0x03C] = DF_KEY_F2;
    df_plat->keycodes[0x03D] = DF_KEY_F3;
    df_plat->keycodes[0x03E] = DF_KEY_F4;
    df_plat->keycodes[0x03F] = DF_KEY_F5;
    df_plat->keycodes[0x040] = DF_KEY_F6;
    df_plat->keycodes[0x041] = DF_KEY_F7;
    df_plat->keycodes[0x042] = DF_KEY_F8;
    df_plat->keycodes[0x043] = DF_KEY_F9;
    df_plat->keycodes[0x044] = DF_KEY_F10;
    df_plat->keycodes[0x057] = DF_KEY_F11;
    df_plat->keycodes[0x058] = DF_KEY_F12;
    df_plat->keycodes[0x064] = DF_KEY_F13;
    df_plat->keycodes[0x065] = DF_KEY_F14;
    df_plat->keycodes[0x066] = DF_KEY_F15;
    df_plat->keycodes[0x067] = DF_KEY_F16;
    df_plat->keycodes[0x068] = DF_KEY_F17;
    df_plat->keycodes[0x069] = DF_KEY_F18;
    df_plat->keycodes[0x06A] = DF_KEY_F19;
    df_plat->keycodes[0x06B] = DF_KEY_F20;
    df_plat->keycodes[0x06C] = DF_KEY_F21;
    df_plat->keycodes[0x06D] = DF_KEY_F22;
    df_plat->keycodes[0x06E] = DF_KEY_F23;
    df_plat->keycodes[0x076] = DF_KEY_F24;
    df_plat->keycodes[0x038] = DF_KEY_ALT_L;
    df_plat->keycodes[0x01D] = DF_KEY_CONTROL_L;
    df_plat->keycodes[0x02A] = DF_KEY_SHIFT_L;
    df_plat->keycodes[0x15B] = DF_KEY_SUPER_L;
    df_plat->keycodes[0x137] = DF_KEY_PRINT_SCREEN;
    df_plat->keycodes[0x138] = DF_KEY_ALT_R;
    df_plat->keycodes[0x11D] = DF_KEY_CONTROL_R;
    df_plat->keycodes[0x036] = DF_KEY_SHIFT_R;
    df_plat->keycodes[0x15C] = DF_KEY_SUPER_R;
    df_plat->keycodes[0x150] = DF_KEY_DOWN;
    df_plat->keycodes[0x14B] = DF_KEY_LEFT;
    df_plat->keycodes[0x14D] = DF_KEY_RIGHT;
    df_plat->keycodes[0x148] = DF_KEY_UP;
    df_plat->keycodes[0x052] = DF_KEY_PAD0;
    df_plat->keycodes[0x04F] = DF_KEY_PAD1;
    df_plat->keycodes[0x050] = DF_KEY_PAD2;
    df_plat->keycodes[0x051] = DF_KEY_PAD3;
    df_plat->keycodes[0x04B] = DF_KEY_PAD4;
    df_plat->keycodes[0x04C] = DF_KEY_PAD5;
    df_plat->keycodes[0x04D] = DF_KEY_PAD6;
    df_plat->keycodes[0x047] = DF_KEY_PAD7;
    df_plat->keycodes[0x048] = DF_KEY_PAD8;
    df_plat->keycodes[0x049] = DF_KEY_PAD9;
    df_plat->keycodes[0x04E] = DF_KEY_PAD_PLUS;
    df_plat->keycodes[0x053] = DF_KEY_PAD_PERIOD;
    df_plat->keycodes[0x135] = DF_KEY_PAD_SLASH;
    df_plat->keycodes[0x11C] = DF_KEY_PAD_RETURN;
    df_plat->keycodes[0x059] = DF_KEY_PAD_EQUAL;
    df_plat->keycodes[0x037] = DF_KEY_PAD_MULTIPLY;
    df_plat->keycodes[0x04A] = DF_KEY_PAD_MINUS;
}

int32_t DF_INIT_PLATFORM(const char *className, DF_InitFlags flags) {
    DF_UNUSED(flags);
#    if (_WIN32_WINNT >= 0x0600)
    SetProcessDPIAware();
#    endif

    df_load_library(df_winmm_dll, "winmm.dll");
    if (df_winmm_dll) {
        df_proc_def(df_winmm_dll, timeBeginPeriod);
        df_proc_def(df_winmm_dll, timeEndPeriod);
        if (timeBeginPeriod) {
            timeBeginPeriod(1);
        }
    } else {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "Failed to load winmm.dll timing functions will fail to start");
    }

    df_load_library(df_dwm_dll, "dwmapi.dll");
    if (df_dwm_dll) {
        df_proc_def(df_dwm_dll, DwmEnableBlurBehindWindow);
        df_proc_def(df_dwm_dll, DwmSetWindowAttribute);
    } else {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "Failed to load dwmapi.dll window blur setting darkmode will fail");
    }

    df_load_library(df_shcore_dll, "shcore.dll");
    if (df_shcore_dll) {
        df_proc_def(df_shcore_dll, GetDpiForMonitor);
    } else {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "Failed to load shcore.dll GetDPIForMonitor functionality will fail");
    }

    df_plat->instance = GetModuleHandleW(NULL);
    MultiByteToWideChar(CP_UTF8, 0, className, -1, df_plat->wideClassName, 255);

    DF_MEMZERO(&df_plat->wndClass, sizeof(df_plat->wndClass));

    df_plat->wndClass.lpszClassName = df_plat->wideClassName;
    df_plat->wndClass.hInstance = df_plat->instance;
    df_plat->wndClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    df_plat->wndClass.lpfnWndProc = WndProcW;
    df_plat->wndClass.cbClsExtra = sizeof(DF_Window *);
    df_plat->wndClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    df_plat->wndClass.hIcon = (HICON)LoadImageA(df_plat->instance, "DF_ICON", IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    if (df_plat->wndClass.hIcon == NULL)
        df_plat->wndClass.hIcon = (HICON)LoadImageA(NULL, (LPCSTR)IDI_APPLICATION, IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);

    RegisterClassW(&df_plat->wndClass);

    df_plat->helperWindow = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t *)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);

    return 0;
}

static DF_Window *df_create_window_platform(const char *name, DF_WindowFlags flags, DF_Window *win) {
    if (name[0] == 0)
        name = (char *)" ";
    win->src.maxSizeW = 0;
    win->src.maxSizeH = 0;
    win->src.minSizeW = 0;
    win->src.minSizeH = 0;
    win->src.aspectRatioW = 0;
    win->src.aspectRatioH = 0;

    /* the creation style must match what getStyle computes for
       AdjustWindowRectEx below, or the client-area math is wrong */
    DWORD window_style = df_winapi_window_get_style(win, flags);
    if ((df_winapi_effective_chrome(win, flags) & DF_CHROME_DECOR) == 0)
        window_style |= WS_VISIBLE;

    wchar_t wide_name[256];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide_name, 255);

    RECT rect = {0, 0, win->w, win->h};
    DWORD style = df_winapi_window_get_style(win, flags);
    DWORD exStyle = df_winapi_window_get_ex_style(win, flags);
    AdjustWindowRectEx(&rect, style, false, exStyle);

    if (flags & DF_WINDOW_NO_POSITION)
        win->src.window = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t *)wide_name, window_style, CW_USEDEFAULT, 0, rect.right - rect.left,
                                        rect.bottom - rect.top, 0, 0, df_plat->instance, 0);
    else
        win->src.window = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t *)wide_name, window_style, win->x + rect.left, win->y + rect.top,
                                        rect.right - rect.left, rect.bottom - rect.top, 0, 0, df_plat->instance, 0);
    SetPropW(win->src.window, L"DF", win);
    df_os_window_resize(win, win->w, win->h); /* so WM_GETMINMAXINFO gets called again */

    if (flags & DF_WINDOW_ALLOW_DND) {
        win->internal.flags |= DF_WINDOW_ALLOW_DND;
        df_os_window_set_dnd(win, 1);
    }
    win->src.hdc = GetDC(win->src.window);

    df_win32_make_window_dark_mode(win, df_win32_get_dark_mode_state());
    df_win32_make_window_transparent(win);
    return win;
}

void df_os_window_set_border(DF_Window *win, bool border) {
    DF_ASSERT(win != NULL);
    if (border)
        win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
    else
        win->internal.chrome = (DF_Chrome)(win->internal.chrome & (uint32_t)~DF_CHROME_DECOR);
    df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
    df_os_window_update_chrome(win);
}

void df_os_window_update_chrome(DF_Window *win) {
    DF_ASSERT(win != NULL && win->src.window != NULL);

    RECT rect;
    GetClientRect(win->src.window, &rect);

    /* replace only the decoration style bits; runtime state bits
       (WS_VISIBLE, WS_MAXIMIZE, WS_MINIMIZE, scroll styles, ...) and
       unrelated ex-style bits (WS_EX_LAYERED etc.) are preserved */
    const DWORD decorStyle = WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_BORDER | WS_DLGFRAME | WS_SIZEBOX;
    DWORD style = (GetWindowLong(win->src.window, GWL_STYLE) & ~decorStyle) | df_winapi_window_get_style(win, win->internal.flags);

    const DWORD decorExStyle = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    DWORD exStyle = (GetWindowLong(win->src.window, GWL_EXSTYLE) & ~decorExStyle) | df_winapi_window_get_ex_style(win, win->internal.flags);

    ClientToScreen(win->src.window, (POINT *)&rect.left);
    ClientToScreen(win->src.window, (POINT *)&rect.right);

    AdjustWindowRectEx(&rect, (DWORD)style, false, exStyle);
    SetWindowLong(win->src.window, GWL_STYLE, style);
    SetWindowLongW(win->src.window, GWL_STYLE, style);
    SetWindowLongW(win->src.window, GWL_EXSTYLE, exStyle);
    SetWindowPos(win->src.window, HWND_TOP, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER);
}

void df_os_window_set_min_size(DF_Window *win, int32_t w, int32_t h) {
    DF_ASSERT(win != NULL);
    win->src.minSizeW = w;
    win->src.minSizeH = h;
}

void df_os_window_set_max_size(DF_Window *win, int32_t w, int32_t h) {
    DF_ASSERT(win != NULL);
    win->src.maxSizeW = w;
    win->src.maxSizeH = h;
}

void df_wait_for_event(int32_t waitMS) {
    MsgWaitForMultipleObjects(0, NULL, false, (DWORD)waitMS, QS_ALLINPUT);
}

bool df_os_window_fetch_size(DF_Window *win, int32_t *w, int32_t *h) {
    RECT area;
    GetClientRect(win->src.window, &area);

    win->w = area.right;
    win->h = area.bottom;

    return df_os_window_get_size(win, w, h);
}

void df_poll_events(void) {
    df_reset_prev_state();
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0u, 0u, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            if (df_plat->root)
                DF_WINDOW_CLOSE_CALLBACK(df_plat->root);
        }

        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

bool df_os_window_is_hidden(DF_Window *win) {
    DF_ASSERT(win != NULL);
    return IsWindowVisible(win->src.window) == 0 && !df_os_window_is_minimized(win);
}

bool df_os_window_is_minimized(DF_Window *win) {
    DF_ASSERT(win != NULL);

    WINDOWPLACEMENT placement;
    DF_MEMZERO(&placement, sizeof(placement));
    GetWindowPlacement(win->src.window, &placement);
    return placement.showCmd == SW_SHOWMINIMIZED;
}

bool df_os_window_is_maximized(DF_Window *win) {
    DF_ASSERT(win != NULL);

    WINDOWPLACEMENT placement;
    DF_MEMZERO(&placement, sizeof(placement));
    GetWindowPlacement(win->src.window, &placement);
    return placement.showCmd == SW_SHOWMAXIMIZED || IsZoomed(win->src.window);
}

static BOOL CALLBACK df_win32_get_monitor_handle(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData);

static BOOL CALLBACK df_win32_get_monitor_handle(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData) {
    DF_UNUSED(hMonitor);
    DF_UNUSED(hdcMonitor);
    DF_UNUSED(lprcMonitor);
    DF_UNUSED(dwData);

    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);

    if (GetMonitorInfoW(hMonitor, (MONITORINFO *)&mi)) {
        DF_MonitorNode *node = (DF_MonitorNode *)dwData;
        if (wcscmp(mi.szDevice, node->adapterName) == 0) {
            node->hMonitor = hMonitor;
        }
    }

    return true;
}

static void df_win32_get_mode(DEVMODEW *dm, DF_MonitorMode *mode);

static void df_win32_get_mode(DEVMODEW *dm, DF_MonitorMode *mode) {
    mode->w = (int32_t)dm->dmPelsWidth;
    mode->h = (int32_t)dm->dmPelsHeight;
    df_split_bpp(dm->dmBitsPerPel, mode);

    switch (dm->dmDisplayFrequency) {
    case 119:
    case 59:
    case 29:
        mode->refreshRate = ((float)(dm->dmDisplayFrequency + 1) * 1000.0f) / 1001.f;
        break;
    default:
        mode->refreshRate = (float)dm->dmDisplayFrequency;
        break;
    }
}

size_t df_monitor_get_modes_ptr(DF_Monitor *monitor, DF_MonitorMode **modes) {
    DF_ASSERT(monitor != NULL);
    size_t count = 0;
    DWORD modeIndex = 0;

    for (;;) {
        DEVMODEW dm;
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);

        if (!EnumDisplaySettingsW(monitor->node->adapterName, modeIndex, &dm))
            break;

        if (ChangeDisplaySettingsExW(monitor->node->adapterName, &dm, NULL, CDS_TEST, NULL) != DISP_CHANGE_SUCCESSFUL) {
            continue;
        }

        modeIndex++;

        if (dm.dmBitsPerPel < 15)
            continue;

        if (modes) {
            DF_MonitorMode mode;
            df_win32_get_mode(&dm, &mode);

            size_t i;
            for (i = 0; i < count; i++) {
                if (df_monitor_mode_compare(&(*modes)[i], &mode, DF_MONITOR_ALL) == true) {
                    break;
                }
            }

            if (i < count) {
                continue;
            }

            (*modes)[count] = mode;
        }

        count += 1;
    }

    return count;
}

static bool df_win32_init_monitor(DISPLAY_DEVICEW *adapter, DF_MonitorNode *node);

static bool df_win32_init_monitor(DISPLAY_DEVICEW *adapter, DF_MonitorNode *node) {
    DEVMODEW dm;
    ZeroMemory(&dm, sizeof(dm));
    dm.dmSize = sizeof(dm);

    if (!EnumDisplaySettingsW(adapter->DeviceName, ENUM_CURRENT_SETTINGS, &dm)) {
        return false;
    }

    RECT rect;
    rect.left = (LONG)dm.dmPosition.x;
    rect.top = (LONG)dm.dmPosition.y;
    rect.right = (LONG)((LONG)dm.dmPosition.x + (LONG)dm.dmPelsWidth);
    rect.bottom = (LONG)((long)dm.dmPosition.y + (LONG)dm.dmPelsHeight);

    node->hMonitor = NULL;
    EnumDisplayMonitors(NULL, &rect, df_win32_get_monitor_handle, (LPARAM)node);

    if (node->hMonitor == NULL)
        return false;

    df_win32_get_mode(&dm, &node->mon.mode);

    MONITORINFOEXW monitorInfo;
    monitorInfo.cbSize = sizeof(MONITORINFOEXW);
    if (GetMonitorInfoW(node->hMonitor, (LPMONITORINFO)&monitorInfo) == false) {
        return false;
    }

    node->mon.x = monitorInfo.rcMonitor.left;
    node->mon.y = monitorInfo.rcMonitor.top;

    HDC hdc = CreateDCW(monitorInfo.szDevice, NULL, NULL, NULL);

    float dpiX = (float)GetDeviceCaps(hdc, LOGPIXELSX);
    float dpiY = (float)GetDeviceCaps(hdc, LOGPIXELSY);

    node->mon.scaleX = dpiX / 96.0f;
    node->mon.scaleY = dpiY / 96.0f;
    node->mon.pixelRatio = dpiX >= 192.0f ? 2.0f : 1.0f;

    node->mon.physW = (float)GetDeviceCaps(hdc, HORZSIZE) / 25.4f;
    node->mon.physH = (float)GetDeviceCaps(hdc, VERTSIZE) / 25.4f;
    DeleteDC(hdc);

    if (df_shcore_dll != NULL && GetDpiForMonitor != NULL) {
        uint32_t x, y;
        GetDpiForMonitor(node->hMonitor, MDT_EFFECTIVE_DPI, &x, &y);
        node->mon.scaleX = (float)(x) / (float)96.0f;
        node->mon.scaleY = (float)(y) / (float)96.0f;
        node->mon.pixelRatio = dpiX >= 192.0f ? 2.0f : 1.0f;
    }

    if (monitorInfo.dwFlags & MONITORINFOF_PRIMARY) {
        df_plat->monitors.primary = node;
    }

    return true;
}

static void df_win32_create_monitor(DISPLAY_DEVICEW *adapter, DISPLAY_DEVICEW *dd);

static void df_win32_create_monitor(DISPLAY_DEVICEW *adapter, DISPLAY_DEVICEW *dd) {
    DF_MonitorNode *prev = df_plat->monitors.list.cur;
    DF_MonitorNode *node = df_monitors_add(NULL);
    wcscpy(node->adapterName, adapter->DeviceName);

    if (df_win32_init_monitor(adapter, node) == false) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "failed to create a monitor");
        df_monitors_remove(node, prev);
        return;
    }

    if (dd) {
        wcscpy(node->deviceName, dd->DeviceName);
        int32_t size = df_create_utf8_from_wide_string_win32(dd->DeviceString, node->mon.name, sizeof(node->mon.name));
        node->mon.name[size - 1] = '\0';
    } else {
        int32_t size = df_create_utf8_from_wide_string_win32(adapter->DeviceString, node->mon.name, sizeof(node->mon.name));
        node->mon.name[size - 1] = '\0';
    }

    df_monitor_callback(df_plat->root, &node->mon, true);
}

void df_poll_monitors(void) {
    for (DF_MonitorNode *node = df_plat->monitors.list.head; node; node = node->next) {
        node->disconnected = true;
    }

    /* loop through display adapters (GPU) */
    DISPLAY_DEVICEW adapter;
    DWORD adapterNum;
    for (adapterNum = 0;; adapterNum++) {
        ZeroMemory(&adapter, sizeof(adapter));
        adapter.cb = sizeof(adapter);

        if (!EnumDisplayDevicesW(NULL, adapterNum, &adapter, 0))
            break;

        if (!(adapter.StateFlags & DISPLAY_DEVICE_ACTIVE))
            continue;

        DISPLAY_DEVICEW dd;
        dd.cb = sizeof(dd);

        /* loop through display devices (monitors) */
        DWORD deviceNum;
        for (deviceNum = 0;; deviceNum++) {
            ZeroMemory(&dd, sizeof(dd));
            dd.cb = sizeof(dd);

            if (!EnumDisplayDevicesW(adapter.DeviceName, deviceNum, &dd, 0))
                break;

            if (!(dd.StateFlags & DISPLAY_DEVICE_ACTIVE))
                continue;

            DF_MonitorNode *node;
            for (node = df_plat->monitors.list.head; node; node = node->next) {
                if (node->disconnected == true && wcscmp(node->deviceName, dd.DeviceName) == 0) {
                    node->disconnected = false;
                    df_win32_init_monitor(&adapter, node);
                    break;
                }
            }

            if (node) {
                continue;
            }

            df_win32_create_monitor(&adapter, &dd);
        }

        /* if there are no display devices, just use the monitor directly (hack borrowed from GLFW (I'm not giving it back)) */
        if (deviceNum == 0) {
            DF_MonitorNode *node;
            for (node = df_plat->monitors.list.head; node; node = node->next) {
                if (node->disconnected == true && wcscmp(node->adapterName, adapter.DeviceName) == 0) {
                    node->disconnected = false;
                    df_win32_init_monitor(&adapter, node);
                    break;
                }
            }

            if (node) {
                continue;
            }

            df_win32_create_monitor(&adapter, &dd);
        }
    }

    df_monitors_refresh();
}

static void df_monitor_node_free(DF_MonitorNode *node) {
    DF_ASSERT(node);
}

DF_Monitor *df_os_window_get_monitor(DF_Window *win) {
    HMONITOR src = MonitorFromWindow(win->src.window, MONITOR_DEFAULTTOPRIMARY);
    DF_MonitorNode *node = df_plat->monitors.list.head;

    for (node = df_plat->monitors.list.head; node; node = node->next) {
        if (node->hMonitor == src) {
            return &node->mon;
        }
    }

    return df_get_primary_monitor();
}

static void df_os_window_show_platform(DF_Window *win) {
    ShowWindow(win->src.window, SW_SHOW);
}

#    define df_free_library(x)                                                                                                                                 \
        if (x != NULL)                                                                                                                                         \
            FreeLibrary(x);                                                                                                                                    \
        x = NULL;

static void df_deinit_platform(void) {
    df_free_library(df_shcore_dll);

    if (df_winmm_dll) {
        if (timeEndPeriod)
            timeEndPeriod(1);
        df_free_library(df_winmm_dll);
    }

    if (df_plat->helperWindow)
        DestroyWindow(df_plat->helperWindow);

    if (df_plat->instance)
        UnregisterClassW(df_plat->wndClass.lpszClassName, df_plat->instance);
}

static void df_os_window_close_platform(DF_Window *win) {
    RemovePropW(win->src.window, L"DF");
    ReleaseDC(win->src.window, win->src.hdc); /*!< delete device context */
    DestroyWindow(win->src.window);           /*!< delete window */
}

static void df_os_window_move_platform(DF_Window *win, int32_t x, int32_t y) {
    SetWindowPos(win->src.window, HWND_TOP, x, y, 0, 0, SWP_NOSIZE);
}

static void df_os_window_resize_platform(DF_Window *win, int32_t w, int32_t h) {
    if (win->internal.flags & DF_WINDOW_NO_RESIZE) {
        win->src.minSizeW = win->src.maxSizeW = w;
        win->src.minSizeH = win->src.maxSizeH = h;
    }

    RECT rect = {0, 0, w, h};
    DWORD style = df_winapi_window_get_style(win, win->internal.flags);
    DWORD exStyle = df_winapi_window_get_ex_style(win, win->internal.flags);
    AdjustWindowRectEx(&rect, style, false, exStyle);
    SetWindowPos(win->src.window, HWND_TOP, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOMOVE | SWP_NOZORDER);
}

void df_os_window_set_name(DF_Window *win, const char *name) {
    DF_ASSERT(win != NULL);
    if (name == NULL)
        name = "\0";

    wchar_t wide_name[256];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide_name, 256);
    SetWindowTextW(win->src.window, wide_name);
}

#    ifndef DF_NO_PASSTHROUGH
#    endif

bool df_read_clipboard_ptr(DF_DataTransferType requestedType, uint8_t *buffer, size_t capacity, DF_DataTransfer *data) {
    DF_ASSERT(data != NULL);

    if (requestedType != DF_DATA_TEXT)
        return false;

    /* Open the clipboard */
    size_t retry = 0;
    BOOL isOpen = false;
    while (isOpen == false && retry < 3) {
        isOpen = OpenClipboard(NULL);
        retry += 1;
    }

    if (isOpen == false)
        return false;

    /* Get the clipboard data as a Unicode string */
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData == NULL) {
        CloseClipboard();
        return false;
    }

    wchar_t *wstr = (wchar_t *)GlobalLock(hData);

    bool ret = true;

    int32_t length = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
    if (length <= 0)
        return false;

    data->length = (size_t)length;
    data->type = DF_DATA_TEXT;

    if (buffer != NULL && capacity < data->length) {
        ret = false;
    } else if (buffer != NULL && data->length) {
        if (WideCharToMultiByte(CP_UTF8, 0, wstr, -1, (char *)buffer, length, NULL, NULL) <= 0)
            return false;
        data->data = (const char *)buffer;
    }

    /* Release the clipboard data */
    GlobalUnlock(hData);
    CloseClipboard();

    return ret;
}

bool df_write_clipboard(const DF_DataTransfer *data) {
    DF_ASSERT(data != NULL);
    HANDLE object = GlobalAlloc(GMEM_MOVEABLE, data->length * sizeof(WCHAR));
    if (!object)
        return false;

    WCHAR *buffer = (WCHAR *)GlobalLock(object);
    if (!buffer) {
        GlobalFree(object);
        return false;
    }

    MultiByteToWideChar(CP_UTF8, 0, data->data, -1, buffer, (int32_t)data->length);
    GlobalUnlock(object);

    size_t retry = 0;
    BOOL isOpen = false;
    while (isOpen == false && retry < 3) {
        isOpen = OpenClipboard(NULL);
        retry += 1;
    }

    if (isOpen == false) {
        GlobalFree(object);
        return false;
    }

    EmptyClipboard();
    SetClipboardData(CF_UNICODETEXT, object);
    CloseClipboard();

    return true;
}

#    ifdef DF_OPENGL
bool df_extension_supported_platform_open_gl(const char *extension, size_t len) {
    const char *extensions = NULL;

    df_proc proc = df_get_proc_address_open_gl("wglGetExtensionsStringARB");
    df_proc proc2 = df_get_proc_address_open_gl("wglGetExtensionsStringEXT");

    if (proc)
        extensions = ((const char *(*)(HDC))proc)(df_wgl_get_current_dc());
    else if (proc2)
        extensions = ((const char *(*)(void))proc2)();
    return extensions != NULL && df_extension_supported_str(extensions, extension, len);
}

df_proc df_get_proc_address_open_gl(const char *procname) {
    df_proc proc = (df_proc)df_plat->glGetProcAddress(procname);
    if (proc)
        return proc;

    return (df_proc)GetProcAddress((HMODULE)df_plat->nativeGL_handle, procname);
}

bool df_create_context_ptr_open_gl(DF_GlContext *ctx, DF_GlHints *hints) {
    const char flushControl[] = "WGL_ARB_context_flush_control";
    const char noError[] = "WGL_ARB_create_context_no_error";
    const char robustness[] = "WGL_ARB_create_context_robustness";

    HWND dummyWindow = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t *)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);
    HDC hdc = GetDC(dummyWindow);

    PIXELFORMATDESCRIPTOR pfd;
    pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.iLayerType = PFD_MAIN_PLANE;
    pfd.cColorBits = (BYTE)(hints->red + hints->green + hints->blue + hints->alpha);
    pfd.cAlphaBits = (BYTE)hints->alpha;
    pfd.cDepthBits = (BYTE)hints->depth;
    pfd.cStencilBits = (BYTE)hints->stencil;
    pfd.cAuxBuffers = (BYTE)hints->auxBuffers;
    if (hints->stereo)
        pfd.dwFlags |= PFD_STEREO;

    /* try to create the pixel format we want for OpenGL and then try to create an OpenGL context for the specified version */
    if (hints->renderer == DF_GL_SOFTWARE)
        pfd.dwFlags |= PFD_GENERIC_FORMAT | PFD_GENERIC_ACCELERATED;

    /* get pixel format, default to a basic pixel format */
    ctx->format = ChoosePixelFormat(hdc, &pfd);
    if (df_wgl_choose_pixel_format_arb != NULL) {
        int32_t pixel_format_attribs[50];
        df_attrib_stack stack;
        df_attrib_stack_init(&stack, pixel_format_attribs, 50);

        df_attrib_stack_push_attribs(&stack, WGL_ACCELERATION_ARB, WGL_FULL_ACCELERATION_ARB);
        df_attrib_stack_push_attribs(&stack, WGL_DRAW_TO_WINDOW_ARB, 1);
        df_attrib_stack_push_attribs(&stack, WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB);
        df_attrib_stack_push_attribs(&stack, WGL_SUPPORT_OPENGL_ARB, 1);
        df_attrib_stack_push_attribs(&stack, WGL_COLOR_BITS_ARB, hints->red + hints->green + hints->blue + hints->alpha);
        df_attrib_stack_push_attribs(&stack, WGL_DOUBLE_BUFFER_ARB, 1);
        df_attrib_stack_push_attribs(&stack, WGL_ALPHA_BITS_ARB, hints->alpha);
        df_attrib_stack_push_attribs(&stack, WGL_DEPTH_BITS_ARB, hints->depth);
        df_attrib_stack_push_attribs(&stack, WGL_STENCIL_BITS_ARB, hints->stencil);
        df_attrib_stack_push_attribs(&stack, WGL_STEREO_ARB, hints->stereo);
        df_attrib_stack_push_attribs(&stack, WGL_AUX_BUFFERS_ARB, hints->auxBuffers);
        df_attrib_stack_push_attribs(&stack, WGL_RED_BITS_ARB, hints->red);
        df_attrib_stack_push_attribs(&stack, WGL_GREEN_BITS_ARB, hints->blue);
        df_attrib_stack_push_attribs(&stack, WGL_BLUE_BITS_ARB, hints->green);
        df_attrib_stack_push_attribs(&stack, WGL_ACCUM_RED_BITS_ARB, hints->accumRed);
        df_attrib_stack_push_attribs(&stack, WGL_ACCUM_GREEN_BITS_ARB, hints->accumGreen);
        df_attrib_stack_push_attribs(&stack, WGL_ACCUM_BLUE_BITS_ARB, hints->accumBlue);
        df_attrib_stack_push_attribs(&stack, WGL_ACCUM_ALPHA_BITS_ARB, hints->accumAlpha);

        if (hints->sRGB) {
            if (hints->profile != DF_GL_ES)
                df_attrib_stack_push_attribs(&stack, WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB, 1);
            else
                df_attrib_stack_push_attribs(&stack, WGL_COLORSPACE_SRGB_EXT, hints->sRGB);
        }

        if (hints->samples) {
            df_attrib_stack_push_attribs(&stack, WGL_SAMPLE_BUFFERS_ARB, 1);
            df_attrib_stack_push_attribs(&stack, WGL_SAMPLES_ARB, hints->samples);
        }

        df_attrib_stack_push_attribs(&stack, 0, 0);

        int new_pixel_format;
        UINT num_formats;
        df_wgl_choose_pixel_format_arb(hdc, pixel_format_attribs, 0, 1, &new_pixel_format, &num_formats);
        if (!num_formats)
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to create a pixel format for WGL");
        else
            ctx->format = new_pixel_format;
    }

    PIXELFORMATDESCRIPTOR suggested;
    if (!DescribePixelFormat(hdc, ctx->format, sizeof(suggested), &suggested) || !SetPixelFormat(hdc, ctx->format, &suggested))
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

    if (df_wgl_create_context_attribs_arb != NULL) {
        /* create OpenGL/WGL context for the specified version */
        int32_t attribs[40];
        df_attrib_stack stack;
        df_attrib_stack_init(&stack, attribs, 50);

        int32_t mask = 0;
        switch (hints->profile) {
        case DF_GL_ES:
            mask |= WGL_CONTEXT_ES_PROFILE_BIT_EXT;
            break;
        case DF_GL_COMPATIBILITY:
            mask |= WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB;
            break;
        case DF_GL_FORWARD_COMPATIBILITY:
            mask |= WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;
            break;
        case DF_GL_CORE:
            mask |= WGL_CONTEXT_CORE_PROFILE_BIT_ARB;
            break;
        default:
            mask |= WGL_CONTEXT_CORE_PROFILE_BIT_ARB;
            break;
        }

        df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_PROFILE_MASK_ARB, mask);

        if (hints->minor || hints->major) {
            df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_MAJOR_VERSION_ARB, hints->major);
            df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_MINOR_VERSION_ARB, hints->minor);
        }

        if (df_extension_supported_platform_open_gl(noError, sizeof(noError)))
            df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_OPENGL_NO_ERROR_ARB, hints->noError);

        if (df_extension_supported_platform_open_gl(flushControl, sizeof(flushControl))) {
            if (hints->releaseBehavior == DF_GL_RELEASE_FLUSH) {
                df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_RELEASE_BEHAVIOR_ARB,
                                             WGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB); /* WGL_CONTEXT_RELEASE_BEHAVIOR_ARB */
            } else if (hints->releaseBehavior == DF_GL_RELEASE_NONE) {
                df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_RELEASE_BEHAVIOR_ARB, WGL_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB);
            }
        }

        int32_t flags = 0;
        if (hints->debug)
            flags |= WGL_CONTEXT_DEBUG_BIT_ARB;
        if (hints->robustness && df_extension_supported_platform_open_gl(robustness, sizeof(robustness)))
            flags |= WGL_CONTEXT_ROBUST_ACCESS_BIT_ARB;
        if (flags) {
            df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_FLAGS_ARB, flags);
        }

        df_attrib_stack_push_attribs(&stack, 0, 0);
        ctx->ctx = (HGLRC)df_wgl_create_context_attribs_arb(hdc, hints->share ? hints->share->ctx : NULL, attribs);
        if (hints->share && ctx->ctx) {
            df_wgl_share_lists(hints->share->ctx, ctx->ctx);
        }
    }

    if (df_wgl_create_context_attribs_arb == NULL || ctx->ctx == NULL) { /* fall back to a default context (probably OpenGL 2 or something) */
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to create an accelerated OpenGL Context.");
        ctx->ctx = df_wgl_create_context(hdc);
    }

    DestroyWindow(dummyWindow);

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context initalized.");
    return true;
}

bool df_os_window_set_context_open_gl(DF_Window *win, DF_GlContext *ctx) {
    DF_ASSERT(win);
    if (ctx == NULL && win->src.ctx.native != NULL) {
        df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
        win->src.ctx.native = NULL;

        df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL window surface freed");
        return true;
    }

    win->src.ctx.native = ctx;
    win->src.gfxType = df_gfx_native_open_gl;

    PIXELFORMATDESCRIPTOR suggested;
    if (!DescribePixelFormat(win->src.hdc, ctx->format, sizeof(suggested), &suggested) || !SetPixelFormat(win->src.hdc, ctx->format, &suggested))
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

    if (df_wgl_make_current(win->src.hdc, win->src.ctx.native->ctx) == false) {
        /*
                Windows may fail to set the pixel format if the window was already created,
                this tries to make a new window as a fallback
        */

        int length = GetWindowTextLengthW(win->src.window);
        char *name = NULL;
        if (length > 0) {
            WCHAR *buffer = (WCHAR *)DF_ALLOC(sizeof(WCHAR) * (size_t)(length));
            if (GetWindowTextW(win->src.window, buffer, length) > 0) {
                int32_t clength = df_create_utf8_from_wide_string_win32(buffer, NULL, 0);
                if (clength > 0) {
                    name = (char *)DF_ALLOC((size_t)clength + 1);
                    if (df_create_utf8_from_wide_string_win32(buffer, name, (size_t)clength) > 0) {
                        name[clength] = '\0';
                    } else {
                        DF_FREE(name);
                        name = NULL;
                    }
                }
                DF_FREE(buffer);
            }
        }

        df_os_window_close_platform(win);
        win = df_create_window_platform(name ? name : "", win->internal.flags, win);

        if (name)
            DF_FREE(name);

        win->src.ctx.native = ctx;
        win->src.gfxType = df_gfx_native_open_gl;

        if (!DescribePixelFormat(win->src.hdc, ctx->format, sizeof(suggested), &suggested) || !SetPixelFormat(win->src.hdc, ctx->format, &suggested))
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

        if (df_wgl_make_current(win->src.hdc, win->src.ctx.native->ctx) == false) {
            df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "failed to create OpenGL surface.");
            return false;
        }
    }

    df_os_window_swap_interval_open_gl(win, 0);
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");
    return true;
}

void df_delete_context_ptr_open_gl(DF_GlContext *ctx) {
    df_wgl_delete_context((HGLRC)ctx->ctx); /*!< delete OpenGL context */
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

void df_os_window_make_current_context_open_gl(DF_Window *win) {
    if (win == NULL)
        df_wgl_make_current(NULL, NULL);
    else
        df_wgl_make_current(win->src.hdc, (HGLRC)win->src.ctx.native->ctx);
}

void *df_get_current_context_open_gl(void) {
    return df_wgl_get_current_context();
}

void *df_get_current_surface_open_gl(void) {
    return df_wgl_get_current_dc();
}

void df_os_window_swap_buffers_open_gl(DF_Window *win) {
    DF_ASSERT(win->src.ctx.native);
    SwapBuffers(win->src.hdc);
}

void df_os_window_swap_interval_open_gl(DF_Window *win, int32_t swapInterval) {
    DF_ASSERT(win != NULL);
    void *ctx = df_get_current_context_open_gl();
    void *surf = df_get_current_surface_open_gl();
    if (ctx != win->src.ctx.native->ctx || surf != win->src.hdc)
        df_wgl_make_current(win->src.hdc, (HGLRC)win->src.ctx.native->ctx);

    if (df_wgl_swap_interval_ext == NULL || df_wgl_swap_interval_ext(swapInterval) == false)
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set swap interval");

    if (ctx != win->src.ctx.native->ctx || surf != win->src.hdc)
        df_wgl_make_current((HDC)surf, (HGLRC)ctx);
}
#    endif

#endif /* DF_WINDOWS */

/*
        End of Windows defines
*/

/*

        Start of MacOS defines


*/

#if defined(DF_MACOS)
/*
        based on silicon.h
        start of cocoa wrapper
*/

#    include <ApplicationServices/ApplicationServices.h>
#    include <CoreGraphics/CoreGraphics.h>
#    include <mach/mach_time.h>
#    include <objc/message.h>
#    include <objc/runtime.h>

#    include <Carbon/Carbon.h>

typedef TISInputSourceRef (*PFN_TISCopyCurrentKeyboardLayoutInputSource)(void);
PFN_TISCopyCurrentKeyboardLayoutInputSource TISCopyCurrentKeyboardLayoutInputSourceSrc;
#    define TISCopyCurrentKeyboardLayoutInputSource TISCopyCurrentKeyboardLayoutInputSourceSrc

typedef CFDataRef (*PFN_TISGetInputSourceProperty)(TISInputSourceRef, CFStringRef);
PFN_TISGetInputSourceProperty TISGetInputSourcePropertySrc;
#    define TISGetInputSourceProperty TISGetInputSourcePropertySrc

typedef uint8_t (*PFN_LMGetKbdType)(void);
PFN_LMGetKbdType LMGetKbdTypeSrc;
#    define LMGetKbdType LMGetKbdTypeSrc

CFStringRef kTISPropertyUnicodeKeyLayoutDataSrc;

#    define RSGL_NSPasteboardTypeURL "public.url"
#    define RSGL_NSPasteboardTypeFileURL "public.file-url"
#    define RSGL_NSPasteboardTypeString "public.utf8-plain-text"

#    ifndef __OBJC__
typedef CGRect NSRect;
typedef CGPoint NSPoint;
typedef CGSize NSSize;

typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef NSInteger NSModalResponse;

typedef enum NSRequestUserAttentionType { NSCriticalRequest = 0, NSInformationalRequest = 10 } NSRequestUserAttentionType;

typedef DF_ENUM(NSInteger, NSApplicationActivationPolicy){NSApplicationActivationPolicyRegular, NSApplicationActivationPolicyAccessory,
                                                          NSApplicationActivationPolicyProhibited};

typedef DF_ENUM(NSUInteger, NSBackingStoreType){NSBackingStoreRetained = 0, NSBackingStoreNonretained = 1, NSBackingStoreBuffered = 2};

typedef DF_ENUM(NSUInteger, NSWindowStyleMask){NSWindowStyleMaskBorderless = 0,
                                               NSWindowStyleMaskTitled = 1 << 0,
                                               NSWindowStyleMaskClosable = 1 << 1,
                                               NSWindowStyleMaskMiniaturizable = 1 << 2,
                                               NSWindowStyleMaskResizable = 1 << 3,
                                               NSWindowStyleMaskTexturedBackground = 1 << 8, /* deprecated */
                                               NSWindowStyleMaskUnifiedTitleAndToolbar = 1 << 12,
                                               NSWindowStyleMaskFullScreen = 1 << 14,
                                               NSWindowStyleMaskFullSizeContentView = 1 << 15,
                                               NSWindowStyleMaskUtilityWindow = 1 << 4,
                                               NSWindowStyleMaskDocModalWindow = 1 << 6,
                                               NSWindowStyleMaskNonactivatingpanel = 1 << 7,
                                               NSWindowStyleMaskHUDWindow = 1 << 13};

typedef DF_ENUM(NSUInteger,
                NSDragOperation){NSDragOperationNone = 0,    NSDragOperationCopy = 1,  NSDragOperationLink = 2,    NSDragOperationGeneric = 4,
                                 NSDragOperationPrivate = 8, NSDragOperationMove = 16, NSDragOperationDelete = 32, NSDragOperationEvery = (int)ULONG_MAX};

typedef DF_ENUM(NSInteger, NSOpenGLContextParameter){
    NSOpenGLContextParameterSwapInterval = 222,          /* 1 param.  0 -> Don't sync, 1 -> Sync to vertical retrace     */
    NSOpenGLContextParametectxaceOrder = 235,            /* 1 param.  1 -> Above Window (default), -1 -> Below Window    */
    NSOpenGLContextParametectxaceOpacity = 236,          /* 1 param.  1-> Surface is opaque (default), 0 -> non-opaque   */
    NSOpenGLContextParametectxaceBackingSize = 304,      /* 2 params.  Width/height of surface backing size              */
    NSOpenGLContextParameterReclaimResources = 308,      /* 0 params.                                                    */
    NSOpenGLContextParameterCurrentRendererID = 309,     /* 1 param.   Retrieves the current renderer ID                 */
    NSOpenGLContextParameterGPUVertexProcessing = 310,   /* 1 param.   Currently processing vertices with GPU (get)      */
    NSOpenGLContextParameterGPUFragmentProcessing = 311, /* 1 param.   Currently processing fragments with GPU (get)     */
    NSOpenGLContextParameterHasDrawable = 314,           /* 1 param.   bool returned if drawable is attached          */
    NSOpenGLContextParameterMPSwapsInFlight = 315,       /* 1 param.   Max number of swaps queued by the MP GL engine    */

    NSOpenGLContextParameterSwapRectangle API_DEPRECATED("", macos(10.0, 10.14)) = 200,        /* 4 params.  Set or get the swap rectangle {x, y, w, h} */
    NSOpenGLContextParameterSwapRectangleEnable API_DEPRECATED("", macos(10.0, 10.14)) = 201,  /* Enable or disable the swap rectangle */
    NSOpenGLContextParameterRasterizationEnable API_DEPRECATED("", macos(10.0, 10.14)) = 221,  /* Enable or disable all rasterization */
    NSOpenGLContextParameterStateValidation API_DEPRECATED("", macos(10.0, 10.14)) = 301,      /* Validate state for multi-screen functionality */
    NSOpenGLContextParametectxaceSurfaceVolatile API_DEPRECATED("", macos(10.0, 10.14)) = 306, /* 1 param.   Surface volatile state */
};

typedef DF_ENUM(NSInteger, NSWindowButton){
    NSWindowCloseButton = 0,        NSWindowMiniaturizeButton = 1,      NSWindowZoomButton = 2,       NSWindowToolbarButton = 3,
    NSWindowDocumentIconButton = 4, NSWindowDocumentVersionsButton = 6, NSWindowFullScreenButton = 7,
};

#        define NSTrackingMouseEnteredAndExited 0x01
#        define NSTrackingMouseMoved 0x02
#        define NSTrackingCursorUpdate 0x04
#        define NSTrackingActiveWhenFirstResponder 0x10
#        define NSTrackingActiveInKeyWindow 0x20
#        define NSTrackingActiveInActiveApp 0x40
#        define NSTrackingActiveAlways 0x80
#        define NSTrackingAssumeInside 0x100
#        define NSTrackingInVisibleRect 0x200
#        define NSTrackingEnabledDuringMouseDrag 0x400

enum {
    NSOpenGLPFAAllRenderers = 1,            /* choose from all available renderers          */
    NSOpenGLPFATripleBuffer = 3,            /* choose a triple buffered pixel format        */
    NSOpenGLPFADoubleBuffer = 5,            /* choose a double buffered pixel format        */
    NSOpenGLPFAAuxBuffers = 7,              /* number of aux buffers                        */
    NSOpenGLPFAColorSize = 8,               /* number of color buffer bits                  */
    NSOpenGLPFAAlphaSize = 11,              /* number of alpha component bits               */
    NSOpenGLPFADepthSize = 12,              /* number of depth buffer bits                  */
    NSOpenGLPFAStencilSize = 13,            /* number of stencil buffer bits                */
    NSOpenGLPFAAccumSize = 14,              /* number of accum buffer bits                  */
    NSOpenGLPFAMinimumPolicy = 51,          /* never choose smaller buffers than requested  */
    NSOpenGLPFAMaximumPolicy = 52,          /* choose largest buffers of type requested     */
    NSOpenGLPFASampleBuffers = 55,          /* number of multi sample buffers               */
    NSOpenGLPFASamples = 56,                /* number of samples per multi sample buffer    */
    NSOpenGLPFAAuxDepthStencil = 57,        /* each aux buffer has its own depth stencil    */
    NSOpenGLPFAColorFloat = 58,             /* color buffers store floating point pixels    */
    NSOpenGLPFAMultisample = 59,            /* choose multisampling                         */
    NSOpenGLPFASupersample = 60,            /* choose supersampling                         */
    NSOpenGLPFASampleAlpha = 61,            /* request alpha filtering                      */
    NSOpenGLPFARendererID = 70,             /* request renderer by ID                       */
    NSOpenGLPFANoRecovery = 72,             /* disable all failure recovery systems         */
    NSOpenGLPFAAccelerated = 73,            /* choose a hardware accelerated renderer       */
    NSOpenGLPFAClosestPolicy = 74,          /* choose the closest color buffer to request   */
    NSOpenGLPFABackingStore = 76,           /* back buffer contents are valid after swap    */
    NSOpenGLPFAScreenMask = 84,             /* bit mask of supported physical screens       */
    NSOpenGLPFAAllowOfflineRenderers = 96,  /* allow use of offline renderers               */
    NSOpenGLPFAAcceleratedCompute = 97,     /* choose a hardware accelerated compute device */
    NSOpenGLPFAOpenGLProfile = 99,          /* specify an OpenGL Profile to use             */
    NSOpenGLProfileVersionLegacy = 0x1000,  /* The requested profile is a legacy (pre-OpenGL 3.0) profile. */
    NSOpenGLProfileVersion3_2Core = 0x3200, /* The 3.2 Profile of OpenGL */
    NSOpenGLProfileVersion4_1Core = 0x3200, /* The 4.1 profile of OpenGL */
    NSOpenGLPFAVirtualScreenCount = 128,    /* number of virtual screens in this format     */
    NSOpenGLPFAStereo = 6,
    NSOpenGLPFAOffScreen = 53,
    NSOpenGLPFAFullScreen = 54,
    NSOpenGLPFASingleRenderer = 71,
    NSOpenGLPFARobust = 75,
    NSOpenGLPFAMPSafe = 78,
    NSOpenGLPFAWindow = 80,
    NSOpenGLPFAMultiScreen = 81,
    NSOpenGLPFACompliant = 83,
    NSOpenGLPFAPixelBuffer = 90,
    NSOpenGLPFARemotePixelBuffer = 91,
};

typedef DF_ENUM(NSUInteger, NSEventType){
    /* various types of events */
    NSEventTypeApplicationDefined = 15,
};
typedef NSUInteger NSEventMask;

typedef DF_ENUM(NSUInteger, NSEventModifierFlags){NSEventModifierFlagCapsLock = 1 << 16, NSEventModifierFlagShift = 1 << 17,
                                                  NSEventModifierFlagControl = 1 << 18,  NSEventModifierFlagOption = 1 << 19,
                                                  NSEventModifierFlagCommand = 1 << 20,  NSEventModifierFlagNumericPad = 1 << 21};

typedef DF_ENUM(NSUInteger, NSBitmapFormat){NSBitmapFormatAlphaFirst = 1 << 0,            /* 0 means is alpha last (RGBA, CMYKA, etc.) */
                                            NSBitmapFormatAlphaNonpremultiplied = 1 << 1, /* 0 means is premultiplied */
                                            NSBitmapFormatFloatingpointSamples = 1 << 2,  /* 0 is integer */

                                            NSBitmapFormatSixteenBitLittleEndian = (1 << 8),
                                            NSBitmapFormatThirtyTwoBitLittleEndian = (1 << 9),
                                            NSBitmapFormatSixteenBitBigEndian = (1 << 10),
                                            NSBitmapFormatThirtyTwoBitBigEndian = (1 << 11)};

#    else
#        import <AppKit/AppKit.h>
#        include <Foundation/Foundation.h>
#    endif /* notdef __OBJC__ */

#    ifdef __arm64__
/* ARM just uses objc_msgSend */
#        define abi_objc_msgSend_stret objc_msgSend
#        define abi_objc_msgSend_fpret objc_msgSend
#    else /* __i386__ */
/* x86 just uses abi_objc_msgSend_fpret and (NSColor *)objc_msgSend_id respectively */
#        define abi_objc_msgSend_stret objc_msgSend_stret
#        define abi_objc_msgSend_fpret objc_msgSend_fpret
#    endif

#    define NSAlloc(nsclass) objc_msgSend_id((id)nsclass, sel_registerName("alloc"))
#    define objc_msgSend_bool(x, y) ((BOOL (*)(id, SEL))objc_msgSend)((id)(x), (SEL)y)
#    define objc_msgSend_void(x, y) ((void (*)(id, SEL))objc_msgSend)((id)(x), (SEL)y)
#    define objc_msgSend_void_id(x, y, z) ((void (*)(id, SEL, id))objc_msgSend)((id)x, (SEL)y, (id)z)
#    define objc_msgSend_uint(x, y) ((NSUInteger (*)(id, SEL))objc_msgSend)((id)(x), (SEL)y)
#    define objc_msgSend_void_bool(x, y, z) ((void (*)(id, SEL, BOOL))objc_msgSend)((id)(x), (SEL)y, (BOOL)z)
#    define objc_msgSend_bool_void(x, y) ((BOOL (*)(id, SEL))objc_msgSend)((id)(x), (SEL)y)
#    define objc_msgSend_void_SEL(x, y, z) ((void (*)(id, SEL, SEL))objc_msgSend)((id)(x), (SEL)y, (SEL)z)
#    define objc_msgSend_id(x, y) ((id (*)(id, SEL))objc_msgSend)((id)(x), (SEL)y)
#    define objc_msgSend_id_id(x, y, z) ((id (*)(id, SEL, id))objc_msgSend)((id)(x), (SEL)y, (id)z)
#    define objc_msgSend_id_bool(x, y, z) ((BOOL (*)(id, SEL, id))objc_msgSend)((id)(x), (SEL)y, (id)z)
#    define objc_msgSend_int(x, y, z) ((id (*)(id, SEL, int))objc_msgSend)((id)(x), (SEL)y, (int)z)
#    define objc_msgSend_arr(x, y, z) ((id (*)(id, SEL, int))objc_msgSend)((id)(x), (SEL)y, (int)z)
#    define objc_msgSend_ptr(x, y, z) ((id (*)(id, SEL, void *))objc_msgSend)((id)(x), (SEL)y, (void *)z)
#    define objc_msgSend_class(x, y) ((id (*)(Class, SEL))objc_msgSend)((Class)(x), (SEL)y)
#    define objc_msgSend_class_char(x, y, z) ((id (*)(Class, SEL, char *))objc_msgSend)((Class)(x), (SEL)y, (char *)z)

#    define NSRelease(obj) objc_msgSend_void((id)obj, sel_registerName("release"))
id NSString_stringWithUTF8String(const char *str);

id NSString_stringWithUTF8String(const char *str) {
    return ((id (*)(id, SEL, const char *))objc_msgSend)((id)objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), str);
}

static float df_cocoa_y_transform(float y);

static float df_cocoa_y_transform(float y) {
    return (float)(CGDisplayBounds(CGMainDisplayID()).size.height - (double)y - (double)1.0f);
}

static void df_cocoa_fetch_rect(DF_Window *win);

static void df_cocoa_fetch_rect(DF_Window *win) {
    NSRect frame = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
    NSRect content = ((NSRect (*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

    win->x = (int32_t)content.origin.x;
    win->y = (int32_t)df_cocoa_y_transform((float)(content.origin.y + content.size.height - 1));
    win->w = (int32_t)content.size.width;
    win->h = (int32_t)content.size.height;
}

static const char *NSString_to_char(id str);

static const char *NSString_to_char(id str) {
    return ((const char *(*)(id, SEL))objc_msgSend)((id)(id)str, sel_registerName("UTF8String"));
}

unsigned char *NSBitmapImageRep_bitmapData(id imageRep);

unsigned char *NSBitmapImageRep_bitmapData(id imageRep) {
    return ((unsigned char *(*)(id, SEL))objc_msgSend)((id)imageRep, sel_registerName("bitmapData"));
}

id NSBitmapImageRep_initWithBitmapData(unsigned char **planes, NSInteger width, NSInteger height, NSInteger bps, NSInteger spp, bool alpha, bool isPlanar,
                                       const char *colorSpaceName, NSBitmapFormat bitmapFormat, NSInteger rowBytes, NSInteger pixelBits);

id NSBitmapImageRep_initWithBitmapData(unsigned char **planes, NSInteger width, NSInteger height, NSInteger bps, NSInteger spp, bool alpha, bool isPlanar,
                                       const char *colorSpaceName, NSBitmapFormat bitmapFormat, NSInteger rowBytes, NSInteger pixelBits) {
    SEL func = sel_registerName(
        "initWithBitmapDataPlanes:pixelsWide:pixelsHigh:bitsPerSample:samplesPerPixel:hasAlpha:isPlanar:colorSpaceName:bitmapFormat:bytesPerRow:bitsPerPixel:");

    return (id)((id (*)(id, SEL, unsigned char **, NSInteger, NSInteger, NSInteger, NSInteger, bool, bool, id, NSBitmapFormat, NSInteger,
                        NSInteger))objc_msgSend)(NSAlloc((id)objc_getClass("NSBitmapImageRep")), func, planes, width, height, bps, spp, alpha, isPlanar,
                                                 NSString_stringWithUTF8String(colorSpaceName), bitmapFormat, rowBytes, pixelBits);
}

id NSColor_colorWithSRGB(CGFloat red, CGFloat green, CGFloat blue, CGFloat alpha);

id NSColor_colorWithSRGB(CGFloat red, CGFloat green, CGFloat blue, CGFloat alpha) {
    Class nsclass = objc_getClass("NSColor");
    SEL func = sel_registerName("colorWithSRGBRed:green:blue:alpha:");
    return ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)((id)nsclass, func, red, green, blue, alpha);
}

id NSPasteboard_generalPasteboard(void);

id NSPasteboard_generalPasteboard(void) {
    return (id)objc_msgSend_id((id)objc_getClass("NSPasteboard"), sel_registerName("generalPasteboard"));
}

id *cstrToNSStringArray(char **strs, size_t len);

id *cstrToNSStringArray(char **strs, size_t len) {
    static id nstrs[6];
    size_t i;
    for (i = 0; i < len; i++)
        nstrs[i] = NSString_stringWithUTF8String(strs[i]);

    return nstrs;
}

const char *NSPasteboard_stringForType(id pasteboard, const char *dataType, size_t *len);

const char *NSPasteboard_stringForType(id pasteboard, const char *dataType, size_t *len) {
    SEL func = sel_registerName("stringForType:");
    id nsstr = NSString_stringWithUTF8String((const char *)dataType);
    id nsString = ((id (*)(id, SEL, id))objc_msgSend)(pasteboard, func, nsstr);
    const char *str = NSString_to_char(nsString);
    if (len != NULL)
        *len = (size_t)((NSUInteger (*)(id, SEL, int))objc_msgSend)(nsString, sel_registerName("maximumLengthOfBytesUsingEncoding:"), 4);
    return str;
}

id c_array_to_NSArray(void *array, size_t len);

id c_array_to_NSArray(void *array, size_t len) {
    return ((id (*)(id, SEL, void *, NSUInteger))objc_msgSend)(NSAlloc(objc_getClass("NSArray")), sel_registerName("initWithObjects:count:"), array, len);
}

void NSregisterForDraggedTypes(id view, const char **newTypes, size_t len);

void NSregisterForDraggedTypes(id view, const char **newTypes, size_t len) {
    id *ntypes = cstrToNSStringArray((char **)newTypes, len);

    id array = c_array_to_NSArray(ntypes, len);
    objc_msgSend_void_id(view, sel_registerName("registerForDraggedTypes:"), array);
    NSRelease(array);
}

NSInteger NSPasteBoard_declareTypes(id pasteboard, const char **newTypes, size_t len, void *owner);

NSInteger NSPasteBoard_declareTypes(id pasteboard, const char **newTypes, size_t len, void *owner) {
    id *ntypes = cstrToNSStringArray((char **)newTypes, len);

    SEL func = sel_registerName("declareTypes:owner:");

    id array = c_array_to_NSArray(ntypes, len);

    NSInteger output = ((NSInteger (*)(id, SEL, id, void *))objc_msgSend)(pasteboard, func, array, owner);
    NSRelease(array);

    return output;
}

/*
        End of cocoa wrapper
*/

static id df_osx_custom_init_with_df_window(id self, SEL _cmd, DF_Window *win) {
    DF_UNUSED(_cmd);
    struct objc_super s = {self, class_getSuperclass(object_getClass(self))};

    self = ((id (*)(struct objc_super *, SEL))objc_msgSendSuper)(&s, sel_registerName("init"));
    if (self == nil)
        return nil;

    df_osx_init_view(win, (void *)self);
    return self;
}

static void df_osx_update_tracking_areas(id self, SEL _cmd) {
    DF_UNUSED(_cmd);
    id trackingArea = NULL;

    object_getInstanceVariable(self, (const char *)"trackingArea", (void **)&trackingArea);
    if (trackingArea != NULL) {
        ((void (*)(id, SEL, id))objc_msgSend)((id)self, sel_registerName("removeTrackingArea:"), trackingArea);
        NSRelease(trackingArea);
    }

    trackingArea = ((id (*)(id, SEL, NSRect, NSUInteger, id, id))objc_msgSend)(
        NSAlloc(objc_getClass("NSTrackingArea")), sel_registerName("initWithRect:options:owner:userInfo:"),
        ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)self, sel_registerName("bounds")),
        NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingEnabledDuringMouseDrag | NSTrackingCursorUpdate | NSTrackingInVisibleRect |
            NSTrackingAssumeInside | NSTrackingActiveAlways,
        self, nil);

    object_setInstanceVariable(self, "trackingArea", trackingArea);
    ((void (*)(id, SEL, id))objc_msgSend)((id)self, sel_registerName("addTrackingArea:"), trackingArea);

    struct objc_super s = {self, class_getSuperclass(object_getClass(self))};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&s, sel_registerName("updateTrackingAreas"));
}

static void df_osx_view_dealloc(id self, SEL _cmd) {
    DF_UNUSED(_cmd);
    struct objc_super super = {self, class_getSuperclass(object_getClass(self))};
    id trackingArea = NULL;
    id markedText = NULL;
    object_getInstanceVariable(self, (const char *)"trackingArea", (void **)&trackingArea);
    object_getInstanceVariable(self, (const char *)"markedText", (void **)&markedText);

    if (trackingArea != NULL)
        NSRelease(trackingArea);
    if (markedText != NULL)
        NSRelease(markedText);

    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&super, sel_registerName("dealloc"));
}

static BOOL df_osx_window_should_close(id self, SEL _cmd, id sender) {
    DF_UNUSED(_cmd);
    DF_UNUSED(sender);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, (const char *)"DF_Window", (void **)&win);
    if (win == NULL)
        return true;

    DF_WINDOW_CLOSE_CALLBACK(win);
    return false;
}

static BOOL df_osx_accepts_first_responder(id self, SEL _cmd) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    return true;
}

static BOOL df_osx_perform_key_equivalent(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, (const char *)"DF_Window", (void **)&win);
    if (win == NULL)
        return true;

    /* claim and emit consumed key combinations so they aren't missed (hack borrowed from GLFW (I'm not giving it back)) */
    uint32_t key = (uint16_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));
    DF_Key value = (uint8_t)df_key_from_native(key);

    uint32_t flags = (uint32_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("modifierFlags"));
    DF_KEY_UPDATE_KEY_MODS_EX(win, ((uint32_t)(flags & NSEventModifierFlagCapsLock) % 255), ((flags & NSEventModifierFlagNumericPad) % 255),
                              ((flags & NSEventModifierFlagControl) % 255), ((flags & NSEventModifierFlagOption) % 255),
                              ((flags & NSEventModifierFlagShift) % 255), ((flags & NSEventModifierFlagCommand) % 255), 0);

    bool repeat = df_is_key_down(value);

    if (win->internal.mod & DF_MOD_CONTROL) {
        if (key == DF_KEY_TAB || key == DF_KEY_ESCAPE) {
            DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);
            return YES;
        }
    }

    if (win->internal.mod & DF_MOD_SUPER) {
        if (key == DF_KEY_PERIOD) {
            DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);
            return YES;
        }
    }

    struct objc_super s = {self, class_getSuperclass(object_getClass(self))};
    return ((bool (*)(struct objc_super *, SEL, id))objc_msgSendSuper)(&s, sel_registerName("performKeyEquivalent:"), event);
}

static BOOL df_osx_accepts_first_mouse(id self, SEL _cmd, id event) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    DF_UNUSED(event);
    return true;
}

static NSDragOperation df_osx_dragging_entered(id self, SEL sel, id sender) {
    DF_UNUSED(sel);

    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return 0;

    NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(sender, sel_registerName("draggingLocation"));
    df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_ENTER, (int32_t)p.x, (int32_t)(win->h - p.y));
    return NSDragOperationCopy;
}

static NSDragOperation df_osx_dragging_updated(id self, SEL sel, id sender) {
    DF_UNUSED(sel);

    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return 0;
    if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG))
        return NSDragOperationCopy;

    NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(sender, sel_registerName("draggingLocation"));
    df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_MOVE, (int32_t)p.x, (int32_t)(win->h - p.y));
    return NSDragOperationCopy;
}

static BOOL df_osx_prepare_for_drag_operation(id self) {
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL || (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG)))
        return true;

    if (!(win->internal.flags & DF_WINDOW_ALLOW_DND)) {
        return false;
    }

    return true;
}

static void df_osx_dragging_ended(id self, SEL sel, id sender) {
    DF_UNUSED(sel);

    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;
    if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG))
        return;

    NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(sender, sel_registerName("draggingLocation"));
    df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_EXIT, (int32_t)p.x, (int32_t)(win->h - p.y));
    return;
}

static BOOL df_osx_perform_drag_operation(id self, SEL sel, id sender) {
    DF_UNUSED(sender);
    DF_UNUSED(self);
    DF_UNUSED(sel);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL || (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG)))
        return false;

    /* id pasteBoard = objc_msgSend_id(sender, sel_registerName("draggingPasteboard")); */

    id pasteBoard = objc_msgSend_id(sender, sel_registerName("draggingPasteboard"));

    /* Get the types of data available on the pasteboard */
    id types = objc_msgSend_id(pasteBoard, sel_registerName("types"));

    /* Get the string type for file URLs */
    id fileURLsType = objc_msgSend_class_char(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), "NSFilenamesPboardType");

    /* Check if the pasteboard contains file URLs */
    if (objc_msgSend_id_bool(types, sel_registerName("containsObject:"), fileURLsType) == 0) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_CLIPBOARD, "No files found on the pasteboard.");
        return 0;
    }

    id propertyList = objc_msgSend_id_id(pasteBoard, sel_registerName("propertyListForType:"), fileURLsType);

    if (objc_msgSend_id_bool(propertyList, sel_registerName("isKindOfClass:"), objc_getClass("NSString"))) {
        int string_count = ((int (*)(id, SEL))objc_msgSend)(propertyList, sel_registerName("length"));
        const char *filePath = ((const char *(*)(id, SEL))objc_msgSend)(propertyList, sel_registerName("UTF8String"));
        df_data_drop_callback(win, filePath, (size_t)string_count + 1, DF_DATA_FILE);
        /*} if (objc_msgSend_id_bool(propertyList, sel_registerName("isKindOfClass:"), objc_getClass("NSData"))) { */
    }
    if (objc_msgSend_id_bool(propertyList, sel_registerName("isKindOfClass:"), objc_getClass("NSArray")) == false)
        return false;

    int count = ((int (*)(id, SEL))objc_msgSend)(propertyList, sel_registerName("count"));

    if (count == 0)
        return 0;

    uint32_t i;
    for (i = 0; i < (uint32_t)count; i++) {
        id fileURL = objc_msgSend_arr(propertyList, sel_registerName("objectAtIndex:"), i);
        const char *filePath = ((const char *(*)(id, SEL))objc_msgSend)(fileURL, sel_registerName("UTF8String"));
        int string_count = ((int (*)(id, SEL))objc_msgSend)(fileURL, sel_registerName("length"));

        df_data_drop_callback(win, filePath, (size_t)string_count + 1, DF_DATA_FILE);
    }

    return false;
}

#    ifndef DF_NO_IOKIT
#        include <IOKit/IOKitLib.h>

static float df_osx_get_fallback_refresh_rate(CGDirectDisplayID displayID);

static float df_osx_get_fallback_refresh_rate(CGDirectDisplayID displayID) {
    float refreshRate = 0;
    io_iterator_t it;
    io_service_t service;
    CFNumberRef indexRef, clockRef, countRef;
    uint32_t clock, count;

#        ifdef kIOMainPortDefault
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOFramebuffer"), &it) != 0)
#        elif defined(kIOMasterPortDefault)
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOFramebuffer"), &it) != 0)
#        endif
        return false;

    while ((service = IOIteratorNext(it)) != 0) {
        uint32_t index;
        indexRef = (CFNumberRef)IORegistryEntryCreateCFProperty(service, CFSTR("IOFramebufferOpenGLIndex"), kCFAllocatorDefault, kNilOptions);
        if (indexRef == 0)
            continue;

        if (CFNumberGetValue(indexRef, kCFNumberIntType, &index) && CGOpenGLDisplayMaskToDisplayID(1 << index) == displayID) {
            CFRelease(indexRef);
            break;
        }

        CFRelease(indexRef);
    }

    if (service) {
        clockRef = (CFNumberRef)IORegistryEntryCreateCFProperty(service, CFSTR("IOFBCurrentPixelClock"), kCFAllocatorDefault, kNilOptions);
        if (clockRef) {
            if (CFNumberGetValue(clockRef, kCFNumberIntType, &clock) && clock) {
                countRef = (CFNumberRef)IORegistryEntryCreateCFProperty(service, CFSTR("IOFBCurrentPixelCount"), kCFAllocatorDefault, kNilOptions);
                if (countRef && CFNumberGetValue(countRef, kCFNumberIntType, &count) && count) {
                    refreshRate = (float)((double)clock / (double)count);
                    CFRelease(countRef);
                }
            }
            CFRelease(clockRef);
        }
    }

    IOObjectRelease(it);
    return refreshRate;
}
#    endif

static void df_osx_did_change_screen_parameters(id self, SEL _cmd, id notification) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    DF_UNUSED(notification);
    df_poll_monitors();
}

static NSUInteger df_osx_application_should_terminate(id self, SEL _cmd, id sender) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    DF_UNUSED(sender);

    id windows = objc_msgSend_id(df_plat->NSApp, sel_registerName("windows"));
    NSUInteger count = (NSUInteger)objc_msgSend_uint(windows, sel_registerName("count"));

    for (unsigned long i = 0; i < count; i++) {
        id window = ((id (*)(id, SEL, int))objc_msgSend)(windows, sel_registerName("objectAtIndex:"), (int)i);
        id delegate = ((id (*)(id, SEL))objc_msgSend)(window, sel_registerName("delegate"));
        ((void (*)(id, SEL, id))objc_msgSend)(delegate, sel_registerName("windowShouldClose:"), window);
    }

    return 0; /* NSTerminateCancel */
}

static void df_osx_window_deminiaturize(id self, SEL sel, id notification) {
    DF_UNUSED(sel);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);
}

static void df_osx_window_miniaturize(id self, SEL sel, id notification) {
    DF_UNUSED(sel);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_WINDOW_MINIMIZED_CALLBACK(win);
}

static void df_osx_window_became_key(id self, SEL sel, id notification) {
    DF_UNUSED(sel);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_WINDOW_FOCUS_CALLBACK(win, true);
}

static void df_osx_window_resign_key(id self, SEL sel, id notification) {
    DF_UNUSED(sel);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_WINDOW_FOCUS_CALLBACK(win, false);
}

static void df_osx_did_window_resize(id self, SEL _cmd, id notification) {
    DF_UNUSED(_cmd);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    NSRect frame;
    if (win->src.view)
        frame = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));
    else
        return;

    if (frame.size.width == 0 || frame.size.height == 0)
        return;
    win->w = (int32_t)frame.size.width;
    win->h = (int32_t)frame.size.height;

    DF_Monitor *mon = df_os_window_get_monitor(win);
    if (mon == NULL)
        return;

    if (df_os_window_is_maximized(win) == true) {
        DF_WINDOW_MAXIMIZED_CALLBACK(win, 0, 0, win->w, win->h);
    } else if (win->internal.flags & DF_WINDOW_MAXIMIZE) {
        DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);
    }

    DF_WINDOW_RESIZED_CALLBACK(win, win->w, win->h);
}

static void df_osx_window_move(id self, SEL sel, id notification) {
    DF_UNUSED(sel);
    DF_UNUSED(notification);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    NSRect frame = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
    NSRect content = ((NSRect (*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

    float y = df_cocoa_y_transform((float)(content.origin.y + content.size.height - 1));

    DF_WINDOW_MOVED_CALLBACK(win, (int32_t)content.origin.x, (int32_t)y);
}

static void df_osx_view_did_change_backing_properties(id self, SEL _cmd) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_Monitor *mon = df_os_window_get_monitor(win);
    if (mon == NULL)
        return;

    df_scale_updated_callback(win, mon->scaleX, mon->scaleY);
}

static BOOL df_osx_wants_update_layer(id self, SEL _cmd) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    return YES;
}

static void df_osx_update_layer(id self, SEL _cmd) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;
    DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
}

static void df_osx_draw_rect(id self, SEL _cmd, CGRect rect) {
    DF_UNUSED(rect);
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    float y = df_cocoa_y_transform((float)(rect.size.height - 1));

    DF_WINDOW_REFRESH_CALLBACK(win, (int32_t)rect.origin.x, (int32_t)y, (int32_t)rect.size.width, (int32_t)rect.size.height);
}

static void df_osx_mouse_entered(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow"));
    DF_MOUSE_ICON_NOTIFY_CALLBACK(win, (int32_t)p.x, (int32_t)(win->h - p.y), 1);
}

static void df_osx_mouse_exited(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_UNUSED(event);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, false);
}

static void df_osx_key_down(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL || !(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG))
        return;

    uint32_t key = (uint16_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));

    DF_Key value = (uint8_t)df_key_from_native(key);
    bool repeat = df_is_key_down(value);

    DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);

    id nsstring = ((id (*)(id, SEL))objc_msgSend)(event, sel_registerName("charactersIgnoringModifiers"));
    const char *string = NSString_to_char(nsstring);
    size_t count = (size_t)((int (*)(id, SEL))objc_msgSend)(nsstring, sel_registerName("length"));

    for (size_t index = 0; index < count; DF_KEY_CHAR_CALLBACK(win, df_decode_utf8(&string[index], &index)))
        ;
}

static void df_osx_key_up(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL || !(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG))
        return;

    uint32_t key = (uint16_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));

    DF_Key value = (uint8_t)df_key_from_native(key);

    DF_KEY_CALLBACK(win, value, win->internal.mod, false, 0);
}

static void df_osx_flags_changed(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    DF_Key value = 0;
    bool pressed = false;

    uint32_t flags = (uint32_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("modifierFlags"));
    DF_KEY_UPDATE_KEY_MODS_EX(win, ((uint32_t)(flags & NSEventModifierFlagCapsLock) % 255), ((flags & NSEventModifierFlagNumericPad) % 255),
                              ((flags & NSEventModifierFlagControl) % 255), ((flags & NSEventModifierFlagOption) % 255),
                              ((flags & NSEventModifierFlagShift) % 255), ((flags & NSEventModifierFlagCommand) % 255), 0);
    uint8_t i;
    for (i = 0; i < 9; i++)
        df_plat->keyboard[i + DF_KEY_CAPS_LOCK].prev = df_plat->keyboard[i + DF_KEY_CAPS_LOCK].current;

    for (i = 0; i < 5; i++) {
        uint32_t shift = (1 << (i + 16));
        DF_Key key = i + DF_KEY_CAPS_LOCK;
        if ((flags & shift) && !df_is_key_down((uint8_t)key)) {
            pressed = true;
            value = (uint8_t)key;
            break;
        }
        if (!(flags & shift) && df_is_key_down((uint8_t)key)) {
            pressed = false;
            value = (uint8_t)key;
            break;
        }
    }

    DF_KEY_CALLBACK(win, value, win->internal.mod, df_is_key_down(value) && pressed, pressed);

    if (value != DF_KEY_CAPS_LOCK) {
        DF_KEY_CALLBACK(win, value + 4, win->internal.mod, df_is_key_down(value + 4) && pressed, pressed);
    }
}

static void df_osx_mouse_moved(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow"));

    CGFloat vecX = ((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("deltaX"));
    CGFloat vecY = ((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("deltaY"));

    DF_MOUSE_ICON_MOTION_CALLBACK(win, (int32_t)p.x, (int32_t)(win->h - p.y));
    df_raw_motion_callback(win, (float)vecX, (float)vecY);
}

static void df_osx_mouse_down(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    uint32_t buttonNumber = (uint32_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("buttonNumber"));

    DF_MouseButton value = 0;
    switch (buttonNumber) {
    case 0:
        value = DF_MOUSE_LEFT;
        break;
    case 1:
        value = DF_MOUSE_RIGHT;
        break;
    case 2:
        value = DF_MOUSE_MIDDLE;
        break;
    default:
        value = (uint8_t)buttonNumber;
    }

    DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 1);
}

static void df_osx_mouse_up(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    uint32_t buttonNumber = (uint32_t)((uint32_t (*)(id, SEL))objc_msgSend)(event, sel_registerName("buttonNumber"));

    DF_MouseButton value = 0;
    switch (buttonNumber) {
    case 0:
        value = DF_MOUSE_LEFT;
        break;
    case 1:
        value = DF_MOUSE_RIGHT;
        break;
    case 2:
        value = DF_MOUSE_MIDDLE;
        break;
    default:
        value = (uint8_t)buttonNumber;
    }

    DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 0);
}

static void df_osx_scroll_wheel(id self, SEL _cmd, id event) {
    DF_UNUSED(_cmd);
    DF_Window *win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void **)&win);
    if (win == NULL)
        return;

    CGFloat deltaX = ((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("scrollingDeltaX"));
    CGFloat deltaY = ((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("scrollingDeltaY"));

    if (objc_msgSend_bool(event, sel_registerName("hasPreciseScrollingDeltas"))) {
        deltaX *= (CGFloat)0.1;
        deltaY *= (CGFloat)0.1;
    }

    DF_MOUSE_ICON_SCROLL_CALLBACK(win, (float)deltaX, (float)deltaY);
}

static BOOL df_osx_can_become_key_window(id self, SEL _cmd);

static BOOL df_osx_can_become_key_window(id self, SEL _cmd) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    return YES;
}

static BOOL df_osx_can_become_main_window(id self, SEL _cmd);

static BOOL df_osx_can_become_main_window(id self, SEL _cmd) {
    DF_UNUSED(self);
    DF_UNUSED(_cmd);
    return YES;
}

bool df_create_surface_ptr(uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface) {
    surface->data = data;
    surface->w = w;
    surface->h = h;
    surface->format = format;
    surface->native.format = DF_FORMAT_RGBA8;

    surface->native.buffer = (uint8_t *)DF_ALLOC((size_t)(w * h * 4));
    return true;
}

void df_surface_free_ptr(DF_Surface *surface) {
    DF_FREE(surface->native.buffer);
}

void df_os_window_blit_surface(DF_Window *win, DF_Surface *surface) {
    int minW = DF_MIN(win->w, surface->w);
    int minH = DF_MIN(win->h, surface->h);

    DF_Monitor *mon = df_os_window_get_monitor(win);
    if (mon == NULL)
        return;

    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    minW = (int32_t)((float)minW * mon->pixelRatio);
    minH = (int32_t)((float)minH * mon->pixelRatio);

    surface->native.rep = (void *)NSBitmapImageRep_initWithBitmapData(&surface->native.buffer, minW, minH, 8, 4, true, false, "NSDeviceRGBColorSpace", 1 << 1,
                                                                      (uint32_t)surface->w * 4, 32);

    NSSize size = (NSSize){(double)minW, (double)minH};
    id image = ((id (*)(id, SEL, NSSize))objc_msgSend)((id)NSAlloc(objc_getClass("NSImage")), sel_getUid("initWithSize:"), size);

    df_copy_image_data(NSBitmapImageRep_bitmapData((id)surface->native.rep), surface->w, minH, DF_FORMAT_RGBA8, surface->data, surface->native.format,
                       surface->convertFunc);
    ((void (*)(id, SEL, id))objc_msgSend)((id)image, sel_getUid("addRepresentation:"), (id)surface->native.rep);

    id layer = ((id (*)(id, SEL))objc_msgSend)((id)win->src.view, sel_getUid("layer"));
    ((void (*)(id, SEL, id))objc_msgSend)(layer, sel_getUid("setContents:"), (id)image);

    NSRelease(image);
    NSRelease(surface->native.rep);

    objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

void df_os_window_set_layer_osx(DF_Window *win, void *layer) {
    objc_msgSend_void_id((id)win->src.view, sel_registerName("setLayer:"), (id)layer);
}

void *df_get_layer_osx(void) {
    return objc_msgSend_class((id)objc_getClass("CAMetalLayer"), (SEL)sel_registerName("layer"));
}

void DF_INIT_KEYCODES_PLATFORM(void) {
    df_plat->keycodes[0x1D] = DF_KEY_0;
    df_plat->keycodes[0x12] = DF_KEY_1;
    df_plat->keycodes[0x13] = DF_KEY_2;
    df_plat->keycodes[0x14] = DF_KEY_3;
    df_plat->keycodes[0x15] = DF_KEY_4;
    df_plat->keycodes[0x17] = DF_KEY_5;
    df_plat->keycodes[0x16] = DF_KEY_6;
    df_plat->keycodes[0x1A] = DF_KEY_7;
    df_plat->keycodes[0x1C] = DF_KEY_8;
    df_plat->keycodes[0x19] = DF_KEY_9;
    df_plat->keycodes[0x00] = DF_KEY_A;
    df_plat->keycodes[0x0B] = DF_KEY_B;
    df_plat->keycodes[0x08] = DF_KEY_C;
    df_plat->keycodes[0x02] = DF_KEY_D;
    df_plat->keycodes[0x0E] = DF_KEY_E;
    df_plat->keycodes[0x03] = DF_KEY_F;
    df_plat->keycodes[0x05] = DF_KEY_G;
    df_plat->keycodes[0x04] = DF_KEY_H;
    df_plat->keycodes[0x22] = DF_KEY_I;
    df_plat->keycodes[0x26] = DF_KEY_J;
    df_plat->keycodes[0x28] = DF_KEY_K;
    df_plat->keycodes[0x25] = DF_KEY_L;
    df_plat->keycodes[0x2E] = DF_KEY_M;
    df_plat->keycodes[0x2D] = DF_KEY_N;
    df_plat->keycodes[0x1F] = DF_KEY_O;
    df_plat->keycodes[0x23] = DF_KEY_P;
    df_plat->keycodes[0x0C] = DF_KEY_Q;
    df_plat->keycodes[0x0F] = DF_KEY_R;
    df_plat->keycodes[0x01] = DF_KEY_S;
    df_plat->keycodes[0x11] = DF_KEY_T;
    df_plat->keycodes[0x20] = DF_KEY_U;
    df_plat->keycodes[0x09] = DF_KEY_V;
    df_plat->keycodes[0x0D] = DF_KEY_W;
    df_plat->keycodes[0x07] = DF_KEY_X;
    df_plat->keycodes[0x10] = DF_KEY_Y;
    df_plat->keycodes[0x06] = DF_KEY_Z;
    df_plat->keycodes[0x27] = DF_KEY_APOSTROPHE;
    df_plat->keycodes[0x2A] = DF_KEY_BACK_SLASH;
    df_plat->keycodes[0x2B] = DF_KEY_COMMA;
    df_plat->keycodes[0x18] = DF_KEY_EQUALS;
    df_plat->keycodes[0x32] = DF_KEY_BACKTICK;
    df_plat->keycodes[0x21] = DF_KEY_BRACKET;
    df_plat->keycodes[0x1B] = DF_KEY_MINUS;
    df_plat->keycodes[0x2F] = DF_KEY_PERIOD;
    df_plat->keycodes[0x1E] = DF_KEY_CLOSE_BRACKET;
    df_plat->keycodes[0x29] = DF_KEY_SEMICOLON;
    df_plat->keycodes[0x2C] = DF_KEY_SLASH;
    df_plat->keycodes[0x0A] = DF_KEY_WORLD1;
    df_plat->keycodes[0x33] = DF_KEY_BACK_SPACE;
    df_plat->keycodes[0x39] = DF_KEY_CAPS_LOCK;
    df_plat->keycodes[0x75] = DF_KEY_DELETE;
    df_plat->keycodes[0x7D] = DF_KEY_DOWN;
    df_plat->keycodes[0x77] = DF_KEY_END;
    df_plat->keycodes[0x24] = DF_KEY_ENTER;
    df_plat->keycodes[0x35] = DF_KEY_ESCAPE;
    df_plat->keycodes[0x7A] = DF_KEY_F1;
    df_plat->keycodes[0x78] = DF_KEY_F2;
    df_plat->keycodes[0x63] = DF_KEY_F3;
    df_plat->keycodes[0x76] = DF_KEY_F4;
    df_plat->keycodes[0x60] = DF_KEY_F5;
    df_plat->keycodes[0x61] = DF_KEY_F6;
    df_plat->keycodes[0x62] = DF_KEY_F7;
    df_plat->keycodes[0x64] = DF_KEY_F8;
    df_plat->keycodes[0x65] = DF_KEY_F9;
    df_plat->keycodes[0x6D] = DF_KEY_F10;
    df_plat->keycodes[0x67] = DF_KEY_F11;
    df_plat->keycodes[0x6F] = DF_KEY_F12;
    df_plat->keycodes[0x69] = DF_KEY_PRINT_SCREEN;
    df_plat->keycodes[0x6B] = DF_KEY_F14;
    df_plat->keycodes[0x71] = DF_KEY_F15;
    df_plat->keycodes[0x6A] = DF_KEY_F16;
    df_plat->keycodes[0x40] = DF_KEY_F17;
    df_plat->keycodes[0x4F] = DF_KEY_F18;
    df_plat->keycodes[0x50] = DF_KEY_F19;
    df_plat->keycodes[0x5A] = DF_KEY_F20;
    df_plat->keycodes[0x73] = DF_KEY_HOME;
    df_plat->keycodes[0x72] = DF_KEY_INSERT;
    df_plat->keycodes[0x7B] = DF_KEY_LEFT;
    df_plat->keycodes[0x3A] = DF_KEY_ALT_L;
    df_plat->keycodes[0x3B] = DF_KEY_CONTROL_L;
    df_plat->keycodes[0x38] = DF_KEY_SHIFT_L;
    df_plat->keycodes[0x37] = DF_KEY_SUPER_L;
    df_plat->keycodes[0x6E] = DF_KEY_MENU;
    df_plat->keycodes[0x47] = DF_KEY_NUM_LOCK;
    df_plat->keycodes[0x79] = DF_KEY_PAGE_DOWN;
    df_plat->keycodes[0x74] = DF_KEY_PAGE_UP;
    df_plat->keycodes[0x7C] = DF_KEY_RIGHT;
    df_plat->keycodes[0x3D] = DF_KEY_ALT_R;
    df_plat->keycodes[0x3E] = DF_KEY_CONTROL_R;
    df_plat->keycodes[0x3C] = DF_KEY_SHIFT_R;
    df_plat->keycodes[0x36] = DF_KEY_SUPER_R;
    df_plat->keycodes[0x31] = DF_KEY_SPACE;
    df_plat->keycodes[0x30] = DF_KEY_TAB;
    df_plat->keycodes[0x7E] = DF_KEY_UP;
    df_plat->keycodes[0x52] = DF_KEY_PAD0;
    df_plat->keycodes[0x53] = DF_KEY_PAD1;
    df_plat->keycodes[0x54] = DF_KEY_PAD2;
    df_plat->keycodes[0x55] = DF_KEY_PAD3;
    df_plat->keycodes[0x56] = DF_KEY_PAD4;
    df_plat->keycodes[0x57] = DF_KEY_PAD5;
    df_plat->keycodes[0x58] = DF_KEY_PAD6;
    df_plat->keycodes[0x59] = DF_KEY_PAD7;
    df_plat->keycodes[0x5B] = DF_KEY_PAD8;
    df_plat->keycodes[0x5C] = DF_KEY_PAD9;
    df_plat->keycodes[0x45] = DF_KEY_PAD_PLUS;
    df_plat->keycodes[0x41] = DF_KEY_PAD_PERIOD;
    df_plat->keycodes[0x4B] = DF_KEY_PAD_SLASH;
    df_plat->keycodes[0x4C] = DF_KEY_PAD_RETURN;
    df_plat->keycodes[0x51] = DF_KEY_PAD_EQUAL;
    df_plat->keycodes[0x43] = DF_KEY_PAD_MULTIPLY;
    df_plat->keycodes[0x4E] = DF_KEY_PAD_MINUS;
}

int32_t DF_INIT_PLATFORM(const char *className, DF_InitFlags flags) {
    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    DF_UNUSED(className);
    DF_UNUSED(flags);
    df_plat->tisBundle = (void *)CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));

    TISGetInputSourcePropertySrc =
        (PFN_TISGetInputSourceProperty)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("TISGetInputSourceProperty"));
    TISCopyCurrentKeyboardLayoutInputSourceSrc = (PFN_TISCopyCurrentKeyboardLayoutInputSource)CFBundleGetFunctionPointerForName(
        (CFBundleRef)df_plat->tisBundle, CFSTR("TISCopyCurrentKeyboardLayoutInputSource"));
    LMGetKbdTypeSrc = (PFN_LMGetKbdType)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("LMGetKbdType"));

    CFStringRef *cfStr = (CFStringRef *)CFBundleGetDataPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("kTISPropertyUnicodeKeyLayoutData"));
    ;
    if (cfStr)
        kTISPropertyUnicodeKeyLayoutDataSrc = *cfStr;
    df_plat->NSApp = objc_msgSend_id(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
    ((void (*)(id, SEL, NSUInteger))objc_msgSend)((id)df_plat->NSApp, sel_registerName("setActivationPolicy:"), NSApplicationActivationPolicyRegular);
    /* Note about addMethod strings
     * @ -> id, : -> SEL, B -> bool
     * a basic char is a c-type, capital letter = unsigned, ^ = pointer
     * e.g. i = int, I = unsigned int c = char, C = unsigned char and ^C = unsigned char*
     * most functions start with v@: because it's `void function(id self, SEL _cmd)
     */

    df_plat->customNSAppDelegateClass = objc_allocateClassPair(objc_getClass("NSObject"), "DFNSAppDelegate", 0);
    if (df_plat->customNSAppDelegateClass == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, "failed to create DFNSAppDelegate class");
        return -1;
    }

    class_addMethod((Class)df_plat->customNSAppDelegateClass, sel_registerName("applicationDidChangeScreenParameters:"),
                    (IMP)df_osx_did_change_screen_parameters, "v@:@");
    class_addMethod((Class)df_plat->customNSAppDelegateClass, sel_registerName("applicationShouldTerminate:"), (IMP)df_osx_application_should_terminate, "@:@");
    objc_registerClassPair((Class)df_plat->customNSAppDelegateClass);
    df_plat->customNSAppDelegate = objc_msgSend_id(NSAlloc(df_plat->customNSAppDelegateClass), sel_registerName("init"));

    objc_msgSend_void_id(df_plat->NSApp, sel_registerName("setDelegate:"), df_plat->customNSAppDelegate);

    objc_msgSend_void(df_plat->NSApp, sel_registerName("finishLaunching"));

    df_plat->customViewClasses[0] = objc_allocateClassPair(objc_getClass("NSView"), "DFCustomView", 0);
    df_plat->customViewClasses[1] = objc_allocateClassPair(objc_getClass("NSOpenGLView"), "DFOpenGLCustomView", 0);
    for (size_t i = 0; i < 2; i++) {
        if (df_plat->customViewClasses[i] == NULL) {
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME,
                              (i == 0) ? "failed to create DFCustomView class" : "failed to create DFOpenGLCustomView class");
            return -1;
        }

        DF_ASSERT((sizeof(DF_Window *) <=
                   8)); /* some future where pointers are greater than 8 bytes (64-bit) (I'm pretty sure much more will be broken if this is the case) */
        class_addIvar((Class)df_plat->customViewClasses[i], "DF_Window", sizeof(DF_Window *), (sizeof(DF_Window *) == 8) ? 3 : 2, "^v");
        class_addIvar((Class)df_plat->customViewClasses[i], "trackingArea", sizeof(id), (sizeof(id) == 8) ? 3 : 2, "^v");
        class_addIvar((Class)df_plat->customViewClasses[i], "markedText", sizeof(id), (sizeof(id) == 8) ? 3 : 2, "^v");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("acceptsFirstMouse:"), (IMP)df_osx_accepts_first_mouse, "B@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("drawRect:"), (IMP)df_osx_draw_rect, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("viewDidChangeBackingProperties"),
                        (IMP)df_osx_view_did_change_backing_properties, "v@:");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseDown:"), (IMP)df_osx_mouse_down, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("rightMouseDown:"), (IMP)df_osx_mouse_down, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("otherMouseDown:"), (IMP)df_osx_mouse_down, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseUp:"), (IMP)df_osx_mouse_up, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("rightMouseUp:"), (IMP)df_osx_mouse_up, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("otherMouseUp:"), (IMP)df_osx_mouse_up, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("scrollWheel:"), (IMP)df_osx_scroll_wheel, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseDragged:"), (IMP)df_osx_mouse_moved, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("rightMouseDragged:"), (IMP)df_osx_mouse_moved, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("otherMouseDragged:"), (IMP)df_osx_mouse_moved, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("keyDown:"), (IMP)df_osx_key_down, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("keyUp:"), (IMP)df_osx_key_up, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseMoved:"), (IMP)df_osx_mouse_moved, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseEntered:"), (IMP)df_osx_mouse_entered, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("mouseExited:"), (IMP)df_osx_mouse_exited, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("flagsChanged:"), (IMP)df_osx_flags_changed, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_getUid("acceptsFirstResponder"), (IMP)df_osx_accepts_first_responder, "B@:");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("initWithDFWindow:"), (IMP)df_osx_custom_init_with_df_window, "@@:^v");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("wantsUpdateLayer"), (IMP)df_osx_wants_update_layer, "B@:");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("updateLayer"), (IMP)df_osx_update_layer, "v@:");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("draggingEntered:"), (IMP)df_osx_dragging_entered, "L@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("draggingUpdated:"), (IMP)df_osx_dragging_updated, "L@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("draggingExited:"), (IMP)df_osx_dragging_ended, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("draggingEnded:"), (IMP)df_osx_dragging_ended, "v@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("prepareForDragOperation:"), (IMP)df_osx_prepare_for_drag_operation, "B@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("performDragOperation:"), (IMP)df_osx_perform_drag_operation, "B@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("performKeyEquivalent:"), (IMP)(void *)df_osx_perform_key_equivalent, "B@:@");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("updateTrackingAreas"), (IMP)(void *)df_osx_update_tracking_areas, "v@:");
        class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("dealloc"), (IMP)(void *)df_osx_view_dealloc, "v@:");
        objc_registerClassPair((Class)df_plat->customViewClasses[i]);
    }

    df_plat->customWindowDelegateClass = objc_allocateClassPair(objc_getClass("NSObject"), "DFWindowDelegate", 0);
    if (df_plat->customWindowDelegateClass == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, "failed to create DFWindowDelegate class");
        return -1;
    }

    class_addIvar((Class)df_plat->customWindowDelegateClass, "DF_Window", sizeof(DF_Window *), (sizeof(DF_Window *) == 8) ? 3 : 2, "^v");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidResize:"), (IMP)df_osx_did_window_resize, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidMove:"), (IMP)df_osx_window_move, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidMiniaturize:"), (IMP)df_osx_window_miniaturize, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidDeminiaturize:"), (IMP)df_osx_window_deminiaturize, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidBecomeKey:"), (IMP)df_osx_window_became_key, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidResignKey:"), (IMP)df_osx_window_resign_key, "v@:@");
    class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowShouldClose:"), (IMP)(void *)df_osx_window_should_close, "B@:@");
    objc_registerClassPair((Class)df_plat->customWindowDelegateClass);

    df_plat->customWindowClass = objc_getClass("DFWindowClass");
    if (df_plat->customWindowClass == NULL) {
        df_plat->customWindowClass = objc_allocateClassPair(objc_getClass("NSWindow"), "DFWindowClass", 0);

        if (df_plat->customWindowClass == NULL) {
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, "failed to create DFWindowClass class");
            return -1;
        }

        class_addMethod((Class)df_plat->customWindowClass, sel_registerName("canBecomeKeyWindow"), (IMP)df_osx_can_become_key_window, "B@:");
        class_addMethod((Class)df_plat->customWindowClass, sel_registerName("canBecomeMainWindow"), (IMP)df_osx_can_become_main_window, "B@:");
        objc_registerClassPair((Class)df_plat->customWindowClass);
    }

    objc_msgSend_bool_void(pool, sel_registerName("drain"));
    return 0;
}

static void df_osx_init_view(DF_Window *win, void *view) {
    object_setInstanceVariable((id)view, "markedText",
                               ((id (*)(id, SEL))objc_msgSend)(NSAlloc(objc_getClass("NSMutableAttributedString")), sel_registerName("init")));

    object_setInstanceVariable((id)view, "DF_Window", win);
    object_setInstanceVariable((id)view, "trackingArea", nil);
    ((void (*)(id, SEL))objc_msgSend)((id)view, sel_registerName("updateTrackingAreas"));

    const char *types[] = {RSGL_NSPasteboardTypeURL, RSGL_NSPasteboardTypeFileURL, RSGL_NSPasteboardTypeString};
    NSregisterForDraggedTypes((id)view, types, 3);

    objc_msgSend_void_id((id)win->src.window, sel_registerName("setContentView:"), view);
    objc_msgSend_void_bool((id)view, sel_registerName("setWantsLayer:"), true);
}

static DF_Window *df_create_window_platform(const char *name, DF_WindowFlags flags, DF_Window *win) {
    /* RR Create an autorelease pool */
    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    NSRect windowRect;
    windowRect.origin.x = (double)win->x;
    windowRect.origin.y = (double)df_cocoa_y_transform((float)(win->y + win->h - 1));
    windowRect.size.width = (double)win->w;
    windowRect.size.height = (double)win->h;
    NSWindowStyleMask macArgs = (NSWindowStyleMask)NSBackingStoreBuffered;

    /* NSWindowStyleMask is bit-granular: each chrome element maps to
       its own style bit. A window with no decor bits is Borderless. */
    DF_Chrome macChrome = win->internal.chrome;
    if ((macChrome & DF_CHROME_DECOR) == 0)
        macArgs |= (NSWindowStyleMask)NSWindowStyleMaskBorderless;
    else {
        if (macChrome & DF_CHROME_CAPTION)
            macArgs |= (NSWindowStyleMask)NSWindowStyleMaskTitled;
        if (macChrome & DF_CHROME_CLOSE)
            macArgs |= (NSWindowStyleMask)NSWindowStyleMaskClosable;
        if (macChrome & DF_CHROME_MINIMIZE)
            macArgs |= (NSWindowStyleMask)NSWindowStyleMaskMiniaturizable;
        if ((macChrome & DF_CHROME_FRAME) && !(flags & DF_WINDOW_NO_RESIZE))
            macArgs |= (NSWindowStyleMask)NSWindowStyleMaskResizable;
    }
    {
        void *nsclass = objc_getClass("DFWindowClass");
        SEL func = sel_registerName("initWithContentRect:styleMask:backing:defer:");

        win->src.window = ((id (*)(id, SEL, NSRect, NSWindowStyleMask, NSBackingStoreType, bool))objc_msgSend)(
            NSAlloc(nsclass), func, windowRect, (NSWindowStyleMask)macArgs, NSBackingStoreBuffered, false);
    }

    id str = NSString_stringWithUTF8String(name);
    objc_msgSend_void_id((id)win->src.window, sel_registerName("setTitle:"), str);

    win->src.delegate = (void *)objc_msgSend_id(NSAlloc((Class)df_plat->customWindowDelegateClass), sel_registerName("init"));
    object_setInstanceVariable((id)win->src.delegate, "DF_Window", win);

    objc_msgSend_void_id((id)win->src.window, sel_registerName("setDelegate:"), (id)win->src.delegate);

    objc_msgSend_void_bool((id)win->src.window, sel_registerName("setAcceptsMouseMovedEvents:"), true);

    if (flags & DF_WINDOW_TRANSPARENT) {
        objc_msgSend_void_bool(win->src.window, sel_registerName("setOpaque:"), false);

        objc_msgSend_void_id((id)win->src.window, sel_registerName("setBackgroundColor:"), NSColor_colorWithSRGB(0, 0, 0, 0));
    }

    if (flags & DF_WINDOW_ALLOW_DND) {
        win->internal.flags |= DF_WINDOW_ALLOW_DND;
    }

    if (df_plat->root == NULL) {
        objc_msgSend_void(win->src.window, sel_registerName("makeMainWindow"));
    }

    win->src.view = ((id (*)(id, SEL, DF_Window *))objc_msgSend)(NSAlloc((Class)df_plat->customViewClasses[0]), sel_registerName("initWithDFWindow:"), win);

    if (flags & DF_WINDOW_NO_POSITION) {
        id screen = ((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSScreen"), sel_registerName("mainScreen"));
        NSRect visible = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)(screen, sel_registerName("visibleFrame"));
        ((void (*)(id, SEL, NSPoint))objc_msgSend)((id)win->src.window, sel_registerName("cascadeTopLeftFromPoint:"),
                                                   (NSPoint){visible.origin.x, visible.origin.y + visible.size.height});
    }

    df_cocoa_fetch_rect(win);

    if (DF_COCOA_FRAME_NAME)
        objc_msgSend_ptr(win->src.window, sel_registerName("setFrameAutosaveName:"), DF_COCOA_FRAME_NAME);

    objc_msgSend_bool_void(pool, sel_registerName("drain"));
    return win;
}

void df_os_window_set_border(DF_Window *win, bool border) {
    DF_ASSERT(win != NULL);
    if (border)
        win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
    else
        win->internal.chrome = (DF_Chrome)(win->internal.chrome & (uint32_t)~DF_CHROME_DECOR);
    df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
    df_os_window_update_chrome(win);
}

void df_os_window_update_chrome(DF_Window *win) {
    DF_ASSERT(win != NULL);

    DF_Chrome chrome = win->internal.chrome;
    if (win->internal.flags & DF_WINDOW_NO_RESIZE)
        chrome = (DF_Chrome)(chrome & (uint32_t)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));

    /* swap only the decoration bits of the style mask; unrelated
       bits (FullScreen, UtilityWindow, ...) are preserved */
    const NSWindowStyleMask decorMask = (NSWindowStyleMask)(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                                                            NSWindowStyleMaskResizable | NSWindowStyleMaskBorderless);
    NSWindowStyleMask styleMask = ((NSWindowStyleMask (*)(id, SEL))objc_msgSend)((id)win->src.window, sel_registerName("styleMask"));
    styleMask &= (uint32_t)~decorMask;

    if ((chrome & DF_CHROME_DECOR) == 0)
        styleMask |= NSWindowStyleMaskBorderless;
    else {
        if (chrome & DF_CHROME_CAPTION)
            styleMask |= NSWindowStyleMaskTitled;
        if (chrome & DF_CHROME_CLOSE)
            styleMask |= NSWindowStyleMaskClosable;
        if (chrome & DF_CHROME_MINIMIZE)
            styleMask |= NSWindowStyleMaskMiniaturizable;
        if (chrome & DF_CHROME_FRAME)
            styleMask |= NSWindowStyleMaskResizable;
    }

    ((void (*)(id, SEL, NSWindowStyleMask))objc_msgSend)((id)win->src.window, sel_registerName("setStyleMask:"), styleMask);

    /* changing the style can clear the first responder */
    ((void (*)(id, SEL, id))objc_msgSend)((id)win->src.window, sel_registerName("makeFirstResponder:"), (id)win->src.view);

    df_os_window_move(win, win->x, win->y);
}

void df_wait_for_event(int32_t waitMS) {
    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    void *date = objc_msgSend_class(objc_getClass("NSDate"), sel_registerName("distantFuture"));
    if (waitMS >= 0) {
        double seconds = (((double)waitMS) / ((double)1000));
        date = (void *)((id (*)(Class, SEL, double))objc_msgSend)(objc_getClass("NSDate"), sel_registerName("dateWithTimeIntervalSinceNow:"), seconds);
    }

    SEL eventFunc = sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:");
    id e = (id)((id (*)(id, SEL, NSEventMask, void *, id, bool))objc_msgSend)((id)df_plat->NSApp, eventFunc, ULONG_MAX, date,
                                                                              NSString_stringWithUTF8String("kCFRunLoopDefaultMode"), true);

    if (e) {
        ((void (*)(id, SEL, id, bool))objc_msgSend)((id)df_plat->NSApp, sel_registerName("postEvent:atStart:"), e, 1);

        uint32_t flags = (uint32_t)((uint32_t (*)(id, SEL))objc_msgSend)((id)e, sel_registerName("modifierFlags"));
        if (flags & NSEventModifierFlagCommand) {
            id window = objc_msgSend_id(df_plat->NSApp, sel_registerName("keyWindow"));

            if (window) {
                objc_msgSend_void_id((id)window, sel_registerName("sendEvent:"), e);
            }
        }
    }

    objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

bool df_os_window_fetch_size(DF_Window *win, int32_t *w, int32_t *h) {
    NSRect content = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));

    win->w = (int32_t)content.size.width;
    win->h = (int32_t)content.size.height;

    return df_os_window_get_size(win, w, h);
}

void df_poll_events(void) {
    df_reset_prev_state();

    id eventPool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));
    SEL eventFunc = sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:");

    while (1) {
        void *date = NULL;
        id e = (id)((id (*)(id, SEL, NSEventMask, void *, id, bool))objc_msgSend)((id)df_plat->NSApp, eventFunc, ULONG_MAX, date,
                                                                                  NSString_stringWithUTF8String("kCFRunLoopDefaultMode"), true);

        if (e == NULL) {
            break;
        }

        objc_msgSend_void_id((id)df_plat->NSApp, sel_registerName("sendEvent:"), e);
    }

    objc_msgSend_bool_void(eventPool, sel_registerName("drain"));
}

static void df_os_window_move_platform(DF_Window *win, int32_t x, int32_t y) {
    NSRect content = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));
    float yFlip = df_cocoa_y_transform((float)y + (float)content.size.height - 1.0f);
    ((void (*)(id, SEL, NSPoint))objc_msgSend)((id)win->src.window, sel_registerName("setFrameOrigin:"), (NSPoint){(double)x, (double)yFlip});
    df_cocoa_fetch_rect(win);
}

static void df_os_window_resize_platform(DF_Window *win, int32_t w, int32_t h) {
    NSRect frame = ((NSRect (*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
    NSRect content = ((NSRect (*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

    content.origin.y += content.size.height - (CGFloat)h;
    content.size = (CGSize){(CGFloat)w, (CGFloat)h};
    frame = ((NSRect (*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frameRectForContentRect:"), content);

    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)((id)win->src.window, sel_registerName("setFrame:display:"), frame, YES);
    df_cocoa_fetch_rect(win);
}

void df_os_window_set_name(DF_Window *win, const char *name) {
    DF_ASSERT(win != NULL);
    if (name == NULL)
        name = "\0";

    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));
    id str = NSString_stringWithUTF8String(name);
    objc_msgSend_void_id((id)win->src.window, sel_registerName("setTitle:"), str);
    objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

#    ifndef DF_NO_PASSTHROUGH
#    endif

void df_os_window_set_min_size(DF_Window *win, int32_t w, int32_t h) {
    ((void (*)(id, SEL, NSSize))objc_msgSend)((id)win->src.window, sel_registerName("setMinSize:"), (NSSize){(CGFloat)w, (CGFloat)h});
}

void df_os_window_set_max_size(DF_Window *win, int32_t w, int32_t h) {
    if (w == 0 && h == 0) {
        DF_Monitor *mon = df_os_window_get_monitor(win);
        if (mon != NULL) {
            w = mon->mode.w;
            h = mon->mode.h;
        }
    }

    ((void (*)(id, SEL, NSSize))objc_msgSend)((id)win->src.window, sel_registerName("setMaxSize:"), (NSSize){(CGFloat)w, (CGFloat)h});
}

id NSCursor_arrowStr(const char *str);

static void df_os_window_show_platform(DF_Window *win) {
    ((id (*)(id, SEL, SEL))objc_msgSend)((id)win->src.window, sel_registerName("orderFront:"), NULL);
    objc_msgSend_void_bool(win->src.window, sel_registerName("setIsVisible:"), true);
    df_cocoa_fetch_rect(win);
}

bool df_os_window_is_hidden(DF_Window *win) {
    DF_ASSERT(win != NULL);

    bool visible = objc_msgSend_bool(win->src.window, sel_registerName("isVisible"));
    return visible == NO && !df_os_window_is_minimized(win);
}

bool df_os_window_is_minimized(DF_Window *win) {
    DF_ASSERT(win != NULL);

    return objc_msgSend_bool(win->src.window, sel_registerName("isMiniaturized")) == YES;
}

bool df_os_window_is_maximized(DF_Window *win) {
    DF_ASSERT(win != NULL);
    bool b = (bool)objc_msgSend_bool(win->src.window, sel_registerName("isZoomed"));
    return b;
}

static id df_get_ns_screen_for_display_u_int(uint32_t uintNum);

static id df_get_ns_screen_for_display_u_int(uint32_t uintNum) {
    Class NSScreenClass = objc_getClass("NSScreen");

    id screens = objc_msgSend_id(NSScreenClass, sel_registerName("screens"));

    NSUInteger count = (NSUInteger)objc_msgSend_uint(screens, sel_registerName("count"));
    NSUInteger i;
    for (i = 0; i < count; i++) {
        id screen = ((id (*)(id, SEL, int))objc_msgSend)(screens, sel_registerName("objectAtIndex:"), (int)i);
        id description = objc_msgSend_id(screen, sel_registerName("deviceDescription"));
        id screenNumberKey = NSString_stringWithUTF8String("NSScreenNumber");
        id screenNumber = objc_msgSend_id_id(description, sel_registerName("objectForKey:"), screenNumberKey);

        if (CGDisplayUnitNumber((CGDirectDisplayID)objc_msgSend_uint(screenNumber, sel_registerName("unsignedIntValue"))) == uintNum) {
            return screen;
        }
    }

    return NULL;
}

static float df_osx_get_refresh_rate(CGDirectDisplayID display, CGDisplayModeRef mode);

static float df_osx_get_refresh_rate(CGDirectDisplayID display, CGDisplayModeRef mode) {
    if (mode) {
        float refreshRate = (float)CGDisplayModeGetRefreshRate(mode);
        if (refreshRate != 0)
            return refreshRate;
    }

#    ifndef DF_NO_IOKIT
    float res = df_osx_get_fallback_refresh_rate(display);
    if (res != 0)
        return res;
#    else
    DF_UNUSED(display);
#    endif
    return 60;
}

void df_poll_monitors(void) {
    uint32_t count;

    if (CGGetActiveDisplayList(0, NULL, &count) != kCGErrorSuccess) {
        return;
    }

    CGDirectDisplayID *displays = (CGDirectDisplayID *)DF_ALLOC(sizeof(CGDirectDisplayID) * count);
    if (CGGetActiveDisplayList(count, displays, &count) != kCGErrorSuccess) {
        return;
    }

    for (DF_MonitorNode *node = df_plat->monitors.list.head; node; node = node->next) {
        node->disconnected = true;
    }

    CGDirectDisplayID primary = CGMainDisplayID();

    uint32_t i;
    for (i = 0; i < count; i++) {
        DF_Monitor monitor;

        uint32_t uintNum = CGDisplayUnitNumber(displays[i]);
        id screen = df_get_ns_screen_for_display_u_int(uintNum);

        DF_MonitorNode *node;
        for (node = df_plat->monitors.list.head; node; node = node->next) {
            if (node->uintNum == uintNum)
                break;
        }

        const char name[] = "MacOS\0";
        DF_MEMCPY(monitor.name, name, 6);

        CGRect bounds = CGDisplayBounds(displays[i]);
        monitor.x = (int32_t)bounds.origin.x;
        monitor.y = (int32_t)bounds.origin.y;

        CGDisplayModeRef mode = CGDisplayCopyDisplayMode(displays[i]);

        CFArrayRef allModes = CGDisplayCopyAllDisplayModes(displays[i], NULL);
        CFIndex modeCount = (CFIndex)CFArrayGetCount(allModes);

        CFIndex modeIndex;
        for (modeIndex = 0; modeIndex < modeCount && allModes; modeIndex++) {
            CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(allModes, modeIndex);
            if (cmode == mode) {
                monitor.mode.src = (void *)modeIndex;
                break;
            }
        }

        monitor.mode.w = (int32_t)CGDisplayModeGetWidth(mode);
        monitor.mode.h = (int32_t)CGDisplayModeGetHeight(mode);
        monitor.mode.red = 8;
        monitor.mode.green = 8;
        monitor.mode.blue = 8;

        monitor.mode.refreshRate = df_osx_get_refresh_rate(displays[i], mode);
        CFRelease(mode);

        CGSize screenSizeMM = CGDisplayScreenSize(displays[i]);
        monitor.physW = (float)screenSizeMM.width / 25.4f;
        monitor.physH = (float)screenSizeMM.height / 25.4f;

        monitor.pixelRatio = (float)((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret)(screen, sel_registerName("backingScaleFactor"));
        monitor.scaleX = monitor.pixelRatio;
        monitor.scaleY = monitor.pixelRatio;

        if (node) {
            node->screen = (void *)screen;
            node->display = displays[i];
            node->disconnected = false;
            if (displays[i] == primary) {
                df_plat->monitors.primary = node;
            }
            continue;
        } else {
            node = df_monitors_add(&monitor);

            node->allModes = allModes;
            node->screen = (void *)screen;
            node->uintNum = uintNum;
            node->display = displays[i];

            if (displays[i] == primary) {
                df_plat->monitors.primary = node;
            }

            df_monitor_callback(df_plat->root, &node->mon, true);
        }
    }

    DF_FREE(displays);

    df_monitors_refresh();
}

static void df_monitor_node_free(DF_MonitorNode *node) {
    DF_ASSERT(node);
    CFRelease(node->allModes);
}

size_t df_monitor_get_modes_ptr(DF_Monitor *mon, DF_MonitorMode **modes) {
    DF_ASSERT(mon != NULL);
    CGDirectDisplayID display = mon->node->display;
    CFArrayRef allModes = mon->node->allModes;

    if (allModes == NULL) {
        return false;
    }

    size_t count = (size_t)CFArrayGetCount(allModes);

    CFIndex i;
    for (i = 0; i < (CFIndex)count && modes; i++) {
        CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(allModes, i);

        DF_MonitorMode foundMode;
        foundMode.w = (int32_t)CGDisplayModeGetWidth(cmode);
        foundMode.h = (int32_t)CGDisplayModeGetHeight(cmode);
        foundMode.refreshRate = df_osx_get_refresh_rate(display, cmode);
        foundMode.red = 8;
        foundMode.green = 8;
        foundMode.blue = 8;
        foundMode.src = (void *)i;
        (*modes)[i] = foundMode;
    }

    return count;
}

DF_Monitor *df_os_window_get_monitor(DF_Window *win) {
    id screen = objc_msgSend_id(win->src.window, sel_registerName("screen"));
    id description = objc_msgSend_id(screen, sel_registerName("deviceDescription"));
    id screenNumberKey = NSString_stringWithUTF8String("NSScreenNumber");
    id screenNumber = objc_msgSend_id_id(description, sel_registerName("objectForKey:"), screenNumberKey);

    CGDirectDisplayID display = (CGDirectDisplayID)objc_msgSend_uint(screenNumber, sel_registerName("unsignedIntValue"));

    DF_MonitorNode *node = df_plat->monitors.list.head;
    for (node = df_plat->monitors.list.head; node; node = node->next) {
        if (node->display == display) {
            break;
        }
    }

    if (node == NULL) {
        node = df_plat->monitors.primary ? df_plat->monitors.primary : df_plat->monitors.list.head;
    }

    if (node == NULL)
        return NULL;
    return &node->mon;
}

bool df_read_clipboard_ptr(DF_DataTransferType requestedType, uint8_t *buffer, size_t capacity, DF_DataTransfer *data) {
    DF_ASSERT(data != NULL);

    if (requestedType != DF_DATA_TEXT)
        return false;

    size_t length = 0;
    char *clip = (char *)NSPasteboard_stringForType(NSPasteboard_generalPasteboard(), RSGL_NSPasteboardTypeString, &length);
    if (clip == NULL)
        return false;

    data->type = DF_DATA_TEXT;
    data->length = length;

    if (clip[data->length - 1] != '\0')
        data->length += 1;

    if (buffer == NULL)
        return true;
    if (capacity < data->length)
        return false;

    DF_MEMCPY(buffer, clip, length);
    buffer[data->length - 1] = '\0';
    data->data = (const char *)buffer;

    return true;
}

bool df_write_clipboard(const DF_DataTransfer *data) {
    DF_ASSERT(data != NULL);

    const char *array[] = {RSGL_NSPasteboardTypeString, NULL};
    NSPasteBoard_declareTypes(NSPasteboard_generalPasteboard(), array, 1, NULL);

    SEL func = sel_registerName("setString:forType:");
    bool ret = ((bool (*)(id, SEL, id, id))objc_msgSend)(NSPasteboard_generalPasteboard(), func, NSString_stringWithUTF8String(data->data),
                                                         NSString_stringWithUTF8String((const char *)RSGL_NSPasteboardTypeString));

    return (ret == true) ? true : false;
}

#    ifdef DF_OPENGL
bool df_load_gl(void) {
    df_plat->nativeGL_handle = (void *)CFBundleGetBundleWithIdentifier(CFSTR("com.apple.opengl"));
    df_plat->glGetProcAddress = df_get_proc_address_open_gl;
    return true;
}

void NSOpenGLContext_setValues(id context, const int *vals, NSOpenGLContextParameter param);

void NSOpenGLContext_setValues(id context, const int *vals, NSOpenGLContextParameter param) {
    ((void (*)(id, SEL, const int *, NSOpenGLContextParameter))objc_msgSend)(context, sel_registerName("setValues:forParameter:"), vals, param);
}

/* MacOS OpenGL API spares us yet again (there are no extensions) */
bool df_extension_supported_platform_open_gl(const char *extension, size_t len) {
    DF_UNUSED(extension);
    DF_UNUSED(len);
    return false;
}

df_proc df_get_proc_address_open_gl(const char *procname) {
    CFStringRef symbolName = CFStringCreateWithCString(kCFAllocatorDefault, procname, kCFStringEncodingASCII);

    df_proc symbol = (df_proc)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->nativeGL_handle, symbolName);

    CFRelease(symbolName);

    return symbol;
}

bool df_create_context_ptr_open_gl(DF_GlContext *ctx, DF_GlHints *hints) {
    int32_t attribs[40];
    size_t render_type_index = 0;
    {
        df_attrib_stack stack;
        df_attrib_stack_init(&stack, attribs, 40);

        int32_t colorBits = (int32_t)(hints->red + hints->green + hints->blue + hints->alpha) / 4;
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAColorSize, colorBits);

        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAlphaSize, hints->alpha);
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFADepthSize, hints->depth);
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAStencilSize, hints->stencil);
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAuxBuffers, hints->auxBuffers);
        df_attrib_stack_push_attrib(&stack, NSOpenGLPFAClosestPolicy);
        if (hints->samples) {
            df_attrib_stack_push_attribs(&stack, NSOpenGLPFASampleBuffers, 1);
            df_attrib_stack_push_attribs(&stack, NSOpenGLPFASamples, hints->samples);
        } else
            df_attrib_stack_push_attribs(&stack, NSOpenGLPFASampleBuffers, 0);

        if (hints->doubleBuffer)
            df_attrib_stack_push_attrib(&stack, NSOpenGLPFADoubleBuffer);

#        ifdef DF_COCOA_GRAPHICS_SWITCHING
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAllowOfflineRenderers, kCGLPFASupportsAutomaticGraphicsSwitching);
#        endif
#        if MAC_OS_X_VERSION_MAX_ALLOWED < 101200
        if (hints->stereo)
            df_attrib_stack_push_attrib(&stack, NSOpenGLPFAStereo);
#        endif

        /* macOS has the surface attribs and the OpenGL attribs connected for some reason maybe this is to give macOS more control to limit openGL/the OpenGL
         * version? */
        df_attrib_stack_push_attribs(&stack, NSOpenGLPFAOpenGLProfile,
                                     (hints->major >= 4)   ? NSOpenGLProfileVersion4_1Core
                                     : (hints->major >= 3) ? NSOpenGLProfileVersion3_2Core
                                                           : NSOpenGLProfileVersionLegacy);

        if (hints->major <= 2) {
            int32_t accumSize = (int32_t)(hints->accumRed + hints->accumGreen + hints->accumBlue + hints->accumAlpha) / 4;
            df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAccumSize, accumSize);
        }

        if (hints->renderer == DF_GL_SOFTWARE) {
            df_attrib_stack_push_attribs(&stack, NSOpenGLPFARendererID, kCGLRendererGenericFloatID);
        } else {
            df_attrib_stack_push_attrib(&stack, NSOpenGLPFAAccelerated);
        }
        render_type_index = stack.count - 1;

        df_attrib_stack_push_attribs(&stack, 0, 0);
    }

    void *format = (void *)((id (*)(id, SEL, const uint32_t *))objc_msgSend)(NSAlloc((id)objc_getClass("NSOpenGLPixelFormat")),
                                                                             sel_registerName("initWithAttributes:"), (uint32_t *)attribs);
    if (format == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to load pixel format for OpenGL");

        assert(render_type_index + 3 < (sizeof(attribs) / sizeof(attribs[0])));
        attribs[render_type_index] = NSOpenGLPFARendererID;
        attribs[render_type_index + 1] = kCGLRendererGenericFloatID;
        attribs[render_type_index + 3] = 0;

        format = (void *)((id (*)(id, SEL, const uint32_t *))objc_msgSend)(NSAlloc((id)objc_getClass("NSOpenGLPixelFormat")),
                                                                           sel_registerName("initWithAttributes:"), (uint32_t *)attribs);
        if (format == NULL)
            df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "and loading software rendering OpenGL failed");
        else
            df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "Switching to software rendering");
    }

    /* the pixel format can be passed directly to OpenGL context creation to create a context
            this is because the format also includes information about the OpenGL version (which may be a bad thing) */

    id share = NULL;
    if (hints->share) {
        share = (id)hints->share->ctx;
    }

    ctx->ctx =
        ((id (*)(id, SEL, id, id))objc_msgSend)(NSAlloc(objc_getClass("NSOpenGLContext")), sel_registerName("initWithFormat:shareContext:"), (id)format, share);

    ctx->format = format;

    if (hints->depth == 32) {
        int32_t opacity = 0;
#        define NSOpenGLCPSurfaceOpacity 236
        NSOpenGLContext_setValues((id)ctx->ctx, &opacity, (NSOpenGLContextParameter)NSOpenGLCPSurfaceOpacity);
    }

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context initalized.");
    return true;
}

bool df_os_window_set_context_open_gl(DF_Window *win, DF_GlContext *ctx) {
    DF_ASSERT(win);
    if (ctx == NULL && win->src.ctx.native != NULL) {
        win->src.ctx.native = NULL;

        df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
        return true;
    }

    win->src.ctx.native = ctx;
    win->src.gfxType = df_gfx_native_open_gl;

    if (win->src.view)
        NSRelease(win->src.view);
    win->src.view =
        (id)((id (*)(id, SEL, NSRect, uint32_t *))objc_msgSend)(NSAlloc(df_plat->customViewClasses[1]), sel_registerName("initWithFrame:pixelFormat:"),
                                                                (NSRect){{0, 0}, {(double)win->w, (double)win->h}}, (uint32_t *)ctx->format);

    objc_msgSend_void_id(win->src.view, sel_registerName("setOpenGLContext:"), ctx->ctx);

    objc_msgSend_void(ctx->ctx, sel_registerName("makeCurrentContext"));

    df_osx_init_view(win, (void *)win->src.view);
    ((void (*)(id, SEL, id))objc_msgSend)((id)win->src.window, sel_registerName("makeFirstResponder:"), (id)win->src.view);

    df_os_window_swap_interval_open_gl(win, 0);
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");
    return true;
}

void df_delete_context_ptr_open_gl(DF_GlContext *ctx) {
    NSRelease(ctx->format);
    NSRelease(ctx->ctx);
    df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

void df_os_window_make_current_context_open_gl(DF_Window *win) {
    if (win)
        DF_ASSERT(win->src.ctx.native);
    if (win != NULL)
        objc_msgSend_void(win->src.ctx.native->ctx, sel_registerName("makeCurrentContext"));
    else
        objc_msgSend_id(objc_getClass("NSOpenGLContext"), sel_registerName("clearCurrentContext"));
}

void *df_get_current_context_open_gl(void) {
    return objc_msgSend_id(objc_getClass("NSOpenGLContext"), sel_registerName("currentContext"));
}

void *df_get_current_surface_open_gl(void) {
    id ctx = (id)df_get_current_context_open_gl();
    if (ctx == NULL)
        return NULL;
    return objc_msgSend_id(ctx, sel_registerName("view"));
}

void df_os_window_swap_buffers_open_gl(DF_Window *win) {
    DF_ASSERT(win && win->src.ctx.native);
    objc_msgSend_void(win->src.ctx.native->ctx, sel_registerName("flushBuffer"));
}

void df_os_window_swap_interval_open_gl(DF_Window *win, int32_t swapInterval) {
    DF_ASSERT(win != NULL && win->src.ctx.native != NULL);
    NSOpenGLContext_setValues((id)win->src.ctx.native->ctx, &swapInterval, (NSOpenGLContextParameter)222);
}
#    endif

static void df_deinit_platform(void) {
    if (df_plat->NSApp) {
        objc_msgSend_void_id(df_plat->NSApp, sel_registerName("setDelegate:"), NULL);
        NSRelease(df_plat->customNSAppDelegate);
        df_plat->customNSAppDelegate = NULL;

        objc_msgSend_void_id(df_plat->NSApp, sel_registerName("stop:"), NULL);
        df_plat->NSApp = NULL;
    }

    if (df_plat->customNSAppDelegate != NULL)
        NSRelease(df_plat->customNSAppDelegate);

    df_plat->customNSAppDelegate = NULL;

    if (df_plat->customViewClasses[0] != NULL)
        objc_disposeClassPair((Class)df_plat->customViewClasses[0]);
    if (df_plat->customViewClasses[1] != NULL)
        objc_disposeClassPair((Class)df_plat->customViewClasses[1]);

    if (df_plat->customWindowDelegateClass)
        objc_disposeClassPair((Class)df_plat->customWindowDelegateClass);

    if (df_plat->customNSAppDelegateClass)
        objc_disposeClassPair((Class)df_plat->customNSAppDelegateClass);
}

static void df_os_window_close_platform(DF_Window *win) {
    id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    objc_msgSend_void_id(win->src.window, sel_registerName("orderOut:"), NULL);

    objc_msgSend_void_id((id)win->src.window, sel_registerName("setDelegate:"), NULL);
    NSRelease((id)win->src.delegate);
    NSRelease(win->src.view);

    objc_msgSend_void(win->src.window, sel_registerName("close"));
    win->src.window = NULL;

    df_poll_events();
    objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

#endif /* DF_MACOS */

/*
        End of MaOS defines
*/

#if _MSC_VER
#    pragma warning(pop)
#endif

/* ================= OpenGL text renderer =================
   Folded from gl_render.c. GL entry points are resolved through
   df_get_proc_address_open_gl; if init fails the caller falls back to
   the software rasterizer. APIENTRY stays empty (cdecl) as before. */

#ifdef APIENTRY
#    undef APIENTRY
#endif
#define APIENTRY

/* ---- minimal GL types/constants (core profile 3.3) ---- */

typedef unsigned int GLenum;
typedef int GLint;
typedef unsigned int GLuint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef char GLchar;
typedef float GLfloat;
typedef unsigned int GLbitfield;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef void GLvoid;

#define GL_RED 0x1903
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE2 0x84C2
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_NEAREST 0x2600
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_TRIANGLES 0x0004
#define GL_FRAMEBUFFER 0x8D40
#define GL_DITHER 0x0D34

/* ---- GL entry points ---- */

typedef void(APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei, GLuint *);
typedef void(APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei, GLuint *);
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum, GLuint);
typedef void(APIENTRY *PFNGLTEXIMAGE2DPROC)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *);
typedef void(APIENTRY *PFNGLTEXSUBIMAGE2DPROC)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *);
typedef void(APIENTRY *PFNGLTEXPARAMETERIPROC)(GLenum, GLenum, GLint);
typedef void(APIENTRY *PFNGLPIXELSTOREIPROC)(GLenum, GLint);
typedef void(APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef GLuint(APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void(APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint, GLsizei, const GLchar *const *, const GLint *);
typedef void(APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void(APIENTRY *PFNGLGETSHADERIVPROC)(GLuint, GLenum, GLint *);
typedef void(APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef GLuint(APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void(APIENTRY *PFNGLATTACHSHADERPROC)(GLuint, GLuint);
typedef void(APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void(APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint, GLenum, GLint *);
typedef void(APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void(APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef GLint(APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint, const GLchar *);
typedef void(APIENTRY *PFNGLUNIFORM1IPROC)(GLint, GLint);
typedef void(APIENTRY *PFNGLUNIFORM1FPROC)(GLint, GLfloat);
typedef void(APIENTRY *PFNGLUNIFORM2FPROC)(GLint, GLfloat, GLfloat);
typedef void(APIENTRY *PFNGLUNIFORM3FVPROC)(GLint, GLsizei, const GLfloat *);
typedef void(APIENTRY *PFNGLUNIFORM4IVPROC)(GLint, GLsizei, const GLint *);
typedef void(APIENTRY *PFNGLVIEWPORTPROC)(GLint, GLint, GLsizei, GLsizei);
typedef void(APIENTRY *PFNGLCLEARCOLORPROC)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void(APIENTRY *PFNGLCLEARPROC)(GLbitfield);
typedef void(APIENTRY *PFNGLDRAWAREARRAYSPROC)(GLenum, GLint, GLsizei);
typedef GLenum(APIENTRY *PFNGLGETERRORPROC)(void);
typedef void(APIENTRY *PFNGLDISABLEPROC)(GLenum);
typedef void(APIENTRY *PFNGLENABLEPROC)(GLenum);

static struct {
    PFNGLGENVERTEXARRAYSPROC GenVertexArrays;
    PFNGLBINDVERTEXARRAYPROC BindVertexArray;
    PFNGLGENTEXTURESPROC GenTextures;
    PFNGLBINDTEXTUREPROC BindTexture;
    PFNGLTEXIMAGE2DPROC TexImage2D;
    PFNGLTEXSUBIMAGE2DPROC TexSubImage2D;
    PFNGLTEXPARAMETERIPROC TexParameteri;
    PFNGLPIXELSTOREIPROC PixelStorei;
    PFNGLACTIVETEXTUREPROC ActiveTexture;
    PFNGLCREATESHADERPROC CreateShader;
    PFNGLSHADERSOURCEPROC ShaderSource;
    PFNGLCOMPILESHADERPROC CompileShader;
    PFNGLGETSHADERIVPROC GetShaderiv;
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog;
    PFNGLCREATEPROGRAMPROC CreateProgram;
    PFNGLATTACHSHADERPROC AttachShader;
    PFNGLLINKPROGRAMPROC LinkProgram;
    PFNGLGETPROGRAMIVPROC GetProgramiv;
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog;
    PFNGLUSEPROGRAMPROC UseProgram;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation;
    PFNGLUNIFORM1IPROC Uniform1i;
    PFNGLUNIFORM1FPROC Uniform1f;
    PFNGLUNIFORM2FPROC Uniform2f;
    PFNGLUNIFORM3FVPROC Uniform3fv;
    PFNGLUNIFORM4IVPROC Uniform4iv;
    PFNGLVIEWPORTPROC Viewport;
    PFNGLCLEARCOLORPROC ClearColor;
    PFNGLCLEARPROC Clear;
    PFNGLDRAWAREARRAYSPROC DrawArrays;
    PFNGLGETERRORPROC GetError;
    PFNGLDISABLEPROC Disable;
    PFNGLENABLEPROC Enable;
} gl;

static DF_Window *gl_window;
static GLuint gl_program, gl_vao;
static GLuint gl_cell_tex, gl_atlas_tex, gl_pal_tex;
static GLsizei gl_tex_w, gl_tex_h; /* allocated cell-texture size */
static uint8_t *gl_pack;           /* cols*rows*4 staging buffer */
static size_t gl_pack_cap;
static bool gl_ready;

/* uniform locations */
static GLint u_cellTex, u_atlasTex, u_palTex;
static GLint u_gridSize, u_cellPx, u_origin, u_viewSize;
static GLint u_cursor, u_cursorRect;

static void *glproc(const char *name) {
    return (void *)df_get_proc_address_open_gl(name);
}

#define LOAD_PROC(field, name)                                                                                                                                 \
    do {                                                                                                                                                       \
        gl.field = (__typeof__(gl.field))glproc(name);                                                                                                         \
        if (!gl.field)                                                                                                                                         \
            return false;                                                                                                                                      \
    } while (0)

static bool load_procs(void) {
    LOAD_PROC(GenVertexArrays, "glGenVertexArrays");
    LOAD_PROC(BindVertexArray, "glBindVertexArray");
    LOAD_PROC(GenTextures, "glGenTextures");
    LOAD_PROC(BindTexture, "glBindTexture");
    LOAD_PROC(TexImage2D, "glTexImage2D");
    LOAD_PROC(TexSubImage2D, "glTexSubImage2D");
    LOAD_PROC(TexParameteri, "glTexParameteri");
    LOAD_PROC(PixelStorei, "glPixelStorei");
    LOAD_PROC(ActiveTexture, "glActiveTexture");
    LOAD_PROC(CreateShader, "glCreateShader");
    LOAD_PROC(ShaderSource, "glShaderSource");
    LOAD_PROC(CompileShader, "glCompileShader");
    LOAD_PROC(GetShaderiv, "glGetShaderiv");
    LOAD_PROC(GetShaderInfoLog, "glGetShaderInfoLog");
    LOAD_PROC(CreateProgram, "glCreateProgram");
    LOAD_PROC(AttachShader, "glAttachShader");
    LOAD_PROC(LinkProgram, "glLinkProgram");
    LOAD_PROC(GetProgramiv, "glGetProgramiv");
    LOAD_PROC(GetProgramInfoLog, "glGetProgramInfoLog");
    LOAD_PROC(UseProgram, "glUseProgram");
    LOAD_PROC(GetUniformLocation, "glGetUniformLocation");
    LOAD_PROC(Uniform1i, "glUniform1i");
    LOAD_PROC(Uniform1f, "glUniform1f");
    LOAD_PROC(Uniform2f, "glUniform2f");
    LOAD_PROC(Uniform3fv, "glUniform3fv");
    LOAD_PROC(Uniform4iv, "glUniform4iv");
    LOAD_PROC(Viewport, "glViewport");
    LOAD_PROC(ClearColor, "glClearColor");
    LOAD_PROC(Clear, "glClear");
    LOAD_PROC(DrawArrays, "glDrawArrays");
    LOAD_PROC(GetError, "glGetError");
    LOAD_PROC(Disable, "glDisable");
    LOAD_PROC(Enable, "glEnable");
    return true;
}

/* ---- shaders ---- */

static const char *VS_SRC = "#version 330 core\n"
                            "void main() {\n"
                            "	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
                            "	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
                            "}\n";

static const char *FS_SRC = "#version 330 core\n"
                            "uniform sampler2D cellTex;\n"
                            "uniform sampler2D atlasTex;\n"
                            "uniform sampler2D palTex;\n"
                            "uniform vec2   gridSize;\n"
                            "uniform vec2   cellPx;\n"
                            "uniform vec2   origin;\n"
                            "uniform vec2   viewSize;\n"
                            "uniform ivec4  cursor;\n"     /* row, col, visible, blink-on */
                            "uniform ivec4  cursorRect;\n" /* shape rect in font px */
                            "out vec4 fragColor;\n"
                            "void main() {\n"
                            "	vec2 pos = vec2(gl_FragCoord.x, viewSize.y - gl_FragCoord.y);\n"
                            "	vec2 lp = pos - origin;\n"
                            "	if (lp.x < 0.0 || lp.y < 0.0 || lp.x >= cellPx.x * gridSize.x ||\n"
                            "	    lp.y >= cellPx.y * gridSize.y) {\n"
                            "		fragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
                            "		return;\n"
                            "	}\n"
                            "	ivec2 cell = ivec2(lp / cellPx);\n"
                            "	vec4 ca = texelFetch(cellTex, cell, 0);\n"
                            "	int ch = int(ca.r * 255.0 + 0.5);\n"
                            "	int attr = int(ca.g * 255.0 + 0.5);\n"
                            "	int fg = attr & 15;\n"
                            "	int bg = (attr >> 4) & 15;\n"
                            "	vec3 fgc = texelFetch(palTex, ivec2(fg, 0), 0).rgb;\n"
                            "	vec3 bgc = texelFetch(palTex, ivec2(bg, 0), 0).rgb;\n"
                            /* font pixel inside the 8x16 glyph */
                            "	vec2 fp = lp - vec2(cell) * cellPx;\n"
                            "	vec2 gscale = cellPx / vec2(8.0, 16.0);\n"
                            "	ivec2 gpx = ivec2(fp / gscale);\n"
                            "	gpx = clamp(gpx, ivec2(0), ivec2(7, 15));\n"
                            "	ivec2 go = ivec2(ch % 16, ch / 16) * ivec2(8, 16);\n"
                            "	float cov = texelFetch(atlasTex, go + gpx, 0).r;\n"
                            "	vec3 col = cov > 0.5 ? fgc : bgc;\n"
                            /* cursor: shape rect inside the cursor's cell (font px units) */
                            "	if (cursor.z != 0 && cursor.w != 0 && cell.x == cursor.y && cell.y == cursor.x &&\n"
                            "	    gpx.x >= cursorRect.x && gpx.x < cursorRect.y &&\n"
                            "	    gpx.y >= cursorRect.z && gpx.y < cursorRect.w) {\n"
                            "		col = vec3(1.0);\n"
                            "	}\n"
                            "	fragColor = vec4(col, 1.0);\n"
                            "}\n";

static GLuint compile_shader(GLenum type, const char *src, const char *tag) {
    GLuint sh = gl.CreateShader(type);
    const GLchar *p = src;
    GLint len = (GLint)strlen(src);
    if (!sh)
        return 0;
    gl.ShaderSource(sh, 1, &p, &len);
    gl.CompileShader(sh);
    GLint ok = 0;
    gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei n = 0;
        gl.GetShaderInfoLog(sh, sizeof(log) - 1, &n, log);
        log[n < (GLsizei)sizeof(log) ? n : (GLsizei)sizeof(log) - 1] = 0;
        fprintf(stderr, "gl_render: %s shader failed: %s\n", tag, log);
        return 0;
    }
    return sh;
}

static bool build_program(void) {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, VS_SRC, "vertex");
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, FS_SRC, "fragment");
    if (!vs || !fs)
        return false;
    gl_program = gl.CreateProgram();
    gl.AttachShader(gl_program, vs);
    gl.AttachShader(gl_program, fs);
    gl.LinkProgram(gl_program);
    GLint ok = 0;
    gl.GetProgramiv(gl_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei n = 0;
        gl.GetProgramInfoLog(gl_program, sizeof(log) - 1, &n, log);
        log[n < (GLsizei)sizeof(log) ? n : (GLsizei)sizeof(log) - 1] = 0;
        fprintf(stderr, "gl_render: program link failed: %s\n", log);
        return false;
    }
    gl.UseProgram(gl_program);
    u_cellTex = gl.GetUniformLocation(gl_program, "cellTex");
    u_atlasTex = gl.GetUniformLocation(gl_program, "atlasTex");
    u_palTex = gl.GetUniformLocation(gl_program, "palTex");
    u_gridSize = gl.GetUniformLocation(gl_program, "gridSize");
    u_cellPx = gl.GetUniformLocation(gl_program, "cellPx");
    u_origin = gl.GetUniformLocation(gl_program, "origin");
    u_viewSize = gl.GetUniformLocation(gl_program, "viewSize");
    u_cursor = gl.GetUniformLocation(gl_program, "cursor");
    u_cursorRect = gl.GetUniformLocation(gl_program, "cursorRect");
    gl.Uniform1i(u_cellTex, 0);
    gl.Uniform1i(u_atlasTex, 1);
    gl.Uniform1i(u_palTex, 2);
    return true;
}

/* Build the 128x256 R8 glyph atlas from the embedded 8x16 VGA font. */
static bool build_atlas(const uint8_t *font) {
    uint8_t atlas[128 * 256];
    memset(atlas, 0, sizeof(atlas));
    for (int ch = 0; ch < 256; ch++) {
        const uint8_t *glyph = font + ch * 16;
        int gx = (ch % 16) * 8, gy = (ch / 16) * 16;
        for (int fy = 0; fy < 16; fy++) {
            uint8_t bits = glyph[fy];
            for (int fx = 0; fx < 8; fx++) {
                if (bits & (0x80 >> fx))
                    atlas[(gy + fy) * 128 + gx + fx] = 255;
            }
        }
    }
    gl.GenTextures(1, &gl_atlas_tex);
    gl.ActiveTexture(GL_TEXTURE1);
    gl.BindTexture(GL_TEXTURE_2D, gl_atlas_tex);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RED, 128, 256, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
    gl.ActiveTexture(GL_TEXTURE0);
    return true;
}

static bool build_palette_tex(const uint8_t rgb[16][3]) {
    gl.GenTextures(1, &gl_pal_tex);
    gl.ActiveTexture(GL_TEXTURE2);
    gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 16, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    gl.ActiveTexture(GL_TEXTURE0);
    return true;
}

static bool gl_render_init(DF_Window *win) {
    if (gl_ready)
        return true;
    if (!win || !df_os_window_get_context_open_gl(win))
        return false;

    gl_window = win;
    df_os_window_make_current_context_open_gl(win);

    if (!load_procs())
        return false;

    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl.Disable(GL_DITHER);

    if (!build_program())
        return false;
    if (!build_atlas(df_screen_font_data()))
        return false;
    {
        uint8_t pal[16][3];
        df_screen_palette_rgb(pal);
        if (!build_palette_tex(pal))
            return false;
    }

    gl.GenTextures(1, &gl_cell_tex);
    gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    gl.GenVertexArrays(1, &gl_vao);
    gl.BindVertexArray(gl_vao);

    gl_tex_w = gl_tex_h = 0;
    gl_ready = true;
    return true;
}

static void ensure_cell_texture(GLsizei w, GLsizei h) {
    if (w == gl_tex_w && h == gl_tex_h)
        return;
    gl_tex_w = w;
    gl_tex_h = h;
    gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
}

static bool pack_cells(const DF_TextMode *vga) {
    uint16_t w = vga->width, h = vga->height;
    size_t need = (size_t)w * h * 4;
    if (need > gl_pack_cap) {
        uint8_t *nb = realloc(gl_pack, need);
        if (!nb)
            return false;
        gl_pack = nb;
        gl_pack_cap = need;
    }
    const DF_Cell *cells = vga->buffer;
    uint8_t *p = gl_pack;
    for (size_t i = 0, n = (size_t)w * h; i < n; i++, p += 4) {
        p[0] = cells[i].character;
        p[1] = cells[i].attribute;
        p[2] = 0;
        p[3] = 255;
    }
    return true;
}

static void gl_render_frame(const DF_Renderer *r) {
    if (!gl_ready || !r)
        return;
    const DF_TextMode *vga = &r->df_screen_state;
    if (!vga->buffer)
        return;

    int32_t pw = 0, ph = 0;
    df_os_window_get_size_in_pixels(gl_window, &pw, &ph);
    if (pw <= 0 || ph <= 0)
        return;

    /* integer cell scale that keeps glyph pixels square (same rule as
       update_render_metrics, but in device pixels for HiDPI); the
       layout cell pitch is 8*zoom x 16*zoom and zoom folds into the
       effective scale, mirroring render_scale on the CPU side */
    int z = r->zoom;
    if (z < 1)
        z = 1;
    int sx = pw / (vga->width * 8 * z);
    int sy = ph / (vga->height * 16 * z);
    int sb = sx < sy ? sx : sy;
    if (sb < 1)
        sb = 1;
    int s = sb * z;
    int grid_w = vga->width * 8 * s;
    int grid_h = vga->height * 16 * s;
    float ox = (pw - grid_w) * 0.5f;
    float oy = (ph - grid_h) * 0.5f;
    float cw = 8.0f * s, chh = 16.0f * s;

    if (!pack_cells(vga))
        return;
    ensure_cell_texture((GLsizei)vga->width, (GLsizei)vga->height);
    gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)vga->width, (GLsizei)vga->height, GL_RGBA, GL_UNSIGNED_BYTE, gl_pack);

    gl.Viewport(0, 0, pw, ph);
    gl.ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl.Clear(GL_FRAMEBUFFER);

    gl.UseProgram(gl_program);
    gl.Uniform2f(u_gridSize, (GLfloat)vga->width, (GLfloat)vga->height);
    gl.Uniform2f(u_cellPx, cw, chh);
    gl.Uniform2f(u_origin, ox, oy);
    gl.Uniform2f(u_viewSize, (GLfloat)pw, (GLfloat)ph);
    gl.ActiveTexture(GL_TEXTURE1);
    gl.BindTexture(GL_TEXTURE_2D, gl_atlas_tex);
    gl.ActiveTexture(GL_TEXTURE2);
    gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
    {
        GLint cur[4] = {(GLint)vga->cursor_row, (GLint)vga->cursor_col, vga->cursor_visible ? 1 : 0, (vga->cursor_visible && vga->cursor_blink) ? 1 : 0};
        GLint crect[4] = {(GLint)vga->cursor_x0, (GLint)vga->cursor_x1, (GLint)vga->cursor_y0, (GLint)vga->cursor_y1};
        gl.Uniform4iv(u_cursor, 1, cur);
        gl.Uniform4iv(u_cursorRect, 1, crect);
    }
    gl.BindVertexArray(gl_vao);
    gl.DrawArrays(GL_TRIANGLES, 0, 3);

    df_os_window_swap_buffers_open_gl(gl_window);
}

static void gl_render_shutdown(void) {
    if (!gl_ready)
        return;
    free(gl_pack);
    gl_pack = NULL;
    gl_pack_cap = 0;
    gl_ready = false;
    gl_window = NULL;
    gl_tex_w = gl_tex_h = 0;
    /* GL objects are released implicitly with the context */
}

static bool gl_render_active(void) {
    return gl_ready;
}

static void gl_palette_update(int idx, uint8_t r, uint8_t g, uint8_t b) {
    uint8_t rgb[3];
    if (!gl_ready || gl_pal_tex == 0 || idx < 0 || idx >= 16)
        return;
    rgb[0] = r;
    rgb[1] = g;
    rgb[2] = b;
    gl.ActiveTexture(GL_TEXTURE2);
    gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, idx, 0, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    gl.ActiveTexture(GL_TEXTURE0);
}

/* ================= VGA text grid / video layer =================
   Folded from df_screen.c. The cell grid is the canonical framebuffer;
   the GL renderer above rasterizes it, the software path falls back
   to DF surfaces. */

/* Cursor blink half-period in ms (~1.06 s full cycle, DOS-like) */
#define DF_CURSOR_BLINK_MS 530

/* VGA RGB color structure */
typedef struct {
    uint8_t r, g, b;
} DF_RGB;

/* VGA 8x16 font data */
static const unsigned char df_font_8x16[16 * 256] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x81, 0xA5, 0x81, 0x81, 0xA5, 0x99, 0x81,
    0x81, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0xFF, 0xDB, 0xFF, 0xFF, 0xDB, 0xE7, 0xFF, 0xFF, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x6C, 0xFE, 0xFE, 0xFE, 0xFE, 0x7C, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x3C, 0xE7, 0xE7, 0xE7, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x7E, 0xFF, 0xFF,
    0x7E, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xE7, 0xC3, 0xC3, 0xE7, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0x42, 0x42, 0x66, 0x3C, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3, 0x99, 0xBD, 0xBD, 0x99, 0xC3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x1E, 0x06, 0x0E, 0x1A,
    0x78, 0xCC, 0xCC, 0xCC, 0xCC, 0x78, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x3F, 0x33, 0x3F, 0x30, 0x30, 0x30, 0x30, 0x70, 0xF0, 0xE0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7F, 0x63, 0x7F, 0x63, 0x63, 0x63, 0x63, 0x67,
    0xE7, 0xE6, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0xDB, 0x3C, 0xE7, 0x3C, 0xDB, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xC0, 0xE0,
    0xF0, 0xF8, 0xFE, 0xF8, 0xF0, 0xE0, 0xC0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x06, 0x0E, 0x1E, 0x3E, 0xFE, 0x3E, 0x1E, 0x0E, 0x06, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x00, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7F, 0xDB, 0xDB, 0xDB, 0x7B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C,
    0xC6, 0x60, 0x38, 0x6C, 0xC6, 0xC6, 0x6C, 0x38, 0x0C, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xFE, 0xFE, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x7E, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x0C, 0xFE, 0x0C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x60, 0xFE, 0x60, 0x30,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0xC0, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x28, 0x6C, 0xFE, 0x6C, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x38, 0x7C, 0x7C, 0xFE, 0xFE, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xFE, 0x7C, 0x7C, 0x38, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x3C, 0x3C, 0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66,
    0x66, 0x66, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x6C, 0x6C, 0xFE, 0x6C, 0x6C, 0x6C, 0xFE, 0x6C, 0x6C,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x7C, 0xC6, 0xC2, 0xC0, 0x7C, 0x06, 0x06, 0x86, 0xC6, 0x7C, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC2, 0xC6,
    0x0C, 0x18, 0x30, 0x60, 0xC6, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x6C, 0x38, 0x76, 0xDC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x30, 0x30, 0x30, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30,
    0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x02, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xD6, 0xD6, 0xC6, 0xC6, 0x6C, 0x38,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x38, 0x78, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0x06, 0x0C,
    0x18, 0x30, 0x60, 0xC0, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0x06, 0x06, 0x3C, 0x06, 0x06, 0x06, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x0C, 0x1C, 0x3C, 0x6C, 0xCC, 0xFE, 0x0C, 0x0C, 0x0C, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC0, 0xC0, 0xC0, 0xFC, 0x06, 0x06, 0x06,
    0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x60, 0xC0, 0xC0, 0xFC, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6,
    0x06, 0x06, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x06, 0x06, 0x0C, 0x78, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00,
    0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0x0C,
    0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xDE, 0xDE, 0xDE, 0xDC, 0xC0, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x66, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x66,
    0x66, 0xFC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0, 0xC0, 0xC2, 0x66, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x6C,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x6C, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x66, 0x62, 0x68, 0x78, 0x68, 0x60, 0x62, 0x66, 0xFE, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFE, 0x66, 0x62, 0x68, 0x78, 0x68, 0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xDE,
    0xC6, 0xC6, 0x66, 0x3A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0xCC, 0xCC, 0xCC, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE6, 0x66, 0x66, 0x6C, 0x78, 0x78, 0x6C, 0x66, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x62, 0x66, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xEE, 0xFE, 0xFE, 0xD6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xC6, 0xE6, 0xF6, 0xFE, 0xDE, 0xCE, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x66, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xD6, 0xDE, 0x7C, 0x0C, 0x0E, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x66, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x66, 0xE6, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0x60, 0x38, 0x0C, 0x06, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x7E, 0x5A, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xD6, 0xD6, 0xD6, 0xFE, 0xEE, 0x6C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0x6C, 0x7C, 0x38, 0x38, 0x7C, 0x6C, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66,
    0x3C, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6, 0x86, 0x0C, 0x18, 0x30, 0x60, 0xC2, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xC0, 0xE0, 0x70, 0x38, 0x1C, 0x0E,
    0x06, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF,
    0x00, 0x00, 0x30, 0x30, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x0C, 0x7C,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x60, 0x60, 0x78, 0x6C, 0x66, 0x66, 0x66, 0x66, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC0, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1C, 0x0C, 0x0C, 0x3C, 0x6C, 0xCC, 0xCC, 0xCC, 0xCC, 0x76,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x64, 0x60,
    0xF0, 0x60, 0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x7C, 0x0C, 0xCC, 0x78, 0x00,
    0x00, 0x00, 0xE0, 0x60, 0x60, 0x6C, 0x76, 0x66, 0x66, 0x66, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06, 0x00, 0x0E, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x66, 0x66, 0x3C, 0x00, 0x00, 0x00, 0xE0, 0x60,
    0x60, 0x66, 0x6C, 0x78, 0x78, 0x6C, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0xFE, 0xD6, 0xD6, 0xD6, 0xD6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xDC, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x66, 0x7C, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x7C,
    0x0C, 0x0C, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xDC, 0x76, 0x66, 0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C,
    0xC6, 0x60, 0x38, 0x0C, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x30, 0x30, 0xFC, 0x30, 0x30, 0x30, 0x30, 0x36, 0x1C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xD6, 0xD6, 0xD6, 0xFE, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xC6, 0x6C, 0x38, 0x38, 0x38, 0x6C, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x0C,
    0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xCC, 0x18, 0x30, 0x60, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x18, 0x18, 0x18, 0x70, 0x18,
    0x18, 0x18, 0x18, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x70, 0x18, 0x18, 0x18, 0x0E, 0x18, 0x18, 0x18, 0x18, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0,
    0xC0, 0xC0, 0xC2, 0x66, 0x3C, 0x0C, 0x06, 0x7C, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x0C, 0x18, 0x30, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC,
    0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x00, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18,
    0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x38, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0x60, 0x60, 0x66, 0x3C, 0x0C, 0x06, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0x00, 0x7C, 0xC6, 0xFE,
    0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60,
    0x30, 0x18, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x66, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18, 0x00, 0x38,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x38, 0x6C, 0x38, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0xFE, 0x66, 0x60, 0x7C, 0x60, 0x60,
    0x66, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x76, 0x36, 0x7E, 0xD8, 0xD8, 0x6E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3E, 0x6C,
    0xCC, 0xCC, 0xFE, 0xCC, 0xCC, 0xCC, 0xCC, 0xCE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18, 0x00, 0x7C, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x78, 0xCC, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60,
    0x30, 0x18, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7E,
    0x06, 0x0C, 0x78, 0x00, 0x00, 0xC6, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0xC6, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x38, 0x6C, 0x64, 0x60, 0xF0, 0x60, 0x60, 0x60, 0x60, 0xE6, 0xFC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x18, 0x7E, 0x18,
    0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0xCC, 0xCC, 0xF8, 0xC4, 0xCC, 0xDE, 0xCC, 0xCC, 0xCC, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x1B, 0x18,
    0x18, 0x18, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0xD8, 0x70, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0x7C, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x76, 0xDC, 0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x00, 0xC6, 0xE6, 0xF6, 0xFE, 0xDE, 0xCE, 0xC6, 0xC6, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x6C, 0x6C, 0x3E, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x6C, 0x38, 0x00,
    0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x60, 0xC0, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC0, 0xC0, 0xC0, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x06, 0x06, 0x06,
    0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0xC2, 0xC6, 0xCC, 0x18, 0x30, 0x60, 0xDC, 0x86, 0x0C, 0x18, 0x3E, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0xC2,
    0xC6, 0xCC, 0x18, 0x30, 0x66, 0xCE, 0x9E, 0x3E, 0x06, 0x06, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x3C, 0x3C, 0x3C, 0x18, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x6C, 0xD8, 0x6C, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xD8, 0x6C, 0x36,
    0x6C, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x55, 0xAA,
    0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77,
    0xDD, 0x77, 0xDD, 0x77, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0xF8, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8, 0x18, 0xF8, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xF6, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x18, 0xF8, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x36, 0x36, 0x36, 0x36,
    0x36, 0xF6, 0x06, 0xF6, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x06, 0xF6, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xF6, 0x06, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18,
    0x18, 0x18, 0x18, 0xF8, 0x18, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x1F, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x37, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x37, 0x30, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x30, 0x37,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xF7, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xFF, 0x00, 0xF7, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x37, 0x30, 0x37, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x36, 0x36, 0x36, 0x36, 0xF7,
    0x00, 0xF7, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x18, 0x18, 0x18, 0x18, 0x18, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x18, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3F,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xFF, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x18, 0x18,
    0x18, 0x18, 0x18, 0xFF, 0x18, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
    0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x76, 0xDC, 0xD8, 0xD8, 0xD8, 0xDC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0xCC, 0xCC, 0xCC, 0xD8, 0xCC, 0xC6, 0xC6, 0xC6, 0xCC, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6, 0xC6, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x6C, 0x6C, 0x6C,
    0x6C, 0x6C, 0x6C, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6, 0x60, 0x30, 0x18, 0x30, 0x60, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x7E, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x66, 0x7C, 0x60, 0x60,
    0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x18, 0x3C,
    0x66, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0x6C, 0x38, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xC6, 0x6C, 0x6C, 0x6C, 0x6C, 0xEE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x30, 0x18, 0x0C, 0x3E, 0x66, 0x66, 0x66,
    0x66, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0xDB, 0xDB, 0xDB, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x06, 0x7E, 0xDB, 0xDB, 0xF3, 0x7E, 0x60, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1C, 0x30, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x60, 0x30, 0x1C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00, 0xFE,
    0x00, 0x00, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x00, 0x7E,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x1B, 0x1B, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0xD8, 0xD8, 0xD8, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x7E, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x00, 0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x6C, 0x38, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0xEC, 0x6C, 0x6C, 0x3C, 0x1C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xD8, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x70, 0xD8, 0x30, 0x60, 0xC8, 0xF8, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

/* VGA RGB color palette (CGA/EGA/VGA standard) */
static DF_RGB df_screen_palette[16] = {
    {0, 0, 0},       /* 0: Black */
    {0, 0, 170},     /* 1: Blue */
    {0, 170, 0},     /* 2: Green */
    {0, 170, 170},   /* 3: Cyan */
    {170, 0, 0},     /* 4: Red */
    {170, 0, 170},   /* 5: Magenta */
    {170, 85, 0},    /* 6: Brown */
    {170, 170, 170}, /* 7: Light Gray */
    {85, 85, 85},    /* 8: Dark Gray */
    {85, 85, 255},   /* 9: Light Blue */
    {85, 255, 85},   /* 10: Light Green */
    {85, 255, 255},  /* 11: Light Cyan */
    {255, 85, 85},   /* 12: Light Red */
    {255, 85, 255},  /* 13: Light Magenta */
    {255, 255, 85},  /* 14: Yellow */
    {255, 255, 255}  /* 15: White */
};

/* Helper macros */
#define DF_GET_FG(attr) ((attr) & 0x0F)
#define DF_GET_BG(attr) (((attr) >> 4) & 0x0F)

/* Shared accessors for the GL backend */
static DF_Renderer *df_screen_ctx;

const uint8_t *df_screen_font_data(void) {
    return df_font_8x16;
}

void df_screen_palette_rgb(uint8_t rgb[16][3]) {
    for (int i = 0; i < 16; i++) {
        rgb[i][0] = df_screen_palette[i].r;
        rgb[i][1] = df_screen_palette[i].g;
        rgb[i][2] = df_screen_palette[i].b;
    }
}

/* Update one palette entry (idx 0-15). The software rasterizer picks
   it up on the next frame; the GL backend gets a 1x1 texel upload. */
void df_screen_set_palette_color(int idx, uint8_t r, uint8_t g, uint8_t b) {
    if (idx < 0 || idx >= 16)
        return;
    df_screen_palette[idx].r = r;
    df_screen_palette[idx].g = g;
    df_screen_palette[idx].b = b;
    if (df_screen_ctx)
        df_screen_ctx->frame_dirty = true;
    if (gl_render_active())
        gl_palette_update(idx, r, g, b);
}

/* Global renderer instance */
DF_Renderer *df_screen_context(void) {
    return df_screen_ctx;
}

/* Pending key queue: multiple key events can arrive between polls
   (fast typing, synthetic input bursts); a single slot would drop
   all but the last. Growable power-of-two ring — grows on demand,
   never drops keys. */
#define DF_KEY_QUEUE_INIT 64
static uint16_t *key_queue;
static int key_q_cap = 0;
static int key_q_head = 0;
static int key_q_count = 0;

static void apply_window_size(int w, int h);
#ifndef DFLAT_HEADLESS
static void df_screen_on_window_resized(const DF_Event *e);
#endif

static void key_queue_grow(void) {
    int ncap = key_q_cap ? key_q_cap * 2 : DF_KEY_QUEUE_INIT;
    uint16_t *nq = (uint16_t *)malloc((size_t)ncap * sizeof(*nq));
    if (!nq)
        return;
    for (int i = 0; i < key_q_count; i++)
        nq[i] = key_queue[(key_q_head + i) & (key_q_cap - 1)];
    free(key_queue);
    key_queue = nq;
    key_q_cap = ncap;
    key_q_head = 0;
}

static void key_queue_push(uint16_t key) {
    if (key_q_count >= key_q_cap) {
        key_queue_grow();
        if (key_q_count >= key_q_cap)
            return; /* allocation failed: drop rather than corrupt */
    }
    key_queue[(key_q_head + key_q_count) & (key_q_cap - 1)] = key;
    key_q_count++;
}

/* D-Flat modifier state (LEFTSHIFT/RIGHTSHIFT/CTRLKEY/ALTKEY/... ) */
static uint8_t df_mods = 0;

/* Map DF modifier bits to D-Flat shift-status flags */
static uint8_t df_mods_from_keymod(DF_Keymod mod) {
    uint8_t m = 0;
    if (mod & DF_MOD_SHIFT)
        m |= (LEFTSHIFT | RIGHTSHIFT);
    if (mod & DF_MOD_CONTROL)
        m |= CTRLKEY;
    if (mod & DF_MOD_ALT)
        m |= ALTKEY;
    if (mod & DF_MOD_CAPS_LOCK)
        m |= CAPSLOCK;
    if (mod & DF_MOD_NUM_LOCK)
        m |= NUMLOCK;
    if (mod & DF_MOD_SCROLL_LOCK)
        m |= SCROLLLOCK;
    return m;
}

/* ALT_<key> codes in the same order as altconvert[] in console.c */
static const uint16_t alt_key_codes[] = {ALT_A, ALT_B, ALT_C, ALT_D, ALT_E, ALT_F, ALT_G, ALT_H, ALT_I, ALT_J, ALT_K, ALT_L,
                                         ALT_M, ALT_N, ALT_O, ALT_P, ALT_Q, ALT_R, ALT_S, ALT_T, ALT_U, ALT_V, ALT_W, ALT_X,
                                         ALT_Y, ALT_Z, ALT_1, ALT_2, ALT_3, ALT_4, ALT_5, ALT_6, ALT_7, ALT_8, ALT_9, ALT_0};

/* Map an Alt+<char> to its D-Flat ALT_x code, or 0 */
static uint16_t map_alt_key(DF_Key k) {
    if (k >= DF_KEY_A && k <= DF_KEY_Z)
        return alt_key_codes[k - DF_KEY_A];
    if (k == DF_KEY_0)
        return ALT_0;
    if (k >= DF_KEY_1 && k <= DF_KEY_9)
        return alt_key_codes[26 + (k - DF_KEY_1)];
    if (k == DF_KEY_MINUS)
        return ALT_HYPHEN;
    return 0;
}

/* Map an DF keycode to a D-Flat/DOS key code.
   Returns 0 for keys handled elsewhere (printable text comes
   through DF_EVENT_KEY_CHAR events instead). */
static uint16_t df_map_dos_key(DF_Key k) {
    /* Alt+F1..F10 produce the D-Flat ALT_Fx codes (Alt+F4 closes,
       Alt+F6 cycles document windows) */
    if (df_mods & ALTKEY) {
        switch (k) {
        case DF_KEY_F1:
            return ALT_F1;
        case DF_KEY_F2:
            return ALT_F2;
        case DF_KEY_F3:
            return ALT_F3;
        case DF_KEY_F4:
            return ALT_F4;
        case DF_KEY_F5:
            return ALT_F5;
        case DF_KEY_F6:
            return ALT_F6;
        case DF_KEY_F7:
            return ALT_F7;
        case DF_KEY_F8:
            return ALT_F8;
        case DF_KEY_F9:
            return ALT_F9;
        case DF_KEY_F10:
            return ALT_F10;
        case DF_KEY_BACK_SPACE:
            return ALT_BS;
        case DF_KEY_DELETE:
            return ALT_DEL;
        default:
            break;
        }
    }
    /* Ctrl+Insert produces CTRL_INS (these combos were previously
       detected via the BIOS keyboard port, which no longer exists) */
    if (df_mods & CTRLKEY) {
        if (k == DF_KEY_INSERT)
            return CTRL_INS;
    }
    switch (k) {
    case DF_KEY_UP:
        return UP;
    case DF_KEY_DOWN:
        return DN;
    case DF_KEY_LEFT:
        return BS;
    case DF_KEY_RIGHT:
        return FWD;
    case DF_KEY_HOME:
        return HOME;
    case DF_KEY_END:
        return END;
    case DF_KEY_PAGE_UP:
        return PGUP;
    case DF_KEY_PAGE_DOWN:
        return PGDN;
    case DF_KEY_INSERT:
        return INS;
    case DF_KEY_DELETE:
        return DEL;
    case DF_KEY_BACK_SPACE:
        return RUBOUT;
    case DF_KEY_RETURN:
        return '\r';
    case DF_KEY_TAB:
        return '\t';
    case DF_KEY_ESCAPE:
        return ESC;
    case DF_KEY_F1:
        return F1;
    case DF_KEY_F2:
        return F2;
    case DF_KEY_F3:
        return F3;
    case DF_KEY_F4:
        return F4;
    case DF_KEY_F5:
        return F5;
    case DF_KEY_F6:
        return F6;
    case DF_KEY_F7:
        return F7;
    case DF_KEY_F8:
        return F8;
    case DF_KEY_F9:
        return F9;
    case DF_KEY_F10:
        return F10;
    case DF_KEY_PAD1:
        return '1';
    case DF_KEY_PAD2:
        return '2';
    case DF_KEY_PAD3:
        return '3';
    case DF_KEY_PAD4:
        return '4';
    case DF_KEY_PAD5:
        return '5';
    case DF_KEY_PAD6:
        return '6';
    case DF_KEY_PAD7:
        return '7';
    case DF_KEY_PAD8:
        return '8';
    case DF_KEY_PAD9:
        return '9';
    case DF_KEY_PAD0:
        return '0';
    case DF_KEY_PAD_PERIOD:
        return '.';
    case DF_KEY_PAD_RETURN:
        return '\r';
    case DF_KEY_PAD_MINUS:
        return '-';
    case DF_KEY_PAD_PLUS:
        return '+';
    case DF_KEY_PAD_MULTIPLY:
        return '*';
    case DF_KEY_PAD_SLASH:
        return '/';
    case DF_KEY_PAD_EQUAL:
        return '=';
    default:
        /* Alt+letter/digit produces ALT_x codes; plain printable
           characters are delivered via DF_EVENT_KEY_CHAR instead. */
        if (df_mods & ALTKEY) {
            uint16_t alt = map_alt_key(k);
            if (alt)
                return alt;
        }
        return 0;
    }
}

/* Translate an DF mouse button value to the D-Flat button bitmask */
static uint16_t map_mouse_button(DF_MouseButton b) {
    switch (b) {
    case DF_MOUSE_LEFT:
        return 1;
    case DF_MOUSE_RIGHT:
        return 2;
    case DF_MOUSE_MIDDLE:
        return 4;
    default:
        return 8;
    }
}

/* Compute the integer scale and centering offset used to draw the
   text grid into the pixel buffer. Cells have a layout pitch of
   8*zoom x 16*zoom; render_scale (device px per font pixel) folds the
   zoom in, so all downstream consumers (mouse mapping, rasterizers,
   cursor) scale automatically. */
static void update_render_metrics(void) {
    if (!df_screen_ctx)
        return;
    int z = df_screen_ctx->zoom;
    if (z < 1)
        z = 1;
    int cell_w = df_screen_ctx->df_screen_state.width * 8 * z;
    int cell_h = df_screen_ctx->df_screen_state.height * 16 * z;
    int sx = df_screen_ctx->screen_width / cell_w;
    int sy = df_screen_ctx->screen_height / cell_h;
    int s = sx < sy ? sx : sy;
    if (s < 1)
        s = 1;
    df_screen_ctx->render_scale = s * z;
    df_screen_ctx->render_ox = (df_screen_ctx->screen_width - df_screen_ctx->df_screen_state.width * 8 * df_screen_ctx->render_scale) / 2;
    df_screen_ctx->render_oy = (df_screen_ctx->screen_height - df_screen_ctx->df_screen_state.height * 16 * df_screen_ctx->render_scale) / 2;
    /* scale/offset changes repaint the whole grid even when the
       cell contents are identical */
    df_screen_ctx->frame_dirty = true;
}

/* Initialization */
bool df_screen_init(const char *title) {
#ifdef DFLAT_HEADLESS
    (void)title;
#endif
    /* Create global renderer instance */
    df_screen_ctx = malloc(sizeof(DF_Renderer));
    if (!df_screen_ctx)
        return false;
    memset(df_screen_ctx, 0, sizeof(DF_Renderer));

#ifndef DFLAT_HEADLESS
    /* Initialize DF */
    if (df_init("D-Flat", 0) < 0) {
        free(df_screen_ctx);
        df_screen_ctx = NULL;
        return false;
    }
#endif

    /* Initialize VGA state */
    df_screen_ctx->df_screen_state.width = DF_TEXT_WIDTH;
    df_screen_ctx->df_screen_state.height = DF_TEXT_HEIGHT;
    df_screen_ctx->df_screen_state.cursor_row = 0;
    df_screen_ctx->df_screen_state.cursor_col = 0;
    df_screen_ctx->df_screen_state.cursor_visible = true;
    df_screen_ctx->df_screen_state.cursor_blink = true;
    df_screen_ctx->df_screen_state.blink_enabled = true;
    df_screen_ctx->df_screen_state.cursor_x0 = 0;
    df_screen_ctx->df_screen_state.cursor_x1 = 8;
    df_screen_ctx->df_screen_state.cursor_y0 = 0;
    df_screen_ctx->df_screen_state.cursor_y1 = 16;
    df_screen_ctx->df_screen_state.current_attr = DF_ATTR(DF_LIGHTGRAY, DF_BLACK);

    /* Allocate text buffer */
    df_screen_ctx->df_screen_state.buffer = malloc(df_screen_ctx->df_screen_state.width * df_screen_ctx->df_screen_state.height * sizeof(DF_Cell));
    if (!df_screen_ctx->df_screen_state.buffer) {
        free(df_screen_ctx);
        df_screen_ctx = NULL;
        return false;
    }

    /* Clear buffer */
    memset(df_screen_ctx->df_screen_state.buffer, 0, df_screen_ctx->df_screen_state.width * df_screen_ctx->df_screen_state.height * sizeof(DF_Cell));

    /* Set screen dimensions */
    df_screen_ctx->screen_width = 640;
    df_screen_ctx->screen_height = 400;

#ifndef DFLAT_HEADLESS
    /* Request an OpenGL 3.3 core context; if context creation fails the
       window is still usable through the software rasterizer. The hints
       struct must outlive window creation (DF stores the pointer). */
    static DF_GlHints df_screen_gl_hints = {.profile = DF_GL_CORE,
                                            .major = 3,
                                            .minor = 3,
                                            .doubleBuffer = true,
                                            .depth = 0,
                                            .stencil = 0,
                                            .samples = 0,
                                            .sRGB = false,
                                            .robustness = false,
                                            .debug = false,
                                            .noError = false,
                                            .releaseBehavior = DF_GL_RELEASE_NONE,
                                            .renderer = DF_GL_ACCELERATED};
    df_set_global_hints_open_gl(&df_screen_gl_hints);

    /* Load the GL function tables (GLX/WGL/CGL) before context creation.
       Failure here just means no GL context — the software path still
       works. */
    df_load_gl();

    /* Create DF window */
    df_screen_ctx->window = df_os_window_create(title, 0, 0, df_screen_ctx->screen_width, df_screen_ctx->screen_height,
                                                DF_WINDOW_NO_POSITION | DF_WINDOW_OPEN_GL | DF_WINDOW_ALLOW_DND);
    if (!df_screen_ctx->window) {
        free(df_screen_ctx->df_screen_state.buffer);
        free(df_screen_ctx);
        df_screen_ctx = NULL;
        return false;
    }

    /* Try the OpenGL renderer; on any failure fall back to the
       software rasterizer (pixel buffer + surface + blitSurface). */
    gl_render_init(df_screen_ctx->window);

    if (!gl_render_active()) {
        /* Allocate pixel buffer */
        df_screen_ctx->pixel_buffer = malloc(df_screen_ctx->screen_width * df_screen_ctx->screen_height * 3);
        if (!df_screen_ctx->pixel_buffer) {
            free(df_screen_ctx->df_screen_state.buffer);
            df_os_window_close(df_screen_ctx->window);
            free(df_screen_ctx);
            df_screen_ctx = NULL;
            return false;
        }

        /* Clear pixel buffer */
        memset(df_screen_ctx->pixel_buffer, 0, df_screen_ctx->screen_width * df_screen_ctx->screen_height * 3);

        /* Create software surface */
        df_screen_ctx->surface = df_os_window_create_surface(df_screen_ctx->window, df_screen_ctx->pixel_buffer, df_screen_ctx->screen_width,
                                                             df_screen_ctx->screen_height, DF_FORMAT_RGB8);
        if (!df_screen_ctx->surface) {
            free(df_screen_ctx->pixel_buffer);
            free(df_screen_ctx->df_screen_state.buffer);
            df_os_window_close(df_screen_ctx->window);
            free(df_screen_ctx);
            df_screen_ctx = NULL;
            return false;
        }
    }

    /* Enable events */
    df_os_window_set_enabled_events(df_screen_ctx->window, DF_EVENT_KEY_EVENTS_FLAG | DF_EVENT_MOUSE_EVENTS_FLAG | DF_EVENT_WINDOW_EVENTS_FLAG |
                                                               DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG | DF_EVENT_WINDOW_CLOSE_FLAG |
                                                               DF_EVENT_DATA_DRAG_DROP_EVENTS_FLAG);

    /* Always build the drop-node list so df_os_window_get_data_drop works
       even on the first poll, before any event has been dequeued */
    df_set_build_dnd(true);

    /* Don't allow shrinking below one text cell grid */
    df_os_window_set_min_size(df_screen_ctx->window, DF_TEXT_WIDTH * 8, DF_TEXT_HEIGHT * 16);

    /* Repaint immediately on resize events: on Windows WM_SIZE arrives
       inside the modal move/size loop where the main loop is blocked,
       so without this the display would only update on mouse release */
    df_set_event_callback(DF_EVENT_WINDOW_RESIZED, df_screen_on_window_resized);
#endif

    /* Initialize other state */
    df_screen_ctx->zoom = 1;
    df_screen_ctx->blink_counter = 0;
    df_screen_ctx->blink_state = -1;   /* no blink phase rendered yet */
    df_screen_ctx->frame_dirty = true; /* first frame must render */
    df_screen_ctx->should_close = false;
    key_q_head = 0;
    key_q_count = 0;
    df_screen_ctx->mouse_buttons = 0;
    df_screen_ctx->mouse_row = 0;
    df_screen_ctx->mouse_col = 0;
    df_screen_ctx->resize_callback = NULL;
    df_screen_ctx->close_callback = NULL;
    df_screen_ctx->drop_callback = NULL;
    df_screen_ctx->cursor_sp = 0;

    update_render_metrics();

    return true;
}

/* Shutdown */
void df_screen_shutdown(void) {
    if (!df_screen_ctx)
        return;

    gl_render_shutdown();

    if (df_screen_ctx->surface) {
        df_surface_free(df_screen_ctx->surface);
        df_screen_ctx->surface = NULL;
    }

    if (df_screen_ctx->pixel_buffer) {
        free(df_screen_ctx->pixel_buffer);
        df_screen_ctx->pixel_buffer = NULL;
    }

    if (df_screen_ctx->window) {
        df_os_window_close(df_screen_ctx->window);
        df_screen_ctx->window = NULL;
    }

    if (df_screen_ctx->df_screen_state.buffer) {
        free(df_screen_ctx->df_screen_state.buffer);
        df_screen_ctx->df_screen_state.buffer = NULL;
    }

    free(df_screen_ctx);
    df_screen_ctx = NULL;
}

/* Clear screen */
void df_screen_clear_screen(void) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer)
        return;

    DF_Cell empty_cell = {' ', df_screen_ctx->df_screen_state.current_attr};
    for (int i = 0; i < df_screen_ctx->df_screen_state.width * df_screen_ctx->df_screen_state.height; i++) {
        df_screen_ctx->df_screen_state.buffer[i] = empty_cell;
    }
    df_screen_ctx->frame_dirty = true;
}

/* Clear window */
void df_screen_clear_window(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer)
        return;

    DF_Cell empty_cell = {' ', df_screen_ctx->df_screen_state.current_attr};

    for (uint16_t row = row1; row <= row2 && row < df_screen_ctx->df_screen_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < df_screen_ctx->df_screen_state.width; col++) {
            df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col] = empty_cell;
        }
    }
    df_screen_ctx->frame_dirty = true;
}

/* Write character */
void df_screen_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer)
        return;
    if (row >= df_screen_ctx->df_screen_state.height || col >= df_screen_ctx->df_screen_state.width)
        return;

    df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col].character = ch;
    df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col].attribute = attr;
    df_screen_ctx->frame_dirty = true;
}

/* Write string */
void df_screen_write_string(const char *str, uint16_t row, uint16_t col, uint8_t attr) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer || !str)
        return;
    if (row >= df_screen_ctx->df_screen_state.height)
        return;

    uint16_t len = strlen(str);
    for (uint16_t i = 0; i < len && col + i < df_screen_ctx->df_screen_state.width; i++) {
        df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col + i].character = (uint8_t)str[i];
        df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col + i].attribute = attr;
    }
    df_screen_ctx->frame_dirty = true;
}

/* Read character */
uint16_t df_screen_read_char(uint16_t row, uint16_t col) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer)
        return 0;
    if (row >= df_screen_ctx->df_screen_state.height || col >= df_screen_ctx->df_screen_state.width)
        return 0;

    DF_Cell cell = df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col];
    return cell.character | (cell.attribute << 8);
}

/* Read rectangle */
void df_screen_read_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2, void *buffer) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer || !buffer)
        return;

    uint16_t *dest = (uint16_t *)buffer;
    for (uint16_t row = row1; row <= row2 && row < df_screen_ctx->df_screen_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < df_screen_ctx->df_screen_state.width; col++) {
            DF_Cell cell = df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col];
            *dest++ = cell.character | (cell.attribute << 8);
        }
    }
}

/* Write rectangle */
void df_screen_write_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2, const void *buffer) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer || !buffer)
        return;

    const uint16_t *src = (const uint16_t *)buffer;
    for (uint16_t row = row1; row <= row2 && row < df_screen_ctx->df_screen_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < df_screen_ctx->df_screen_state.width; col++) {
            uint16_t val = *src++;
            df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col].character = val & 0xFF;
            df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col].attribute = (val >> 8) & 0xFF;
        }
    }
    df_screen_ctx->frame_dirty = true;
}

/* Set cursor */
void df_screen_set_cursor(uint16_t row, uint16_t col) {
    if (!df_screen_ctx)
        return;
    if (row < df_screen_ctx->df_screen_state.height)
        df_screen_ctx->df_screen_state.cursor_row = row;
    if (col < df_screen_ctx->df_screen_state.width)
        df_screen_ctx->df_screen_state.cursor_col = col;
    df_screen_ctx->frame_dirty = true;
}

/* Set cursor visible */
void df_screen_set_cursor_visible(bool visible) {
    if (!df_screen_ctx)
        return;
    df_screen_ctx->df_screen_state.cursor_visible = visible;
    df_screen_ctx->frame_dirty = true;
}

/* Get cursor */
void df_screen_get_cursor(uint16_t *row, uint16_t *col) {
    if (!df_screen_ctx)
        return;
    if (row)
        *row = df_screen_ctx->df_screen_state.cursor_row;
    if (col)
        *col = df_screen_ctx->df_screen_state.cursor_col;
}

/* Push the current cursor position on the save stack */
void df_screen_save_cursor(void) {
    if (!df_screen_ctx || df_screen_ctx->cursor_sp >= 64)
        return;
    uint16_t row = 0, col = 0;
    df_screen_get_cursor(&row, &col);
    df_screen_ctx->cursor_stack[df_screen_ctx->cursor_sp++] = ((uint32_t)row << 16) | col;
}

/* Pop and restore the most recently saved cursor position */
void df_screen_restore_cursor(void) {
    if (!df_screen_ctx || df_screen_ctx->cursor_sp == 0)
        return;
    uint32_t pos = df_screen_ctx->cursor_stack[--df_screen_ctx->cursor_sp];
    df_screen_set_cursor((uint16_t)(pos >> 16), (uint16_t)(pos & 0xffff));
}

/* Set the cursor shape. The VGA hardware cursor is a full-width
   scan-line band, so both shapes are horizontal strips: BLOCK fills
   the cell (overwrite mode), LINE is a bottom underscore band
   (insert mode) */
void df_screen_set_cursor_shape(int shape) {
    if (!df_screen_ctx)
        return;
    if (shape == DF_CURSOR_LINE) {
        df_screen_ctx->df_screen_state.cursor_x0 = 0;
        df_screen_ctx->df_screen_state.cursor_x1 = 8;
        df_screen_ctx->df_screen_state.cursor_y0 = 13;
        df_screen_ctx->df_screen_state.cursor_y1 = 16;
    } else {
        df_screen_ctx->df_screen_state.cursor_x0 = 0;
        df_screen_ctx->df_screen_state.cursor_x1 = 8;
        df_screen_ctx->df_screen_state.cursor_y0 = 0;
        df_screen_ctx->df_screen_state.cursor_y1 = 16;
    }
    df_screen_ctx->frame_dirty = true;
}

/* Current blink phase; updated once per df_screen_render_display call */
bool df_screen_cursor_blink_on(void) {
    return df_screen_ctx ? df_screen_ctx->df_screen_state.cursor_blink : false;
}

/* Apply a new window size (in window pixels): grow/shrink the RGB
   pixel buffer and recreate the surface against it in software mode
   (RGB8 = 3 bytes/px); the GL renderer needs no pixel buffer. Then
   adapt the text grid to the new size and recompute render metrics. */
static void apply_window_size(int w, int h) {
    if (!df_screen_ctx || w <= 0 || h <= 0)
        return;

    bool size_ok = gl_render_active();
    if (size_ok) {
        df_screen_ctx->screen_width = (uint16_t)w;
        df_screen_ctx->screen_height = (uint16_t)h;
    } else {
        uint8_t *nb = (uint8_t *)malloc((size_t)w * h * 3);
        if (nb) {
            DF_Surface *ns = df_os_window_create_surface(df_screen_ctx->window, nb, w, h, DF_FORMAT_RGB8);
            if (ns) {
                if (df_screen_ctx->surface)
                    df_surface_free(df_screen_ctx->surface);
                free(df_screen_ctx->pixel_buffer);
                df_screen_ctx->surface = ns;
                df_screen_ctx->pixel_buffer = nb;
                df_screen_ctx->screen_width = (uint16_t)w;
                df_screen_ctx->screen_height = (uint16_t)h;
                memset(nb, 0, (size_t)w * h * 3);
                size_ok = true;
            } else {
                free(nb);
            }
        }
    }
    if (!size_ok)
        return;

    /* adapt the text grid to the new window size: cells have a
       layout pitch of 8*zoom x 16*zoom px; the window minimum size
       keeps the grid at or above 80x25 cells. The only cap is the
       uint16_t cell-coordinate range; allocation failure is handled
       by df_screen_set_size. */
    int z = df_screen_ctx->zoom;
    if (z < 1)
        z = 1;
    int cols = w / (8 * z);
    int rows = h / (16 * z);
    if (cols < DF_TEXT_WIDTH)
        cols = DF_TEXT_WIDTH;
    if (rows < DF_TEXT_HEIGHT)
        rows = DF_TEXT_HEIGHT;
    if (cols > 65535)
        cols = 65535;
    if (rows > 65535)
        rows = 65535;
    df_screen_set_size((uint16_t)cols, (uint16_t)rows);

    update_render_metrics();
    if (df_screen_ctx->resize_callback)
        df_screen_ctx->resize_callback((uint16_t)w, (uint16_t)h);
}

#ifndef DFLAT_HEADLESS
/* DF event callback invoked inside the platform event source. On
   Windows WM_SIZE is dispatched inside the modal move/size loop, so
   the main loop cannot drain the queued event until the drag ends;
   applying the size and repainting here makes the client area track
   the drag live. The queued event is still processed afterwards and
   re-applies the same values, so this is idempotent. */
static void df_screen_on_window_resized(const DF_Event *e) {
    if (!df_screen_ctx || !df_screen_ctx->window)
        return;
    apply_window_size(e->update.w, e->update.h);
    df_screen_render_display();
}
#endif

/* Process events */
void df_screen_process_events(void) {
    if (!df_screen_ctx || !df_screen_ctx->window)
        return;

    df_poll_events();

    /* Process DF events */
    DF_Event event;
    while (df_os_window_check_event(df_screen_ctx->window, &event) == true) {
        /* Handle mouse motion: convert pixel coords to text cells,
           accounting for letterbox offset and integer scale */
        if (event.type == DF_EVENT_MOUSE_MOTION) {
            int s = df_screen_ctx->render_scale;
            int mx = event.mouse.x - df_screen_ctx->render_ox;
            int my = event.mouse.y - df_screen_ctx->render_oy;
            int col = mx / (8 * s);
            int row = my / (16 * s);
            if (col < 0)
                col = 0;
            if (row < 0)
                row = 0;
            if (col >= df_screen_ctx->df_screen_state.width)
                col = df_screen_ctx->df_screen_state.width - 1;
            if (row >= df_screen_ctx->df_screen_state.height)
                row = df_screen_ctx->df_screen_state.height - 1;
            df_screen_ctx->mouse_row = (uint16_t)row;
            df_screen_ctx->mouse_col = (uint16_t)col;
        }

        /* Handle mouse button press */
        if (event.type == DF_EVENT_MOUSE_BUTTON_PRESSED) {
            df_screen_ctx->mouse_buttons |= map_mouse_button(event.button.value);
        }

        /* Handle mouse button release */
        if (event.type == DF_EVENT_MOUSE_BUTTON_RELEASED) {
            df_screen_ctx->mouse_buttons &= (uint16_t)~map_mouse_button(event.button.value);
        }

        /* Handle keyboard key press/release: track modifiers and
           translate non-text keys to D-Flat key codes */
        if (event.type == DF_EVENT_KEY_PRESSED || event.type == DF_EVENT_KEY_RELEASED) {
            df_mods = df_mods_from_keymod(event.key.mod);
            if (event.type == DF_EVENT_KEY_PRESSED) {
                uint16_t dos_key = df_map_dos_key(event.key.value);
                if (dos_key != 0)
                    key_queue_push(dos_key);
            }
        }

        /* Handle keyboard character input */
        if (event.type == DF_EVENT_KEY_CHAR) {
            /* Alt+key already produced an ALT_x code; don't also
               deliver the plain character */
            if (!(df_mods & ALTKEY)) {
                uint16_t dos_key = (uint16_t)event.keyChar.value;
                if (dos_key >= 32 && dos_key <= 126)
                    key_queue_push(dos_key);
                /* Ctrl+letter arrives as a C0 control code (1..31); deliver
                   it so the editbox can type control chars verbatim or run
                   the Ctrl_P / clipboard command paths */
                else if ((df_mods & CTRLKEY) && dos_key >= 1 && dos_key <= 31)
                    key_queue_push(dos_key);
            }
        }

        /* Handle window close: route through the registered callback so
           the application close path (save prompts etc.) runs; should_close
           is only a fallback when no callback accepts the request */
        if (event.type == DF_EVENT_WINDOW_CLOSE) {
            if (!df_screen_ctx->close_callback || !df_screen_ctx->close_callback())
                df_screen_ctx->should_close = true;
        }

        /* Handle window resize: in software mode grow/shrink the RGB pixel
           buffer and recreate the surface against it (RGB8 = 3 bytes/px);
           the GL renderer needs no pixel buffer and picks up the new size
           from df_os_window_get_size_in_pixels each frame */
        if (event.type == DF_EVENT_WINDOW_RESIZED) {
            apply_window_size(event.update.w, event.update.h);
        }
    }

    /* File drops: all drop callbacks ran during df_poll_events, so the
       node list is complete here. Nodes live until the next poll's
       df_reset_prev_state. */
    if (df_screen_ctx->drop_callback && df_os_window_did_data_drop(df_screen_ctx->window)) {
        DF_DataDropNode *node = df_os_window_get_data_drop(df_screen_ctx->window);
        for (; node != NULL; node = node->next) {
            if (node->type == DF_DATA_FILE && node->data != NULL)
                df_screen_ctx->drop_callback(node->data);
        }
    }
}

/* Reconcile renderer state with the window's actual size. Called from
   the DF_EVENT_WINDOW_RESIZED event, and directly after programmatic
   df_os_window_resize calls: on Windows a resize issued while the
   window is still hidden produces no WM_SIZE, so the event never
   arrives and screen dims/metrics would stay stale. */
static void sync_window_size(void) {
    if (!df_screen_ctx || !df_screen_ctx->window)
        return;
    int32_t w = 0, h = 0;
    if (!df_os_window_fetch_size(df_screen_ctx->window, &w, &h))
        return;
    if (w == df_screen_ctx->screen_width && h == df_screen_ctx->screen_height)
        return;
    apply_window_size(w, h);
}

/* Pump pending DF events once, then block up to wait_ms for the
   next one. Used by df_mouse_wait() so the button-release event is
   actually seen while D-Flat waits. */
void df_screen_pump_events(int wait_ms) {
#ifdef DFLAT_HEADLESS
    (void)wait_ms;
#endif
    if (df_screen_ctx == NULL)
        return;
    df_screen_process_events();
    /* render so transient states (e.g. a pushed button while
       df_mouse_wait blocks) become visible while waiting */
    df_screen_render_display();
#ifndef DFLAT_HEADLESS
    df_wait_for_event(wait_ms);
#endif
}

/* Register the OS-window-close callback */
void df_screen_set_close_callback(bool (*callback)(void)) {
    if (df_screen_ctx)
        df_screen_ctx->close_callback = callback;
}

/* Register the file-drop callback (native drag-and-drop) */
void df_screen_set_drop_callback(void (*callback)(const char *path)) {
    if (df_screen_ctx)
        df_screen_ctx->drop_callback = callback;
}

/* Register the screen-resize callback (grid size changed) */
void df_screen_set_resize_callback(void (*callback)(uint16_t, uint16_t)) {
    if (df_screen_ctx)
        df_screen_ctx->resize_callback = callback;
}

/* Set the native OS window title */
void df_screen_set_window_title(const char *title) {
    if (df_screen_ctx && df_screen_ctx->window && title)
        df_os_window_set_name(df_screen_ctx->window, title);
}

/* Apply the full native window chrome mask (DF_DECOR_* bits, which
   mirror the DF chrome bit positions). No-op headless. */
void df_screen_set_window_chrome(unsigned decor) {
    if (df_screen_ctx && df_screen_ctx->window)
        df_os_window_set_chrome((DF_Window *)df_screen_ctx->window, (DF_Chrome)decor);
}

/* Lock or unlock interactive window resizing via DF_WINDOW_NO_RESIZE.
   Locking pins min==max to the current window size; unlocking restores
   the one-cell minimum (zoom-aware) and clears the maximum. */
void df_screen_set_window_resizable(bool resizable) {
    if (!df_screen_ctx || !df_screen_ctx->window)
        return;
    DF_Window *w = (DF_Window *)df_screen_ctx->window;
    uint32_t flags = df_os_window_get_flags(w);
    if (resizable) {
        if (flags & DF_WINDOW_NO_RESIZE)
            return;
        flags &= ~DF_WINDOW_NO_RESIZE;
        df_os_window_set_flags(w, (DF_WindowFlags)flags);
        /* setFlags cleared min==max back to 0,0; restore the cell minimum */
        int z = df_screen_ctx->zoom;
        if (z < 1)
            z = 1;
        df_os_window_set_min_size(w, DF_TEXT_WIDTH * 8 * z, DF_TEXT_HEIGHT * 16 * z);
    } else {
        if (flags & DF_WINDOW_NO_RESIZE)
            return;
        flags |= DF_WINDOW_NO_RESIZE;
        df_os_window_set_flags(w, (DF_WindowFlags)flags);
    }
}

/* Should close */
bool df_screen_should_close(void) {
    if (!df_screen_ctx)
        return true;
    return df_screen_ctx->should_close;
}

/* Get key */
uint16_t df_screen_get_key(void) {
    if (key_q_count == 0)
        return 0;
    uint16_t key = key_queue[key_q_head];
    key_q_head = (key_q_head + 1) & (key_q_cap - 1);
    key_q_count--;
    return key;
}

/* Check if key is available */
bool df_screen_keyhit(void) {
    return key_q_count > 0;
}

/* Get mouse buttons */
uint16_t df_screen_get_mouse_buttons(void) {
    if (!df_screen_ctx)
        return 0;
    return df_screen_ctx->mouse_buttons;
}

/* Test hook: inject mouse state so collect_events sees real
   button/position transitions (primarily for headless tests;
   harmless in GUI builds where DF events overwrite it). */
void df_screen_test_mouse(uint16_t buttons, uint16_t row, uint16_t col) {
    if (!df_screen_ctx)
        return;
    df_screen_ctx->mouse_buttons = buttons;
    df_screen_ctx->mouse_row = row;
    df_screen_ctx->mouse_col = col;
}

/* True while any physical mouse button is held, per DF's own
   tracking (updated in the window proc when OS button messages are
   dispatched -- independent of the event queue). */
bool df_screen_any_mouse_button_down(void) {
#ifndef DFLAT_HEADLESS
    for (int b = 0; b < DF_MOUSE_FINAL; b++)
        if (df_is_mouse_down((DF_MouseButton)b))
            return true;
#endif
    return false;
}

/* Get D-Flat modifier/shift state */
uint8_t df_screen_get_mods(void) {
    return df_mods;
}

/* Get mouse position */
void df_screen_get_mouse_position(uint16_t *row, uint16_t *col) {
    if (!df_screen_ctx)
        return;
    if (row)
        *row = df_screen_ctx->mouse_row;
    if (col)
        *col = df_screen_ctx->mouse_col;
}

/* ALT_<key> codes in the order used by df_screen_alt_convert:
   letters first, then digits 0-9 */
static const int df_alt_convert_codes[] = {ALT_A, ALT_B, ALT_C, ALT_D, ALT_E, ALT_F, ALT_G, ALT_H, ALT_I, ALT_J, ALT_K, ALT_L,
                                           ALT_M, ALT_N, ALT_O, ALT_P, ALT_Q, ALT_R, ALT_S, ALT_T, ALT_U, ALT_V, ALT_W, ALT_X,
                                           ALT_Y, ALT_Z, ALT_0, ALT_1, ALT_2, ALT_3, ALT_4, ALT_5, ALT_6, ALT_7, ALT_8, ALT_9};

/* Map an ALT_<key> code to its character ('a'..'z', '0'..'9'), else 0 */
int df_screen_alt_convert(int key) {
    int i;
    for (i = 0; i < 36; i++)
        if (key == df_alt_convert_codes[i])
            break;
    if (i < 26)
        return 'a' + i;
    if (i < 36)
        return '0' + i - 26;
    return 0;
}

/* Get width */
uint16_t df_screen_get_width(void) {
    if (!df_screen_ctx)
        return 0;
    return df_screen_ctx->df_screen_state.width;
}

/* Get height */
uint16_t df_screen_get_height(void) {
    if (!df_screen_ctx)
        return 0;
    return df_screen_ctx->df_screen_state.height;
}

/* Change the text grid dimensions. The top-left overlapping
   region of the cell buffer is preserved (terminal-style
   resize); new cells are cleared to blanks. */
bool df_screen_set_size(uint16_t cols, uint16_t rows) {
    if (!df_screen_ctx || cols == 0 || rows == 0)
        return false;
    if (cols == df_screen_ctx->df_screen_state.width && rows == df_screen_ctx->df_screen_state.height)
        return true;

    DF_Cell *nb = (DF_Cell *)malloc((size_t)cols * rows * sizeof(DF_Cell));
    if (!nb)
        return false;

    /* fill with blank cells using the current attribute */
    for (size_t i = 0; i < (size_t)cols * rows; i++) {
        nb[i].character = ' ';
        nb[i].attribute = df_screen_ctx->df_screen_state.current_attr;
    }

    /* copy the overlapping top-left region */
    uint16_t cc = cols < df_screen_ctx->df_screen_state.width ? cols : df_screen_ctx->df_screen_state.width;
    uint16_t cr = rows < df_screen_ctx->df_screen_state.height ? rows : df_screen_ctx->df_screen_state.height;
    for (uint16_t r = 0; r < cr; r++) {
        memcpy(&nb[(size_t)r * cols], &df_screen_ctx->df_screen_state.buffer[(size_t)r * df_screen_ctx->df_screen_state.width], cc * sizeof(DF_Cell));
    }

    free(df_screen_ctx->df_screen_state.buffer);
    df_screen_ctx->df_screen_state.buffer = nb;
    df_screen_ctx->df_screen_state.width = cols;
    df_screen_ctx->df_screen_state.height = rows;

    /* keep the cursor inside the new grid */
    if (df_screen_ctx->df_screen_state.cursor_row >= rows)
        df_screen_ctx->df_screen_state.cursor_row = rows - 1;
    if (df_screen_ctx->df_screen_state.cursor_col >= cols)
        df_screen_ctx->df_screen_state.cursor_col = cols - 1;
    df_screen_ctx->frame_dirty = true;
    return true;
}

/* Set the text grid dimensions and resize the OS window so the
   requested cell count fits. Values below the 80x25 minimum are
   clamped up; if the window manager grants less than requested, the
   ensuing resize event derives the final grid size. */
bool df_screen_set_cell_size(uint16_t cols, uint16_t rows) {
    if (!df_screen_ctx)
        return false;
    if (cols < DF_TEXT_WIDTH)
        cols = DF_TEXT_WIDTH;
    if (rows < DF_TEXT_HEIGHT)
        rows = DF_TEXT_HEIGHT;

    if (!df_screen_set_size(cols, rows))
        return false;
    update_render_metrics();

    if (df_screen_ctx->window) {
        int z = df_screen_ctx->zoom;
        if (z < 1)
            z = 1;
        df_os_window_resize(df_screen_ctx->window, cols * 8 * z, rows * 16 * z);
        /* A resize issued while the window is hidden may not produce a
           resize event (Windows sends no WM_SIZE until shown); reconcile
           against the real size now so metrics/mouse stay correct. */
        sync_window_size();
    }
    return true;
}

/* Set the integer display zoom. The cell pitch becomes 8*z x 16*z
   layout pixels; the OS window is resized so the current cols x rows
   grid still fits, keeping the visible cell count constant. */
bool df_screen_set_zoom(int z) {
    if (!df_screen_ctx || z < 1 || z > 16)
        return false;
    if (z == df_screen_ctx->zoom)
        return true;

    int cols = df_screen_ctx->df_screen_state.width;
    int rows = df_screen_ctx->df_screen_state.height;
    df_screen_ctx->zoom = z;
    update_render_metrics();

    if (df_screen_ctx->window) {
        /* keep at least the 80x25-cell minimum visible at this zoom;
           a resize-locked window already has min==max pinned */
        if (!(df_os_window_get_flags((DF_Window *)df_screen_ctx->window) & DF_WINDOW_NO_RESIZE))
            df_os_window_set_min_size(df_screen_ctx->window, DF_TEXT_WIDTH * 8 * z, DF_TEXT_HEIGHT * 16 * z);
        /* resize so the same grid fills the window (s_base is ~1 in
           practice; any remainder becomes letterbox) */
        df_os_window_resize(df_screen_ctx->window, cols * 8 * z, rows * 16 * z);
        /* Same hidden-window caveat as df_screen_set_cell_size: reconcile now in
           case no resize event is generated. */
        sync_window_size();
    }
    return true;
}

int df_screen_get_zoom(void) {
    return df_screen_ctx ? df_screen_ctx->zoom : 1;
}

/* Render text buffer to pixel buffer using VGA palette and font.
   The 80x25 text grid is drawn at native 8x16 font resolution
   scaled by render_scale, centered with black letterbox borders. */
static void df_screen_render(void) {
    if (!df_screen_ctx || !df_screen_ctx->df_screen_state.buffer || !df_screen_ctx->pixel_buffer)
        return;

    int sw = df_screen_ctx->screen_width;
    int sh = df_screen_ctx->screen_height;
    int s = df_screen_ctx->render_scale;
    int ox = df_screen_ctx->render_ox;
    int oy = df_screen_ctx->render_oy;

    /* Clear pixel buffer with black background (letterbox) */
    memset(df_screen_ctx->pixel_buffer, 0, (size_t)sw * sh * 3);

    /* Render each character */
    for (uint16_t row = 0; row < df_screen_ctx->df_screen_state.height; row++) {
        for (uint16_t col = 0; col < df_screen_ctx->df_screen_state.width; col++) {
            DF_Cell cell = df_screen_ctx->df_screen_state.buffer[row * df_screen_ctx->df_screen_state.width + col];

            /* Get colors from palette */
            uint8_t fg_idx = DF_GET_FG(cell.attribute);
            uint8_t bg_idx = DF_GET_BG(cell.attribute);
            DF_RGB fg_color = df_screen_palette[fg_idx];
            DF_RGB bg_color = df_screen_palette[bg_idx];

            /* Get font glyph */
            uint8_t ch = cell.character;
            const uint8_t *glyph = &df_font_8x16[ch * 16];

            /* Render each font pixel as an s x s block */
            for (int fy = 0; fy < 16; fy++) {
                uint8_t font_line = glyph[fy];
                int py0 = oy + (row * 16 + fy) * s;
                for (int fx = 0; fx < 8; fx++) {
                    int pixel_set = (font_line >> (7 - fx)) & 1;
                    DF_RGB c = pixel_set ? fg_color : bg_color;
                    int px0 = ox + (col * 8 + fx) * s;
                    for (int dy = 0; dy < s; dy++) {
                        int py = py0 + dy;
                        if (py < 0 || py >= sh)
                            continue;
                        for (int dx = 0; dx < s; dx++) {
                            int px = px0 + dx;
                            if (px < 0 || px >= sw)
                                continue;
                            int offset = (py * sw + px) * 3;
                            df_screen_ctx->pixel_buffer[offset] = c.r;
                            df_screen_ctx->pixel_buffer[offset + 1] = c.g;
                            df_screen_ctx->pixel_buffer[offset + 2] = c.b;
                        }
                    }
                }
            }
        }
    }

    /* Update and blit surface */
    if (df_screen_ctx->surface && df_screen_ctx->window) {
        df_os_window_blit_surface(df_screen_ctx->window, df_screen_ctx->surface);
    }

    /* Render cursor if visible and in the "on" blink phase: fill the
       cursor shape rect (font pixels) inside the cursor's cell */
    if (df_screen_ctx->df_screen_state.cursor_visible && df_screen_ctx->df_screen_state.cursor_blink) {
        int cursor_row = df_screen_ctx->df_screen_state.cursor_row;
        int cursor_col = df_screen_ctx->df_screen_state.cursor_col;

        if (cursor_row < df_screen_ctx->df_screen_state.height && cursor_col < df_screen_ctx->df_screen_state.width) {
            int cx = ox + (cursor_col * 8 + df_screen_ctx->df_screen_state.cursor_x0) * s;
            int cy = oy + (cursor_row * 16 + df_screen_ctx->df_screen_state.cursor_y0) * s;
            int cw = (df_screen_ctx->df_screen_state.cursor_x1 - df_screen_ctx->df_screen_state.cursor_x0) * s;
            int chh = (df_screen_ctx->df_screen_state.cursor_y1 - df_screen_ctx->df_screen_state.cursor_y0) * s;

            for (int y = cy; y < cy + chh; y++) {
                for (int x = cx; x < cx + cw; x++) {
                    if (x < 0 || x >= sw || y < 0 || y >= sh)
                        continue;
                    int offset = (y * sw + x) * 3;
                    df_screen_ctx->pixel_buffer[offset] = 255;     /* R */
                    df_screen_ctx->pixel_buffer[offset + 1] = 255; /* G */
                    df_screen_ctx->pixel_buffer[offset + 2] = 255; /* B */
                }
            }

            /* Re-blit surface with cursor */
            df_os_window_blit_surface(df_screen_ctx->window, df_screen_ctx->surface);
        }
    }
}

/* Render and display. The full-grid rasterize/upload only runs when
   something actually changed (frame_dirty) or the cursor blink phase
   flipped; the phase itself is still refreshed every call so
   df_screen_cursor_blink_on() stays accurate. */
void df_screen_render_display(void) {
    /* Advance the cursor blink phase from the monotonic clock. Runs
       every df_msg_dispatch pass (and inside df_screen_pump_events waits),
       so no OS timer is needed; headless builds update it too. */
    if (df_screen_ctx) {
        DF_TextMode *st = &df_screen_ctx->df_screen_state;
        st->cursor_blink = st->blink_enabled ? ((df_screen_time_ms() / DF_CURSOR_BLINK_MS) & 1) == 0 : true;
        if ((int)st->cursor_blink != df_screen_ctx->blink_state) {
            df_screen_ctx->blink_state = (int)st->cursor_blink;
            if (st->cursor_visible)
                df_screen_ctx->frame_dirty = true;
        }
        if (!df_screen_ctx->frame_dirty)
            return;
        df_screen_ctx->frame_dirty = false;
    }
    if (gl_render_active()) {
        gl_render_frame(df_screen_ctx);
        return;
    }
    df_screen_render();
    /* Software surfaces are updated automatically via df_surface_update */
}

/* Block up to timeout_ms for OS input. No-op in headless builds and
   before the window exists; df_msg_dispatch bounds the timeout by
   the nearest software deadline so timers still fire on time. */
void df_screen_idle_wait(int timeout_ms) {
#ifndef DFLAT_HEADLESS
    if (df_screen_ctx && df_screen_ctx->window) {
        /* A dirty frame must reach the screen promptly: message dispatch
           can mark the screen dirty after this pass's df_screen_render_display
           already ran, so sleeping here would stall the repaint until
           the next OS event or timer deadline. Returning lets the next
           df_msg_dispatch pass render immediately. */
        if (df_screen_ctx->frame_dirty)
            return;
        df_wait_for_event(timeout_ms);
    }
#else
    (void)timeout_ms;
#endif
}

/* Monotonic millisecond clock (D-Flat tick timers run at the DOS
   BIOS rate of 18.2 ticks/second) */
uint64_t df_screen_time_ms(void) {
#ifdef DF_WINDOWS
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
#endif
}
