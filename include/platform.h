/*
 * platform.h - D-Flat platform abstraction layer
 *
 * Single-window OS platform layer (windowing, input events, OpenGL
 * context, clipboard, monitors) for D-Flat. The matching
 * implementation lives in src/platform.c; consumers just include
 * this header for declarations.
 *
 * Implementation is selected automatically from the target OS; the
 * optional defines below tune it:
 *
 *   DF_OPENGL      - OpenGL context/proc-address API (D-Flat uses this)
 *   DF_X11         - force X11 on unix (default except macOS)
 *   DF_NO_X11      - do not fall back to X11 under Wayland
 *   DF_NO_X11_CURSOR / DF_NO_X11_CURSOR_PRELOAD / DF_NO_X11_EXT_PRELOAD
 *                  - X11 extension preload controls
 *   DF_NO_LOAD_WINMM - windows: don't link winmm (timeBeginPeriod)
 *   DF_NO_IOKIT    - macOS: don't use IOKit
 *   DF_NO_UNIX_CLOCK - unix: don't link clock functions
 *   DF_USE_XDL     - X11: load Xlib dynamically via XDL at runtime
 *   DF_COCOA_GRAPHICS_SWITCHING - macOS automatic graphics switching
 *   DF_COCOA_FRAME_NAME - macOS frame name
 *   DF_ADVANCED_SMOOTH_RESIZE - heavier smooth-resize path
 *   DF_NO_INFO     - omit the DF_Info struct (header-only consumers)
 *   DF_NO_GLXWINDOW - don't use GLXWindow
 *   DF_NO_ALLOCATE_MONITORS - never heap-allocate monitors
 *   DF_PREALLOCATED_MONITORS n - preallocated monitor slots (default 6)
 *
 *   DF_ALLOC/DF_FREE/DF_USERPTR - allocator overrides
 *   DF_EXPORT/DF_IMPORT - visibility when building the layer separately
 */

#if _MSC_VER
#    pragma comment(lib, "gdi32")
#    pragma comment(lib, "shell32")
#    pragma comment(lib, "User32")
#    pragma comment(lib, "Advapi32")
#    pragma warning(push)
#    pragma warning(disable : 4996 4191 4127)
#    if _MSC_VER < 600
#        define DF_C89
#    endif
#else
#    if defined(__STDC__) && !defined(__STDC_VERSION__)
#        define DF_C89
#    endif
#endif

/* these OS macros look better & are standardized */
/* plus it helps with cross-compiling */

#if defined(DF_X11) && defined(__APPLE__) && !defined(DF_CUSTOM_BACKEND)
#    define DF_MACOS_X11
#    define DF_UNIX
#endif

#if defined(_WIN32) && !defined(DF_X11) && !defined(DF_UNIX) && !defined(DF_CUSTOM_BACKEND) /* (if you're using X11 on windows some how) */
#    define DF_WINDOWS
#endif
#if (!defined(DF_X11)) && (defined(__unix__) || defined(DF_MACOS_X11) || defined(DF_X11)) && !defined(DF_CUSTOM_BACKEND)
#    define DF_MACOS_X11
#    define DF_X11
#    define DF_UNIX
#elif defined(__APPLE__) && !defined(DF_MACOS_X11) && !defined(DF_X11) && !defined(DF_CUSTOM_BACKEND)
#    define DF_MACOS
#endif

#if defined(DF_X11)
#    ifndef _POSIX_C_SOURCE
#        define _POSIX_C_SOURCE 199309L
#    endif

/* __USE_POSIX199309 is part of glibc internals, and isn't intended to be used outside. */
/* However, it is kept for compatibility with platform code that may depend on it implicitly. */
#    ifndef __USE_POSIX199309
#        define __USE_POSIX199309
#    endif
#endif

#ifndef DF_ASSERT
#    include <assert.h>
#    define DF_ASSERT assert
#endif

#ifndef df_static_assert
#    define df_static_assert(check_name, x) typedef char df_check_##check_name[(x) ? 1 : -1];
#endif

#if !defined(__STDC_VERSION__)
#    define DF_C89
#endif

#if !defined(DF_SNPRINTF) && (defined(DF_X11))
/* required for X11 errors */
#    include <stdio.h>
#    define DF_SNPRINTF snprintf
#endif

#ifndef DF_USERPTR
#    define DF_USERPTR NULL
#endif

#ifndef DF_UNUSED
#    define DF_UNUSED(x) (void)(x)
#endif

#ifndef DF_ROUND
#    define DF_ROUND(x) (int32_t)((x) >= 0 ? (x) + 0.5f : (x) - 0.5f)
#endif

#ifndef DF_ABS
#    define DF_ABS(x) (((x) < 0) ? -(x) : (x))
#endif

#ifndef DF_ROUNDF
#    define DF_ROUNDF(x) (float)((int32_t)((x) + ((x) < 0.0f ? -0.5f : 0.5f)))
#endif

#ifndef DF_MIN
#    define DF_MIN(x, y) ((x < y) ? x : y)
#endif

#ifndef DF_ALLOC
#    include <stdlib.h>
#    define DF_ALLOC malloc
#    define DF_FREE free
#endif

#if !defined(DF_MEMCPY) || !defined(DF_STRNCMP) || !defined(DF_STRNCPY) || !defined(DF_MEMZERO)
#    include <string.h>
#endif

#ifndef DF_MEMZERO
#    define DF_MEMZERO(ptr, num) memset(ptr, 0, num)
#endif

#ifndef DF_MEMCPY
#    define DF_MEMCPY(dist, src, len) memcpy(dist, src, len)
#endif

#ifndef DF_STRNCMP
#    define DF_STRNCMP(s1, s2, max) strncmp(s1, s2, max)
#endif

#ifndef DF_STRNCPY
#    define DF_STRNCPY(dist, src, len) strncpy(dist, src, len)
#endif

#ifndef DF_STRSTR
#    define DF_STRSTR(str, substr) strstr(str, substr)
#endif

#ifndef DF_STRTOL
/* required for X11 XDnD and X11 Monitor DPI */
#    include <stdlib.h>
#    define DF_STRTOL(str, endptr, base) strtol(str, endptr, base)
#    define DF_ATOF(num) atof(num)
#endif

#if !defined(DF_PRINTF) && (defined(DF_DEBUG))
/* required when using DF_DEBUG */
#    include <stdio.h>
#    define DF_PRINTF printf
#endif

#ifndef df_max_events
#    define df_max_events 32
#endif
#ifndef DF_PREALLOCATED_MONITORS
#    define DF_PREALLOCATED_MONITORS 6 /* the number of preallocated monitors */
#elif defined(DF_NO_ALLOCATE_MONITORS) && (DF_PREALLOCATED_MONITORS == 0)
#    warning monitors have no place to be allocated
#endif

#ifndef DF_COCOA_FRAME_NAME
#    define DF_COCOA_FRAME_NAME NULL
#endif

#ifdef DF_WIN95 /* for windows 95 testing (not that it really works) */
#    define DF_NO_PASSTHROUGH
#endif

#if defined(__cplusplus)
extern "C" {
#endif

/* makes sure the header file part is only defined once by default */
#ifndef DF_PLATFORM_H

#    define DF_PLATFORM_H

#    include <limits.h>
#    include <stdbool.h>
#    include <stddef.h>
#    include <stdint.h>

df_static_assert(size64, sizeof(int64_t) == 8) df_static_assert(size32, sizeof(int32_t) == 4) df_static_assert(size16, sizeof(int16_t) == 2)

#    define DF_ENUM(type, name)                                                                                                                                \
        type name;                                                                                                                                             \
        enum name##_enum
#    define DF_BIT(x) (1 << (x))

    /*! @brief Flags for platform initialization */
    typedef DF_ENUM(uint8_t, DF_InitFlags){
        DF_INIT_OPEN_GL = DF_BIT(0),  /*!< Load Native OpenGL */
        DF_INIT_X11 = DF_BIT(3),      /*!< Force X11 (over Wayland) */
        DF_INIT_LIB_DECOR = DF_BIT(4) /*!< attempt to load libdecor and use it for all window creation */
    };

/*! @brief The structure that contains information about the current platform instance */
typedef struct DF_Info DF_Info;

/*! @brief The window stucture for interfacing with the window */
typedef struct DF_Window DF_Window;

/*! @brief The source window stucture for interfacing with the underlying windowing API (e.g. winapi, x11, cocoa) */
typedef struct DF_WindowSrc DF_WindowSrc;

/*! @brief The color format for pixel data */
typedef DF_ENUM(uint8_t, DF_Format){DF_FORMAT_RGB8 = 0, /*!< 8-bit RGB (3 channels) */
                                    DF_FORMAT_BGR8,     /*!< 8-bit BGR (3 channels) */
                                    DF_FORMAT_RGBA8,    /*!< 8-bit RGBA (4 channels) */
                                    DF_FORMAT_ARGB8,    /*!< 8-bit RGBA (4 channels) */
                                    DF_FORMAT_BGRA8,    /*!< 8-bit BGRA (4 channels) */
                                    DF_FORMAT_ABGR8,    /*!< 8-bit BGRA (4 channels) */
                                    DF_FORMAT_COUNT};

/*! @brief layout struct for mapping out format types */
typedef struct DF_ColorLayout {
    int32_t r, g, b, a;
    uint32_t channels;
} DF_ColorLayout;

/*! @brief function type converting raw image data between formats */
typedef void (*df_convert_image_data_func)(uint8_t *dest_data, uint8_t *src_data, const DF_ColorLayout *srcLayout, const DF_ColorLayout *destLayout,
                                           size_t count);

/*! @brief a stucture for interfacing with the underlying native image (e.g. XImage, HBITMAP, etc) */
typedef struct DF_NativeImage DF_NativeImage;

/*! @brief a stucture for interfacing with pixel data as a renderable surface */
typedef struct DF_Surface DF_Surface;

/*! @brief gamma struct for monitors */
typedef struct DF_GammaRamp {
    uint16_t *red;   /*!< array for the red channel */
    uint16_t *green; /*!< array for the green channel */
    uint16_t *blue;  /*!< array for the blue channel */
    size_t count;    /*! count of elements in each channel */
} DF_GammaRamp;

/*! @brief monitor mode data | can be changed by the user (with functions)*/
typedef struct DF_MonitorMode {
    int32_t w, h;             /*!< monitor size */
    float refreshRate;        /*!< monitor refresh rate */
    uint8_t red, blue, green; /*!< sizeof rgb values */
    void *src;                /*!< source API mode */
} DF_MonitorMode;

/*! @brief structure for monitor node and source monitor data */
typedef struct DF_MonitorNode DF_MonitorNode;

/*! @brief structure for monitor data */
typedef struct DF_Monitor {
    int32_t x, y;         /*!< x - y of the monitor */
    char name[128];       /*!< monitor name */
    float scaleX, scaleY; /*!< monitor content scale */
    float pixelRatio;     /*!< pixel ratio for monitor (1.0 for regular, 2.0 for hiDPI)  */
    float physW, physH;   /*!< monitor physical size in inches */
    DF_MonitorMode mode;  /*!< current mode of the monitor */
    void *userPtr;        /*!< pointer for user data */
    DF_MonitorNode *node; /*!< source node data of the monitor */
} DF_Monitor;

/*! @brief what type of request you are making for the monitor */
typedef DF_ENUM(uint8_t, DF_ModeRequest){DF_MONITOR_SCALE = DF_BIT(0),   /*!< scale the monitor size */
                                         DF_MONITOR_REFRESH = DF_BIT(1), /*!< change the refresh rate */
                                         DF_MONITOR_RGB = DF_BIT(2),     /*!< change the monitor RGB bits size */
                                         DF_MONITOR_ALL = DF_MONITOR_SCALE | DF_MONITOR_REFRESH | DF_MONITOR_RGB};

/*! @brief platform-abstract keycodes */
typedef DF_ENUM(uint8_t, DF_Key){DF_KEY_NULL = 0,
                                 DF_KEY_ESCAPE = '\033',
                                 DF_KEY_BACKTICK = '`',
                                 DF_KEY_0 = '0',
                                 DF_KEY_1 = '1',
                                 DF_KEY_2 = '2',
                                 DF_KEY_3 = '3',
                                 DF_KEY_4 = '4',
                                 DF_KEY_5 = '5',
                                 DF_KEY_6 = '6',
                                 DF_KEY_7 = '7',
                                 DF_KEY_8 = '8',
                                 DF_KEY_9 = '9',
                                 DF_KEY_MINUS = '-',
                                 DF_KEY_EQUAL = '=',
                                 DF_KEY_EQUALS = DF_KEY_EQUAL,
                                 DF_KEY_BACK_SPACE = '\b',
                                 DF_KEY_TAB = '\t',
                                 DF_KEY_SPACE = ' ',
                                 DF_KEY_A = 'a',
                                 DF_KEY_B = 'b',
                                 DF_KEY_C = 'c',
                                 DF_KEY_D = 'd',
                                 DF_KEY_E = 'e',
                                 DF_KEY_F = 'f',
                                 DF_KEY_G = 'g',
                                 DF_KEY_H = 'h',
                                 DF_KEY_I = 'i',
                                 DF_KEY_J = 'j',
                                 DF_KEY_K = 'k',
                                 DF_KEY_L = 'l',
                                 DF_KEY_M = 'm',
                                 DF_KEY_N = 'n',
                                 DF_KEY_O = 'o',
                                 DF_KEY_P = 'p',
                                 DF_KEY_Q = 'q',
                                 DF_KEY_R = 'r',
                                 DF_KEY_S = 's',
                                 DF_KEY_T = 't',
                                 DF_KEY_U = 'u',
                                 DF_KEY_V = 'v',
                                 DF_KEY_W = 'w',
                                 DF_KEY_X = 'x',
                                 DF_KEY_Y = 'y',
                                 DF_KEY_Z = 'z',
                                 DF_KEY_PERIOD = '.',
                                 DF_KEY_COMMA = ',',
                                 DF_KEY_SLASH = '/',
                                 DF_KEY_BRACKET = '[',
                                 DF_KEY_CLOSE_BRACKET = ']',
                                 DF_KEY_SEMICOLON = ';',
                                 DF_KEY_APOSTROPHE = '\'',
                                 DF_KEY_BACK_SLASH = '\\',
                                 DF_KEY_RETURN = '\n',
                                 DF_KEY_ENTER = DF_KEY_RETURN,
                                 DF_KEY_DELETE = '\177', /* 127 */
                                 DF_KEY_F1,
                                 DF_KEY_F2,
                                 DF_KEY_F3,
                                 DF_KEY_F4,
                                 DF_KEY_F5,
                                 DF_KEY_F6,
                                 DF_KEY_F7,
                                 DF_KEY_F8,
                                 DF_KEY_F9,
                                 DF_KEY_F10,
                                 DF_KEY_F11,
                                 DF_KEY_F12,
                                 DF_KEY_F13,
                                 DF_KEY_F14,
                                 DF_KEY_F15,
                                 DF_KEY_F16,
                                 DF_KEY_F17,
                                 DF_KEY_F18,
                                 DF_KEY_F19,
                                 DF_KEY_F20,
                                 DF_KEY_F21,
                                 DF_KEY_F22,
                                 DF_KEY_F23,
                                 DF_KEY_F24,
                                 DF_KEY_F25,
                                 DF_KEY_CAPS_LOCK,
                                 DF_KEY_SHIFT_L,
                                 DF_KEY_CONTROL_L,
                                 DF_KEY_ALT_L,
                                 DF_KEY_SUPER_L,
                                 DF_KEY_SHIFT_R,
                                 DF_KEY_CONTROL_R,
                                 DF_KEY_ALT_R,
                                 DF_KEY_SUPER_R,
                                 DF_KEY_UP,
                                 DF_KEY_DOWN,
                                 DF_KEY_LEFT,
                                 DF_KEY_RIGHT,
                                 DF_KEY_INSERT,
                                 DF_KEY_MENU,
                                 DF_KEY_END,
                                 DF_KEY_HOME,
                                 DF_KEY_PAGE_UP,
                                 DF_KEY_PAGE_DOWN,
                                 DF_KEY_NUM_LOCK,
                                 DF_KEY_PAD_SLASH,
                                 DF_KEY_PAD_MULTIPLY,
                                 DF_KEY_PAD_PLUS,
                                 DF_KEY_PAD_MINUS,
                                 DF_KEY_PAD_EQUAL,
                                 DF_KEY_PAD_EQUALS = DF_KEY_PAD_EQUAL,
                                 DF_KEY_PAD1,
                                 DF_KEY_PAD2,
                                 DF_KEY_PAD3,
                                 DF_KEY_PAD4,
                                 DF_KEY_PAD5,
                                 DF_KEY_PAD6,
                                 DF_KEY_PAD7,
                                 DF_KEY_PAD8,
                                 DF_KEY_PAD9,
                                 DF_KEY_PAD0,
                                 DF_KEY_PAD_PERIOD,
                                 DF_KEY_PAD_RETURN,
                                 DF_KEY_SCROLL_LOCK,
                                 DF_KEY_PRINT_SCREEN,
                                 DF_KEY_PAUSE,
                                 DF_KEY_WORLD1,
                                 DF_KEY_WORLD2,
                                 DF_KEY_COUNT,
                                 DF_KEY_FINAL = 256, /* padding for alignment */
                                 DF_KEY_FIRST = DF_KEY_SPACE};

/*! @brief abstract mouse button codes */
typedef DF_ENUM(uint8_t, DF_MouseButton){DF_MOUSE_LEFT = 0, /*!< left mouse button */
                                         DF_MOUSE_MIDDLE,   /*!< mouse-wheel-button */
                                         DF_MOUSE_RIGHT,    /*!< right mouse button */
                                         DF_MOUSE_MISC1,    DF_MOUSE_MISC2, DF_MOUSE_MISC3, DF_MOUSE_MISC4, DF_MOUSE_MISC5, DF_MOUSE_FINAL};

/*! abstract key modifier codes */
typedef DF_ENUM(uint8_t, DF_Keymod){DF_MOD_CAPS_LOCK = DF_BIT(0), DF_MOD_NUM_LOCK = DF_BIT(1), DF_MOD_CONTROL = DF_BIT(2),    DF_MOD_ALT = DF_BIT(3),
                                    DF_MOD_SHIFT = DF_BIT(4),     DF_MOD_SUPER = DF_BIT(5),    DF_MOD_SCROLL_LOCK = DF_BIT(6)};

/*! types of dnd drag actions */
typedef DF_ENUM(uint8_t, DF_DndActionType){
    DF_DND_ACTION_NONE = 0, DF_DND_ACTION_ENTER, /*!< data has been dragged into the window area */
    DF_DND_ACTION_MOVE,                          /*!< the data that was dragged into the window area has moved inside the window */
    DF_DND_ACTION_EXIT                           /*!< the data that was dragged into the window area has left the window */
};

/*! types of transfered data (clipboard, dnd) */
typedef DF_ENUM(uint8_t, DF_DataTransferType){
    DF_DATA_NONE = 0, DF_DATA_TEXT, /*!< plain text string */
    DF_DATA_FILE,                   /*!< file string */
    DF_DATA_URL,                    /*!< URL string */
    DF_DATA_IMAGE,                  /*!< raw image data */
    DF_DATA_UNKNOWN                 /*!< unknown raw data */
};

/*! struct for data transfers, mostly used for the clipboard API */
typedef struct DF_DataTransfer {
    const char *data; /*!< transfered data */
    size_t length;    /*!< the full length of the data in bytes, including null-terminator, if included. null-terminators are ensured when reading data from the
                         platform layer */
    DF_DataTransferType type; /*!< the type of data being transfered */
} DF_DataTransfer;

/*! internal node for a individual data drop */
typedef struct DF_DataDropNode {
    const char *data;             /*!< dropped data */
    size_t length;                /*!< the size of the data in bytes */
    DF_DataTransferType type;     /*!< the type of data being dropped */
    struct DF_DataDropNode *next; /*!< the next drop data node if any [when handling callbacks, this will always be NULL because the linked list is built as
                                     events are processed] */
} DF_DataDropNode;

/*! @brief codes for the event types that can be sent */
typedef DF_ENUM(uint8_t, DF_EventType){
    DF_EVENT_NONE = 0,              /*!< no event has been sent */
    DF_EVENT_KEY_PRESSED,           /*!< a key has been pressed */
    DF_EVENT_KEY_RELEASED,          /*!< a key has been released */
    DF_EVENT_KEY_CHAR,              /*!< keyboard character input event specifically for utf8 input */
    DF_EVENT_MOUSE_BUTTON_PRESSED,  /*!< a mouse button has been pressed (left,middle,right) */
    DF_EVENT_MOUSE_BUTTON_RELEASED, /*!< a mouse button has been released (left,middle,right) */
    DF_EVENT_MOUSE_SCROLL,          /*!< a mouse scroll event */
    DF_EVENT_MOUSE_MOTION,          /*!< the position of the mouse has been changed / the mouse has moved */
    DF_EVENT_MOUSE_RAW_MOTION,      /*!< raw mouse motion */
    DF_EVENT_MOUSE_ENTER,           /*!< mouse entered the window */
    DF_EVENT_MOUSE_LEAVE,           /*!< mouse left the window */
    DF_EVENT_WINDOW_MOVED,          /*!< the window was moved (by the user) */
    DF_EVENT_WINDOW_RESIZED,        /*!< the window was resized (by the user), [on WASM this means the browser was resized] */
    DF_EVENT_WINDOW_FOCUS_IN,       /*!< window is in focus now */
    DF_EVENT_WINDOW_FOCUS_OUT,      /*!< window is out of focus now */
    DF_EVENT_WINDOW_REFRESH,        /*!< The window content needs to be refreshed */
    DF_EVENT_WINDOW_CLOSE,          /*!< the user attempts to close the window */
    DF_EVENT_WINDOW_MAXIMIZED,      /*!< the window was maximized */
    DF_EVENT_WINDOW_MINIMIZED,      /*!< the window was minimized */
    DF_EVENT_WINDOW_RESTORED,       /*!< the window was restored */
    DF_EVENT_DATA_DROP,             /*!< data has been dropped into the window */
    DF_EVENT_DATA_DRAG,             /*!< the start of a drag and drop event, when data is being dragged */
    DF_EVENT_SCALE_UPDATED,         /*!< content scale factor changed */
    DF_EVENT_MONITOR_CONNECTED,     /*!< a monitor has been connected */
    DF_EVENT_MONITOR_DISCONNECTED,  /*!< a monitor has been disconnected */
    DF_EVENT_COUNT                  /*!< the number of event types there are */
};

/*! @brief flags for toggling whether or not an event should be processed */
typedef DF_ENUM(uint32_t, DF_EventFlag){
    DF_EVENT_KEY_PRESSED_FLAG = DF_BIT(DF_EVENT_KEY_PRESSED),
    DF_EVENT_KEY_RELEASED_FLAG = DF_BIT(DF_EVENT_KEY_RELEASED),
    DF_EVENT_KEY_CHAR_FLAG = DF_BIT(DF_EVENT_KEY_CHAR),
    DF_EVENT_MOUSE_SCROLL_FLAG = DF_BIT(DF_EVENT_MOUSE_SCROLL),
    DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG = DF_BIT(DF_EVENT_MOUSE_BUTTON_PRESSED),
    DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG = DF_BIT(DF_EVENT_MOUSE_BUTTON_RELEASED),
    DF_EVENT_MOUSE_MOTION_FLAG = DF_BIT(DF_EVENT_MOUSE_MOTION),
    DF_EVENT_MOUSE_RAW_MOTION_FLAG = DF_BIT(DF_EVENT_MOUSE_RAW_MOTION),
    DF_EVENT_MOUSE_ENTER_FLAG = DF_BIT(DF_EVENT_MOUSE_ENTER),
    DF_EVENT_MOUSE_LEAVE_FLAG = DF_BIT(DF_EVENT_MOUSE_LEAVE),
    DF_EVENT_WINDOW_MOVED_FLAG = DF_BIT(DF_EVENT_WINDOW_MOVED),
    DF_EVENT_WINDOW_RESIZED_FLAG = DF_BIT(DF_EVENT_WINDOW_RESIZED),
    DF_EVENT_WINDOW_FOCUS_IN_FLAG = DF_BIT(DF_EVENT_WINDOW_FOCUS_IN),
    DF_EVENT_WINDOW_FOCUS_OUT_FLAG = DF_BIT(DF_EVENT_WINDOW_FOCUS_OUT),
    DF_EVENT_WINDOW_REFRESH_FLAG = DF_BIT(DF_EVENT_WINDOW_REFRESH),
    DF_EVENT_WINDOW_MAXIMIZED_FLAG = DF_BIT(DF_EVENT_WINDOW_MAXIMIZED),
    DF_EVENT_WINDOW_MINIMIZED_FLAG = DF_BIT(DF_EVENT_WINDOW_MINIMIZED),
    DF_EVENT_WINDOW_RESTORED_FLAG = DF_BIT(DF_EVENT_WINDOW_RESTORED),
    DF_EVENT_DATA_DROP_FLAG = DF_BIT(DF_EVENT_DATA_DROP),
    DF_EVENT_DATA_DRAG_FLAG = DF_BIT(DF_EVENT_DATA_DRAG),
    DF_EVENT_SCALE_UPDATED_FLAG = DF_BIT(DF_EVENT_SCALE_UPDATED),
    DF_EVENT_WINDOW_CLOSE_FLAG = DF_BIT(DF_EVENT_WINDOW_CLOSE),
    DF_EVENT_MONITOR_CONNECTED_FLAG = DF_BIT(DF_EVENT_MONITOR_CONNECTED),
    DF_EVENT_MONITOR_DISCONNECTED_FLAG = DF_BIT(DF_EVENT_MONITOR_DISCONNECTED),
    DF_EVENT_KEY_EVENTS_FLAG = DF_EVENT_KEY_PRESSED_FLAG | DF_EVENT_KEY_RELEASED_FLAG | DF_EVENT_KEY_CHAR_FLAG,
    DF_EVENT_MOUSE_EVENTS_FLAG = DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG | DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG | DF_EVENT_MOUSE_MOTION_FLAG |
                                 DF_EVENT_MOUSE_ENTER_FLAG | DF_EVENT_MOUSE_LEAVE_FLAG | DF_EVENT_MOUSE_SCROLL_FLAG | DF_EVENT_MOUSE_RAW_MOTION_FLAG,
    DF_EVENT_WINDOW_EVENTS_FLAG = DF_EVENT_WINDOW_MOVED_FLAG | DF_EVENT_WINDOW_RESIZED_FLAG | DF_EVENT_WINDOW_REFRESH_FLAG | DF_EVENT_WINDOW_MAXIMIZED_FLAG |
                                  DF_EVENT_WINDOW_MINIMIZED_FLAG | DF_EVENT_WINDOW_RESTORED_FLAG | DF_EVENT_SCALE_UPDATED_FLAG,
    DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG = DF_EVENT_WINDOW_FOCUS_IN_FLAG | DF_EVENT_WINDOW_FOCUS_OUT_FLAG,
    DF_EVENT_DATA_DRAG_DROP_EVENTS_FLAG = DF_EVENT_DATA_DROP_FLAG | DF_EVENT_DATA_DRAG_FLAG,
    DF_EVENT_MONITOR_EVENTS_FLAG = DF_EVENT_MONITOR_CONNECTED_FLAG | DF_EVENT_MONITOR_DISCONNECTED_FLAG,
    df_all_event_flags = DF_EVENT_KEY_EVENTS_FLAG | DF_EVENT_MOUSE_EVENTS_FLAG | DF_EVENT_WINDOW_EVENTS_FLAG | DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG |
                         DF_EVENT_DATA_DRAG_DROP_EVENTS_FLAG | DF_EVENT_WINDOW_CLOSE_FLAG | DF_EVENT_MONITOR_EVENTS_FLAG};

/*! Event structure(s) and union for checking/getting events */

/*! @brief common event data across all events */
typedef struct DF_CommonEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
} DF_CommonEvent;

/*! @brief event data for all focus events */
typedef struct DF_WindowFocusEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    bool state;        /*!< wether or not the window is in focus or not */
} DF_WindowFocusEvent;

/*! @brief event data for any mouse button event (press/release) */
typedef struct DF_MouseButtonEvent {
    DF_EventType type;    /*!< which event has been sent?*/
    DF_Window *win;       /*!< the window this event applies to (for event queue events) */
    DF_MouseButton value; /* !< which mouse button was pressed */
    bool state;           /*!< if the button was pressed or released */
} DF_MouseButtonEvent;

/*! @brief event data for any mouse scroll or raw motion event */
typedef struct DF_MouseDeltaEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    float x, y;        /*!< the raw mouse scroll or motion delta value */
} DF_MouseDeltaEvent;

/*! @brief event data for a mouse position event (DF_EVENT_MOUSE_MOTION) */
typedef struct DF_MouseMotionEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    int32_t x, y;      /*!< mouse x, y of event (or drop point) */
    bool inWindow;     /*!< if the mouse is in the window or not */
} DF_MouseMotionEvent;

/*! @brief event data for a key press/release event */
typedef struct DF_KeyEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    DF_Key value;      /*!< the physical key of the event, refers to where key is physically */
    bool repeat;       /*!< key press event repeated (the key is being held) */
    DF_Keymod mod;     /*!< state of the key modifier state */
    bool state;        /*!< if the key was pressed or released */
} DF_KeyEvent;

/*! @brief event data for a key character event */
typedef struct DF_KeyCharEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    uint32_t value;    /*!< the unicode value of the key */
} DF_KeyCharEvent;

/*! @brief event data for any data drop event */
typedef struct DF_DataDropEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    const DF_DataDropNode *value;
} DF_DataDropEvent;

/*! @brief event data for any data drag event */
typedef struct DF_DataDragEvent {
    DF_EventType type;            /*!< which event has been sent?*/
    DF_Window *win;               /*!< the window this event applies to (for event queue events) */
    int32_t x, y;                 /*!< mouse x, y of event (or drop point) */
    DF_DndActionType action;      /*!< the type of drag action, e.g. enter, leave, move */
    DF_DataTransferType dataType; /*!< the type of data being dragged*/
} DF_DataDragEvent;

/*! @brief event data for when the window scale (DPI) is updated */
typedef struct DF_ScaleUpdatedEvent {
    DF_EventType type; /*!< which event has been sent?*/
    DF_Window *win;    /*!< the window this event applies to (for event queue events) */
    float x, y;        /*!< DPI scaling */
} DF_ScaleUpdatedEvent;

/*! @brief event data for when a monitor is connected, disconnected or updated */
typedef struct DF_MonitorEvent {
    DF_EventType type;         /*!< which event has been sent?*/
    DF_Window *win;            /*!< the window this event applies to (for event queue events) */
    const DF_Monitor *monitor; /*!< the monitor that this event applies to */
    bool state;                /*!< if the monitor is connected or disconnected */
} DF_MonitorEvent;

/*! @breif event data for when the window is updated, moved, resized or refreshed */
typedef struct DF_WindowUpdateEvent {
    DF_EventType type; /*!< the specific event type */
    DF_Window *win;    /*!< the window that was updated */
    int32_t x;         /*!< the new window x OR the x of the rectanglular refresh area */
    int32_t y;         /*!< the new window y OR the y of the rectanglular refresh area */
    int32_t w;         /*!< the new window width OR the width of the rectanglular refresh area */
    int32_t h;         /*!< the new window height OR the height of the rectanglular refresh area */
} DF_WindowUpdateEvent;

/*! @brief union for all of the event stucture types */
typedef union DF_Event {
    DF_EventType type;           /*!< which event has been sent?*/
    DF_CommonEvent common;       /*!< common event data (e.g.) type and win */
    DF_WindowFocusEvent focus;   /*!< event data  for focus in/out events */
    DF_WindowUpdateEvent update; /*!< data for window update/move/resize/refresh events */
    DF_MouseButtonEvent button;  /*!< data for a button press/release */
    DF_MouseDeltaEvent delta;    /*!< data for a mouse scroll or raw motion */
    DF_MouseMotionEvent mouse;   /*!< data for mouse motion events */
    DF_KeyEvent key;             /*!< data for key press/release/hold events */
    DF_KeyCharEvent keyChar;     /*!< data for key character events */
    DF_DataDropEvent drop;       /*!< data dropping events */
    DF_DataDragEvent drag;       /*!< data for data dragging events */
    DF_ScaleUpdatedEvent scale;  /*!< data for dpi scaling update events */
    DF_MonitorEvent monitor;     /*!< data for monitor events */
} DF_Event;

/*!
        @!brief codes for for df_the code is stupid and C++ waitForEvent
        waitMS -> Allows the function to keep checking for events even after there are no more events
                          if waitMS == 0, the loop will not wait for events
                          if waitMS > 0, the loop will wait that many miliseconds after there are no more events until it returns
                          if waitMS == -1 or waitMS == the max size of an unsigned 32-bit int, the loop will not return until it gets another event
*/
typedef DF_ENUM(int32_t, DF_EventWait){DF_EVENT_WAIT_NEXT = -1};

/*! @brief generic event callback function type */
typedef void (*df_generic_func)(const DF_Event *e);

/*! brief structure that holds an array to callback data*/
typedef struct DF_Callbacks {
    df_generic_func arr[DF_EVENT_COUNT]; /*!< an array of all the callbacks */
} DF_Callbacks;

typedef DF_ENUM(uint8_t, DF_FullscreenMode){
    DF_FULLSCREEN_NONE,
    /*!< borderless/windowed fullscreen | the window changes it's size to match the monitor's current mode
                                                                               the window is not hidden and maintains it's size when it is unfocused */
    DF_FULLSCREEN_BORDERLESS, /*!< borderless/windowed fullscreen */
    /*!< exclusive fullscreen | the monitor's mode tries to change to match the window's size.
                                                            The original mode is toggled when the window goes in and out of focus and
                                                            the window is hidden when it is not in focus */
    DF_FULLSCREEN_EXCLUSIVE, /*!< exclusive fullscreen */
};

/*! @brief optional bitwise arguments for making a windows, these can be OR'd together */
typedef DF_ENUM(uint32_t, DF_WindowFlags){
    DF_WINDOW_NO_BORDER = DF_BIT(0),   /*!< the window doesn't have a border / frame / decor */
    DF_WINDOW_NO_RESIZE = DF_BIT(1),   /*!< the window cannot be resized by the user */
    DF_WINDOW_TRANSLUCENT = DF_BIT(2), /*!< translucent window (X11/macOS only) */
    DF_WINDOW_TRANSPARENT = DF_WINDOW_TRANSLUCENT,
    DF_WINDOW_MAXIMIZE = DF_BIT(3),    /*!< window state: maximized (set by the platform) */
    DF_WINDOW_MINIMIZE = DF_BIT(4),    /*!< window state: minimized (set by the platform) */
    DF_WINDOW_OPEN_GL = DF_BIT(5),     /*!< create an OpenGL context (you can also do this manually with df_os_window_create_context_open_gl) */
    DF_WINDOW_NO_POSITION = DF_BIT(7), /*!< the OS / window manager chooses the initial window position */
    DF_WINDOW_ALLOW_DND = DF_BIT(8)    /*!< the window supports drag and drop */
};

/*! @brief OS window chrome (decorations) — which frame elements the
   window manager should draw. Positive mask: set bits ENABLE the
   element. DF_CHROME_DECOR is every decoration except the taskbar
   button; DF_CHROME_ALL includes it. A window with no decor bits set
   is fully chromeless (what DF_WINDOW_NO_BORDER means). */
typedef DF_ENUM(uint32_t, DF_Chrome){DF_CHROME_FRAME = DF_BIT(0),    /*!< sizing border / thick frame */
                                     DF_CHROME_CAPTION = DF_BIT(1),  /*!< title bar                  */
                                     DF_CHROME_MINIMIZE = DF_BIT(2), /*!< minimize button            */
                                     DF_CHROME_MAXIMIZE = DF_BIT(3), /*!< maximize button            */
                                     DF_CHROME_CLOSE = DF_BIT(4),    /*!< close button               */
                                     DF_CHROME_TASKBAR = DF_BIT(5),  /*!< taskbar button             */
                                     DF_CHROME_DECOR = DF_CHROME_FRAME | DF_CHROME_CAPTION | DF_CHROME_MINIMIZE | DF_CHROME_MAXIMIZE | DF_CHROME_CLOSE,
                                     DF_CHROME_ALL = DF_CHROME_DECOR | DF_CHROME_TASKBAR};

/*! @brief the types of icon to set */
typedef DF_ENUM(uint8_t, DF_Icon){DF_ICON_TASKBAR = DF_BIT(0), DF_ICON_WINDOW = DF_BIT(1), DF_ICON_BOTH = DF_ICON_TASKBAR | DF_ICON_WINDOW};

/*! @brief standard mouse icons */
typedef DF_ENUM(uint8_t, DF_MouseIcon){
    DF_MOUSE_ICON_NORMAL = 0,  DF_MOUSE_ICON_ARROW,         DF_MOUSE_ICON_IBEAM,      DF_MOUSE_ICON_TEXT = DF_MOUSE_ICON_IBEAM,
    DF_MOUSE_ICON_CROSSHAIR,   DF_MOUSE_ICON_POINTING_HAND, DF_MOUSE_ICON_RESIZE_EW,  DF_MOUSE_ICON_RESIZE_NS,
    DF_MOUSE_ICON_RESIZE_NWSE, DF_MOUSE_ICON_RESIZE_NESW,   DF_MOUSE_ICON_RESIZE_NW,  DF_MOUSE_ICON_RESIZE_N,
    DF_MOUSE_ICON_RESIZE_NE,   DF_MOUSE_ICON_RESIZE_E,      DF_MOUSE_ICON_RESIZE_SE,  DF_MOUSE_ICON_RESIZE_S,
    DF_MOUSE_ICON_RESIZE_SW,   DF_MOUSE_ICON_RESIZE_W,      DF_MOUSE_ICON_RESIZE_ALL, DF_MOUSE_ICON_NOT_ALLOWED,
    DF_MOUSE_ICON_WAIT,        DF_MOUSE_ICON_PROGRESS,      DF_MOUSE_ICON_ICON_COUNT, DF_MOUSE_ICON_ICON_FINAL = 16 /* padding for alignment */
};

/*! @brief the type of debug message */
typedef DF_ENUM(uint8_t, DF_DebugType){DF_DEBUG_ERROR = 0, DF_DEBUG_WARNING, DF_DEBUG_INFO};

/*! @brief error codes for known failure types */
typedef DF_ENUM(uint8_t, DF_ErrorCode){DF_ERR_OPEN_GL_CONTEXT, /*!< error with the OpenGL context */
                                       DF_ERR_WAYLAND,         DF_ERR_X11,      DF_ERR_CLIPBOARD,   DF_ERR_FAILED_FUNC_LOAD, DF_ERR_BUFFER,
                                       DF_ERR_OBJC_RUNTIME,    DF_ERR_PLATFORM, DF_ERR_EVENT_QUEUE, DF_INFO_WINDOW,          DF_INFO_BUFFER,
                                       DF_INFO_GLOBAL,         DF_INFO_OPEN_GL, DF_WARNING_WAYLAND, DF_WARNING_OPEN_GL};

/*! @brief data for debug messages */
typedef struct DF_DebugInfo {
    DF_DebugType type; /*!< the type of message */
    DF_ErrorCode code; /*!< the code for the specific type of debug message */
    const char *msg;   /*!< string message */
} DF_DebugInfo;

/*! @brief callback function type for debug messags */
typedef void (*df_debug_func)(const DF_DebugInfo *info);

/*! @brief function pointer equivalent of void* */
typedef void (*df_proc)(void);

#    if defined(DF_OPENGL)

/*! @brief abstract structure for interfacing with the underlying OpenGL API */
typedef struct DF_GlContext DF_GlContext;

/*! values for the releaseBehavior hint */
typedef DF_ENUM(int32_t, DF_GlReleaseBehavior){
    DF_GL_RELEASE_FLUSH = 0, /*!< flush the pipeline will be flushed when the context is release */
    DF_GL_RELEASE_NONE       /*!< do nothing on release */
};

/*! values for the profile hint */
typedef DF_ENUM(int32_t, DF_GlProfile){
    DF_GL_CORE = 0,              /*!< the core OpenGL version, e.g. just support for that version */
    DF_GL_FORWARD_COMPATIBILITY, /*!< only compatibility for newer versions of OpenGL as well as the requested version */
    DF_GL_COMPATIBILITY,         /*!< allow compatibility for older versions of OpenGL as well as the requested version */
    DF_GL_ES,                    /*!< use OpenGL ES */
    DF_GL_WEB                    /*!< use WebGL version (otherwise the version is changed to match it's GLES equivalent) */
};

/*! values for the renderer hint */
typedef DF_ENUM(int32_t, DF_GlRenderer){
    DF_GL_ACCELERATED = 0, /*!< hardware accelerated (GPU) */
    DF_GL_SOFTWARE         /*!< software rendered (CPU) */
};

/*! OpenGL initalization hints */
typedef struct DF_GlHints {
    int32_t stencil;                                     /*!< set stencil buffer bit size (0 by default) */
    int32_t samples;                                     /*!< set number of sample buffers (0 by default) */
    int32_t stereo;                                      /*!< hint the context to use stereoscopic frame buffers for 3D (false by default) */
    int32_t auxBuffers;                                  /*!< number of aux buffers (0 by default) */
    int32_t doubleBuffer;                                /*!< request double buffering (true by default) */
    int32_t red, green, blue, alpha;                     /*!< set color bit sizes (all 8 by default) */
    int32_t depth;                                       /*!< set depth buffer bit size (24 by default) */
    int32_t accumRed, accumGreen, accumBlue, accumAlpha; /*!< set accumulated RGBA bit sizes (all 0 by default) */
    bool sRGB;                                           /*!< request sRGA format (false by default) */
    bool robustness; /*!< request a "robust" (as in memory-safe) context (false by default). For more information check the overview section:
                        https://registry.khronos.org/OpenGL/extensions/EXT/EXT_robustness.txt */
    bool debug;      /*!< request OpenGL debugging (false by default). */
    bool noError; /*!< request no OpenGL errors (false by default). This causes OpenGL errors to be undefined behavior. For more information check the overview
                     section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_no_error.txt */
    DF_GlReleaseBehavior
        releaseBehavior;    /*!< hint how the OpenGL driver should behave when changing contexts (DF_GL_RELEASE_NONE by default). For more information check the
                               overview section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_context_flush_control.txt */
    DF_GlProfile profile;   /*!< set OpenGL API profile (DF_GL_CORE by default) */
    int32_t major, minor;   /*!< set the OpenGL API profile version (by default DF_GL_MAJOR is 1, DF_GL_MINOR is 0) */
    DF_GlContext *share;    /*!< Share this OpenGL context with newly created OpenGL contexts; defaults to NULL. */
    DF_GlRenderer renderer; /*!< renderer to use e.g. accelerated or software defaults to accelerated */
} DF_GlHints;

#    endif /* DF_OPENGL */

/**!
 * @brief Initializes the platform layer internally.
 * @param className The class name for the application.
 * @param flags The initialization flags.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
 */
int32_t df_init(const char *className, DF_InitFlags flags);

/**!
 * @brief Deinitializes the current instance of the platform layer.
 */
void df_deinit(void);

/**!
 * @brief Initializes the platform layer using a user-provided DF_Info structure.
 * @param info A pointer to an DF_Info structure to be used for initialization.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
 */
int32_t DF_INIT_PTR(const char *className, DF_InitFlags flags, DF_Info *info);

/**!
 * @brief Deinitializes a specific platform instance stored in the provided DF_Info pointer.
 * @param info A pointer to the DF_Info structure representing the instance to deinitialize.
 */
void df_deinit_ptr(DF_Info *info);

/**!
 * @brief Sets the global DF_Info structure pointer.
 * @param info A pointer to the DF_Info structure to set.
 */
void df_set_info(DF_Info *info);

/**!
 * @brief Retrieves the global DF_Info structure pointer.
 * @return A pointer to the current DF_Info structure.
 */
DF_Info *df_get_info(void);

/**!
 * @brief Retrieves the current Cocoa layer (macOS only).
 * @return A pointer to the Cocoa layer, or NULL if the platform is not in use.
 */
void *df_get_layer_osx(void);

/*! copy image to another image, respecting each image's format */
void df_copy_image_data(uint8_t *dest_data, int32_t w, int32_t h, DF_Format dest_format, uint8_t *src_data, DF_Format src_format,
                        df_convert_image_data_func func);

/**!
 * @brief Creates a new surface from raw pixel data.
 * @param data A pointer to the pixel data buffer.
 * @param w The width of the surface in pixels.
 * @param h The height of the surface in pixels.
 * @param format The pixel format of the data.
 * @return A pointer to the newly created DF_Surface.
 *
 * NOTE: when you create a surface using df_create_surface / ptr, on X11 it uses the root window's visual
 * this means it may fail to render on any other window if the visual does not match
 * df_os_window_create_surface and df_os_window_create_surface_ptr exist only for X11 to address this issues
 */
DF_Surface *df_create_surface(uint8_t *data, int32_t w, int32_t h, DF_Format format);

/**!
 * @brief Creates a surface using a pre-allocated DF_Surface structure.
 * @param data A pointer to the pixel data buffer.
 * @param w The width of the surface in pixels.
 * @param h The height of the surface in pixels.
 * @param format The pixel format of the data.
 * @param surface A pointer to a pre-allocated DF_Surface structure.
 * @return true if successful, false otherwise.
 */
bool df_create_surface_ptr(uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface);

/**!
 * @brief Frees the surface pointer and any buffers used for software rendering.
 * @param surface A pointer to the DF_Surface to free.
 */
void df_surface_free(DF_Surface *surface);

/**!
 * @brief Frees only the internal buffers used for software rendering, leaving the surface struct intact.
 * @param surface A pointer to the DF_Surface whose buffers should be freed.
 */
void df_surface_free_ptr(DF_Surface *surface);

/**!
 * @brief Get the supported modes of a monitor using a pre-allocated array
 * @param monitor the source monitor object
 * @param modes [OUTPUT] a pointer to an allocated array of modes
 * @return the number of (possible) modes, if [modes == NULL] the possible nodes *may* be less than the actual modes
 */
size_t df_monitor_get_modes_ptr(DF_Monitor *monitor, DF_MonitorMode **modes);

/**!
 * @brief Poll and check for monitor updates (this is called internally on monitor update events and df_init)
 */
void df_poll_monitors(void);

/**!
 * @brief free all leftlover monitor data (this is called internally df_deinit)
 */
void df_free_monitors(void);

/**!
 * @brief Retrieves the primary monitor.
 * @return A pointer to the DF_Monitor structure representing the primary monitor.
 */
DF_Monitor *df_get_primary_monitor(void);

/**!
 * @brief Compares two monitor modes to check if they are equivalent.
 * @param mon The first monitor mode.
 * @param mon2 The second monitor mode.
 * @param request The DF_ModeRequest that defines the comparison parameters.
 * @return true if both modes are equivalent, otherwise false.
 */
bool df_monitor_mode_compare(DF_MonitorMode *mon, DF_MonitorMode *mon2, DF_ModeRequest request);

/**!
 * @brief sleep until an event arrives or the timer ends (defined by OS)
 * @param waitMS how long to wait for the next event (in miliseconds)
 */
void df_wait_for_event(int32_t waitMS);

/*!
 * @brief toggles building the drag-and-drop (DND) linked list
 * @param allow true to allow DND building, false to disable
 * @note this is for state checking, the list is created by default if you are using the event queue
 */
void df_set_build_dnd(bool allow);

/**!
 * @brief Sets the callback function for the event.
 * @param the event type for the callback
 * @param func The function to be called when the event is triggered.
 * @return The previously set callback function, if any.
 */
df_generic_func df_set_event_callback(DF_EventType type, df_generic_func func);

/**!
 * @brief check all the events until there are none left and updates window structure attributes
 */
void df_poll_events(void);

/** * @defgroup Input
 * @{ */

/**!
 * @brief returns true if the key is down
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is down or not
 */
bool df_is_key_down(DF_Key key);

/**!
 * @brief returns true if the mouse button is down
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is down or not
 */
bool df_is_mouse_down(DF_MouseButton button);

/** @} */

/**!
 * @brief creates a new window
 * @param name the requested title of the window
 * @param x the requested x position of the window
 * @param y the requested y position of the window
 * @param w the requested width of the window
 * @param h the requested height of the window
 * @param flags extra arguments ((uint32_t)0 means no flags used)
 * @return A pointer to the newly created window structure
 *
 * NOTE: (windows) if the executable has an icon resource named DF_ICON, it will be set as the initial icon for the window
 */
DF_Window *df_os_window_create(const char *name, int32_t x, int32_t y, int32_t w, int32_t h, DF_WindowFlags flags);

/**!
 * @brief creates a new window using a pre-allocated window structure
 * @param name the requested title of the window
 * @param x the requested x position of the window
 * @param y the requested y position of the window
 * @param w the requested width of the window
 * @param h the requested height of the window
 * @param flags extra arguments ((uint32_t)0 means no flags used)
 * @param win a pointer the pre-allocated window structure
 * @return A pointer to the newly created window structure
 */
DF_Window *df_create_window_ptr(const char *name, int32_t x, int32_t y, int32_t w, int32_t h, DF_WindowFlags flags, DF_Window *win);

/**!
 * @brief creates a new surface structure
 * @param win the source window of the surface
 * @param data a pointer to the raw data of the structure (you allocate this)
 * @param w the width the data
 * @param h the height of the data
 * @return A pointer to the newly created surface structure
 *
 * NOTE: when you create a surface using df_create_surface / ptr, on X11 it uses the root window's visual
 * this means it may fail to render on any other window if the visual does not match
 * df_os_window_create_surface and df_os_window_create_surface_ptr exist only for X11 to address this issues
 */
DF_Surface *df_os_window_create_surface(DF_Window *win, uint8_t *data, int32_t w, int32_t h, DF_Format format);

/**!
 * @brief creates a new surface structure using a pre-allocated surface structure
 * @param win the source window of the surface
 * @param data a pointer to the raw data of the structure (you allocate this)
 * @param w the width the data
 * @param h the height of the data
 * @param a pointer to the pre-allocated surface structure
 * @return a bool if the creation was successful or not
 */
bool df_os_window_create_surface_ptr(DF_Window *win, uint8_t *data, int32_t w, int32_t h, DF_Format format, DF_Surface *surface);

/**!
 * @brief blits a surface stucture to the window
 * @param win a pointer the window to blit to
 * @param surface a pointer to the surface
 */
void df_os_window_blit_surface(DF_Window *win, DF_Surface *surface);

/**!
 * @brief gets the size of the window | with DF_Window.w and window.h
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
 */
bool df_os_window_get_size(DF_Window *win, int32_t *w, int32_t *h);

/**!
 * @brief gets the size of the window in exact pixels
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
 */
bool df_os_window_get_size_in_pixels(DF_Window *win, int32_t *w, int32_t *h);

/**!
 * @brief gets the flags of the window | returns DF_Window._flags
 * @param win a pointer to the window
 * @return the window flags
 */
uint32_t df_os_window_get_flags(DF_Window *win);

/**!
 * @brief sets the types of events you want the window to receive
 * @param win a pointer to the target window
 * @param events the event flags to enable (use df_all_event_flags for all)
 */
void df_os_window_set_enabled_events(DF_Window *win, DF_EventFlag events);

/**!
 * @brief sets the macOS layer object associated with the window
 * @param win a pointer to the target window
 * @param layer a pointer to the macOS layer object
 * @note Only available on macOS platforms
 */
void df_os_window_set_layer_osx(DF_Window *win, void *layer);

/** * @defgroup Window_management
 * @{ */

/*! set the window flags (will undo flags if they don't match the old ones) */
void df_os_window_set_flags(DF_Window *win, DF_WindowFlags);

/**!
 * @brief polls and pops the next event with the matching target window in event queue, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return true if an event was found, false otherwise
 *
 * NOTE: Using this function without a loop may cause event lag.
 * For multi-threaded systems, use df_poll_events combined with df_os_window_check_queued_event.
 *
 * Example:
 * DF_Event event;
 * while (df_os_window_check_event(win, &event)) {
 *     // handle event
 * }
 */
bool df_os_window_check_event(DF_Window *win, DF_Event *event);

/**!
 * @brief pops the first queued event with the matching target window, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return true if an event was found, false otherwise
 */
bool df_os_window_check_queued_event(DF_Window *win, DF_Event *event);

/**!
 * @brief closes the window and frees its associated structure
 * @param win a pointer to the target window
 */
void df_os_window_close(DF_Window *win);

/**!
 * @brief closes the window without freeing its structure
 * @param win a pointer to the target window
 */
void df_os_window_close_ptr(DF_Window *win);

/**!
 * @brief fetches the size of the window through the OS (and updates the internal values)
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
 */
bool df_os_window_fetch_size(DF_Window *win, int32_t *w, int32_t *h);

/**!
 * @brief moves the window to a new position on the screen
 * @param win a pointer to the target window
 * @param x the new x position
 * @param y the new y position
 */
void df_os_window_move(DF_Window *win, int32_t x, int32_t y);

/**!
 * @brief resizes the window to the given dimensions
 * @param win a pointer to the target window
 * @param w the new width
 * @param h the new height
 */
void df_os_window_resize(DF_Window *win, int32_t w, int32_t h);

/**!
 * @brief sets the minimum size of the window
 * @param win a pointer to the target window
 * @param w the minimum width
 * @param h the minimum height
 */
void df_os_window_set_min_size(DF_Window *win, int32_t w, int32_t h);

/**!
 * @brief sets the maximum size of the window
 * @param win a pointer to the target window
 * @param w the maximum width
 * @param h the maximum height
 */
void df_os_window_set_max_size(DF_Window *win, int32_t w, int32_t h);

/**!
 * @brief toggles window borders / frame / decor
 * @param win a pointer to the target window
 * @param border true for bordered, false for borderless
 */
void df_os_window_set_border(DF_Window *win, bool border);

/**! @brief sets which OS chrome elements (frame, caption, min/max/close
   buttons, taskbar button) the window manager should draw. The mask is
   a combination of DF_Chrome* bits; pass the full desired state.
   Platform support varies: Win32 and macOS honor every bit, X11 honors
   the function bits best-effort, Wayland only supports all-or-nothing
   decorations. */
void df_os_window_set_chrome(DF_Window *win, DF_Chrome mask);

/**! @brief reapplies the window's chrome mask to the OS window.
   Called internally by df_os_window_set_chrome; platform implementations
   recompute all decoration state from win->internal.chrome. */
void df_os_window_update_chrome(DF_Window *win);

#    ifndef DF_NO_PASSTHROUGH
#    endif

/**!
 * @brief renames the window
 * @param win a pointer to the target window
 * @param name the new title string for the window
 */
void df_os_window_set_name(DF_Window *win, const char *name);

/**!
 * @brief Shows the window if it was hidden.
 * @param win The target window.
 */
void df_os_window_show(DF_Window *win);

/**!
 * @brief Checks if the window is currently hidden.
 * @param win The target window.
 * @return True if the window is hidden.
 */
bool df_os_window_is_hidden(DF_Window *win);

/**!
 * @brief Checks if the window is minimized.
 * @param win The target window.
 * @return True if the window is minimized.
 */
bool df_os_window_is_minimized(DF_Window *win);

/**!
 * @brief Checks if the window is maximized.
 * @param win The target window.
 * @return True if the window is maximized.
 */
bool df_os_window_is_maximized(DF_Window *win);

/*!
 * @brief checks if there is data being dragged into or within the window
 * @param win a pointer to the target window
 * @return true if data is being dragged, false otherwise
 */
bool df_os_window_is_data_dragging(DF_Window *win);

/*!
 * @brief gets the position of a data drag
 * @param win a pointer to the target window
 * @param x [OUTPUT] pointer to store the x position
 * @param y [OUTPUT] pointer to store the y position
 * @return true if there is an active drag, false otherwise
 */
bool df_os_window_get_data_drag(DF_Window *win, int32_t *x, int32_t *y);

/*!
 * @brief checks if a data drop occurred in the window (first frame only)
 * @param win a pointer to the target window
 * @return true if data was dropped, false otherwise
 */
bool df_os_window_did_data_drop(DF_Window *win);

/*!
 * @brief retrieves data from a data drop (drag and drop)
 * @param win a pointer to the target window
 * @return a valid pointer to the root drag node if a data drop occurred, NULL otherwise
 */
DF_DataDropNode *df_os_window_get_data_drop(DF_Window *win);

/*!
 * @brief toggles drag-and-drop (DND) support for the window
 * @param win a pointer to the target window
 * @param allow true to allow DND, false to disable
 * @note DF_WINDOW_ALLOW_DND must still be passed when creating the window
 */
void df_os_window_set_dnd(DF_Window *win, bool allow);

/*!
 * @brief checks if drag-and-drop (DND) is allowed
 * @param win a pointer to the target window
 * @return true if DND is enabled, false otherwise
 */
bool df_os_window_allows_dnd(DF_Window *win);

/** @} */

/** * @defgroup Monitor
 * @{ */

/**!
 * @brief Retrieves the monitor structure associated with the window.
 * @param win The target window.
 * @return The monitor structure of the window.
 */
DF_Monitor *df_os_window_get_monitor(DF_Window *win);

/** @} */

/** * @defgroup Clipboard
 * @{ */

/**!
 * @brief Reads clipboard data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
 */
const DF_DataTransfer *df_read_clipboard(DF_DataTransferType requestedType);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param requestedType the requested clipboard data type to attempt to read
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns true on success and false on failure
 */
bool df_read_clipboard_ptr(DF_DataTransferType requestedType, uint8_t *buffer, size_t capacity, DF_DataTransfer *data);

/**!
 * @brief Reads clipboard string data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
 */
const DF_DataTransfer *df_read_clipboard_string(void);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns true on success and false on failure
 */
bool df_read_clipboard_string_ptr(uint8_t *buffer, size_t capacity, DF_DataTransfer *data);

/**!
 * @brief Writes data to the clipboard.
 * @param data The data to be written to the clipboard, including the length and type.
 * @param returns true on success and false on failure
 */
bool df_write_clipboard(const DF_DataTransfer *data);
/** @} */

/** * @defgroup error handling
 * @{ */

/**!
 * @brief Sends a debug message manually through the currently set debug callback.
 * @param type The type of debug message being sent.
 * @param err The associated error code.
 * @param msg The debug message text.
 */
void df_debug_callback(DF_DebugType type, DF_ErrorCode code, const char *msg);
/** @} */

/** * @defgroup graphics_API
 * @{ */

#    if defined(DF_OPENGL)
/* these are generic OpenGL functions */

/*! @brief loads the OpenGL library (native GL builds only; false otherwise) */
bool df_load_gl(void);

/*! @brief unloads the OpenGL library */
void df_unload_gl(void);

/**!
 * @brief Sets the global OpenGL hints to the specified pointer.
 * @param hints A pointer to the DF_GlHints structure containing the desired OpenGL settings.
 */
void df_set_global_hints_open_gl(DF_GlHints *hints);

/**!
 * @brief Gets the current global OpenGL hints pointer.
 * @return A pointer to the currently active DF_GlHints structure.
 */
DF_GlHints *df_get_global_hints_open_gl(void);

#    endif

/*! native rendering API functions */
#    if defined(DF_OPENGL)
/* these are native OpenGL specific functions */

/*!< make the window the current OpenGL drawing context

        NOTE:
        if you want to switch the graphics context's thread,
        you have to run df_os_window_make_current_context_open_gl(NULL); on the old thread
        then df_os_window_make_current_context_open_gl(valid_window) on the new thread
*/

/**!
 * @brief Creates and allocates an OpenGL context that can be attached to a window.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return A pointer to the newly created DF_GlContext.
 */
DF_GlContext *df_create_context_open_gl(DF_GlHints *hints);

/**!
 * @brief Creates an OpenGL context that can be attached to a window, using a preallocated context structure.
 * @param ctx A pointer to an already allocated DF_GlContext structure.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return true on success, false on failure.
 */
bool df_create_context_ptr_open_gl(DF_GlContext *ctx, DF_GlHints *hints);

/**!
 * @brief Deletes and frees the OpenGL context.
 * @param ctx A pointer to the DF_GlContext to delete.
 *
 * @note Only use this version if you allocated a context with df_create_context_open_gl
 * @note This is automatically called by df_os_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with df_os_window_set_context_open_gl(win, NULL) after calling this function
 */
void df_delete_context_open_gl(DF_GlContext *ctx);

/**!
 * @brief Deletes the OpenGL context without freeing its memory.
 * @param win A pointer to the DF_Window.
 * @param ctx A pointer to the DF_GlContext to delete.
 *
 * @note Only use this version if you allocated a context with df_create_context_open_gl
 * @note This is automatically called by df_os_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with df_os_window_set_context_open_gl(win, NULL) after calling this function
 */
void df_delete_context_ptr_open_gl(DF_GlContext *ctx);

/**!
 * @brief sets the window's context to a context that was already created
 * @param win A pointer to the DF_Window.
 * @param ctx A pointer to the DF_GlContext to use.
 * @return boolean true for success, false for failure
 */
bool df_os_window_set_context_open_gl(DF_Window *win, DF_GlContext *ctx);

/**!
 * @brief Retrieves the OpenGL context associated with a window.
 * @param win A pointer to the DF_Window.
 * @return A pointer to the associated DF_GlContext, or NULL if none exists .
 */
DF_GlContext *df_os_window_get_context_open_gl(DF_Window *win);

/**!
 * @brief Retrieves the native source context from an DF_GlContext.
 * @param ctx A pointer to the DF_GlContext.
 * @return A pointer to the native OpenGL context handle.
 */
void *DF_GL_CONTEXT_GET_SOURCE_CONTEXT(DF_GlContext *ctx);

/**!
 * @brief Makes the OpenGL context of the specified window current.
 * @param win A pointer to the DF_Window whose context should be made current.
 *
 * @note To move a context between threads, call df_os_window_make_current_context_open_gl(NULL)
 *       on the old thread before making it current on the new one.
 */
void df_os_window_make_current_context_open_gl(DF_Window *win);

/**!
 * @brief Swaps the OpenGL buffers for the specified window.
 * @param win A pointer to the DF_Window whose buffers should be swapped.
 */
void df_os_window_swap_buffers_open_gl(DF_Window *win);

/**!
 * @brief Retrieves the current OpenGL context.
 * @return A pointer to the currently active OpenGL context (GLX, WGL, Cocoa, or WebGL backend).
 */
void *df_get_current_context_open_gl(void);

/**!
 * @brief Retrieves the current OpenGL surface.
 * @return A pointer to the currently active OpenGL surface (GLX, WGL, Cocoa, or WebGL backend).
 */
void *df_get_current_surface_open_gl(void);

/**!
 * @brief Sets the OpenGL swap interval (vsync).
 * @param win A pointer to the DF_Window.
 * @param swapInterval The desired swap interval value (0 to disable vsync, 1 to enable).
 */
void df_os_window_swap_interval_open_gl(DF_Window *win, int32_t swapInterval);

/**!
 * @brief Retrieves the address of a native OpenGL procedure.
 * @param procname The name of the OpenGL function to look up.
 * @return A pointer to the function, or NULL if not found.
 */
df_proc df_get_proc_address_open_gl(const char *procname);

/**!
 * @brief Checks whether a specific platform-dependent OpenGL extension is supported.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return true if supported, false otherwise.
 */
bool df_extension_supported_platform_open_gl(const char *extension, size_t len);
#    endif

/** @} */

/** * @defgroup Supporting
 * @{ */

/**!
 * @brief Pushes an event into the platform event queue.
 * @param event A pointer to the DF_Event to be added to the queue.
 */
void df_event_queue_push(const DF_Event *event);

/**!
 * @brief Pushes an event into the platform event queue and calls the callback.
 * @param event A pointer to the DF_Event to be added to the queue.
 */
void df_event_queue_push_and_call(const DF_Event *event);

/**!
 * @brief Clears all events from the platform event queue without processing them.
 */
void df_event_queue_flush(void);

/**!
 * @brief Pops the next event from the platform event queue.
 * @return A pointer to the popped DF_Event, or NULL if the queue is empty.
 */
DF_Event *df_event_queue_pop(void);

/**!
 * @brief Pops the next event from the platform event queue that matches the target window, pushing back events that don't match.
 * @param win A pointer to the target DF_Window.
 * @return A pointer to the popped DF_Event, or NULL if the queue is empty.
 */
DF_Event *df_os_window_event_queue_pop(DF_Window *win);

/** @} */
#endif /* DF_PLATFORM_H */

#if defined(__cplusplus)
}
#endif
