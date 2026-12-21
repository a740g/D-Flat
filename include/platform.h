/*
 * platform.h - D-Flat platform abstraction layer
 *
 * Single-window OS platform layer (windowing, input events, OpenGL
 * context, clipboard, monitors) absorbed from the vendored RGFW
 * single-header library and rebranded/trimmed for D-Flat. The matching
 * implementation lives in src/platform.c (define DF_IMPLEMENTATION
 * there only - consumers just include this header for declarations).
 *
 * Implementation is selected automatically from the target OS; the
 * optional defines below tune it:
 *
 *   DF_OPENGL      - OpenGL context/proc-address API (D-Flat uses this)
 *   DF_EGL         - EGL instead of native GL entry points
 *   DF_X11         - force X11 on unix (default except macOS)
 *   DF_WAYLAND     - enable Wayland (may be combined with X11)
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
 *   DF_USE_INT     - use plain C int types instead of stdint.h
 *   DF_Bool x      - override the boolean type (default u8)
 */


#if _MSC_VER
	#pragma comment(lib, "gdi32")
	#pragma comment(lib, "shell32")
	#pragma comment(lib, "User32")
	#pragma comment(lib, "Advapi32")
    #pragma warning( push )
	#pragma warning( disable : 4996 4191 4127)
    #if _MSC_VER < 600
        #define DF_C89
    #endif
#else
    #if defined(__STDC__) && !defined(__STDC_VERSION__)
        #define DF_C89
    #endif
#endif

/* these OS macros look better & are standardized */
/* plus it helps with cross-compiling */

#ifdef __EMSCRIPTEN__
	#define DF_WASM
	#ifdef DF_EGL
		#define DF_OPENGL
	#endif
#endif

#if defined(DF_X11) && defined(__APPLE__) && !defined(DF_CUSTOM_BACKEND)
	#define DF_MACOS_X11
	#define DF_UNIX
#endif

#if defined(_WIN32) && !defined(DF_X11) && !defined(DF_UNIX) && !defined(DF_WASM) && !defined(DF_CUSTOM_BACKEND) /* (if you're using X11 on windows some how) */
	#define DF_WINDOWS
#endif
#if defined(DF_WAYLAND)
	#define DF_DEBUG /* wayland will be in debug mode by default for now */
	#define DF_UNIX
	#ifdef DF_OPENGL
		#define DF_EGL
	#endif
	#ifdef DF_X11
		#define DF_DYNAMIC
	#endif
#endif
#if (!defined(DF_WAYLAND) && !defined(DF_X11)) && (defined(__unix__) || defined(DF_MACOS_X11) || defined(DF_X11))  && !defined(DF_WASM)  && !defined(DF_CUSTOM_BACKEND)
		#define DF_MACOS_X11
		#define DF_X11
		#define DF_UNIX
#elif defined(__APPLE__) && !defined(DF_MACOS_X11) && !defined(DF_X11)  && !defined(DF_WASM)  && !defined(DF_CUSTOM_BACKEND)
	#define DF_MACOS
#endif

#if defined(DF_X11) || defined(DF_WASM) || defined(DF_WAYLAND)
	#ifndef _POSIX_C_SOURCE
		#define _POSIX_C_SOURCE 199309L
	#endif

	/* __USE_POSIX199309 is part of glibc internals, and isn't intended to be used outside. */
	/* However, existing RGFW code may depend on it implicitly. */
	#ifndef __USE_POSIX199309
		#define __USE_POSIX199309
	#endif
#endif

#ifndef DF_ASSERT
	#include <assert.h>
	#define DF_ASSERT assert
#endif

#ifndef df_static_assert
	#define df_static_assert(check_name, x) typedef char df_check_##check_name[(x) ? 1 : -1];
#endif

#if !defined(__STDC_VERSION__)
    #define DF_C89
#endif

#if !defined(DF_SNPRINTF) && (defined(DF_X11) || defined(DF_WAYLAND))
	/* required for X11 errors */
	#include <stdio.h>
	#define DF_SNPRINTF snprintf
#endif

#ifndef DF_USERPTR
	#define DF_USERPTR NULL
#endif

#ifndef DF_UNUSED
	#define DF_UNUSED(x) (void)(x)
#endif

#ifndef DF_ROUND
	#define DF_ROUND(x) (i32)((x) >= 0 ? (x) + 0.5f : (x) - 0.5f)
#endif

#ifndef DF_ABS
	#define DF_ABS(x) (((x) < 0) ? -(x) : (x))
#endif

#ifndef DF_ROUNDF
	#define DF_ROUNDF(x) (float)((i32)((x) + ((x) < 0.0f ? -0.5f : 0.5f)))
#endif

#ifndef DF_MIN
	#define DF_MIN(x, y) ((x < y) ? x : y)
#endif

#ifndef DF_ALLOC
	#include <stdlib.h>
	#define DF_ALLOC malloc
	#define DF_FREE free
#endif

#if !defined(DF_MEMCPY) || !defined(DF_STRNCMP) || !defined(DF_STRNCPY) || !defined(DF_MEMZERO)
	#include <string.h>
#endif

#ifndef DF_MEMZERO
	#define DF_MEMZERO(ptr, num) memset(ptr, 0, num)
#endif

#ifndef DF_MEMCPY
	#define DF_MEMCPY(dist, src, len) memcpy(dist, src, len)
#endif

#ifndef DF_STRNCMP
	#define DF_STRNCMP(s1, s2, max) strncmp(s1, s2, max)
#endif

#ifndef DF_STRNCPY
	#define DF_STRNCPY(dist, src, len) strncpy(dist, src, len)
#endif

#ifndef DF_STRSTR
	#define DF_STRSTR(str, substr) strstr(str, substr)
#endif

#ifndef DF_STRTOL
	/* required for X11 XDnD and X11 Monitor DPI */
	#include <stdlib.h>
	#define DF_STRTOL(str, endptr, base) strtol(str, endptr, base)
	#define DF_ATOF(num) atof(num)
#endif

#if !defined(DF_PRINTF) && ( defined(DF_DEBUG) || defined(DF_WAYLAND) )
    /* required when using DF_DEBUG */
    #include <stdio.h>
    #define DF_PRINTF printf
#endif

#ifndef df_max_events
	#define df_max_events 32
#endif
#ifndef DF_PREALLOCATED_MONITORS
	#define DF_PREALLOCATED_MONITORS 6 /* the number of preallocated monitors */
#elif defined(DF_NO_ALLOCATE_MONITORS) && (DF_PREALLOCATED_MONITORS == 0)
	#warning RGFW monitors have no place to be allocated
#endif

#ifndef DF_COCOA_FRAME_NAME
	#define DF_COCOA_FRAME_NAME NULL
#endif

#ifdef DF_WIN95 /* for windows 95 testing (not that it really works) */
	#define DF_NO_PASSTHROUGH
#endif

#if defined(__cplusplus) && !defined(__EMSCRIPTEN__)
	extern "C" {
#endif

/* makes sure the header file part is only defined once by default */
#ifndef DF_PLATFORM_H

#define DF_PLATFORM_H

#include <stddef.h>
#include <limits.h>

#ifndef df_int_defined
	#ifdef DF_USE_INT /* optional for any system that might not have stdint.h */
		typedef unsigned char       u8;
		typedef signed char         i8;
		typedef unsigned short     u16;
		typedef signed short 	   i16;
		#if INT_MAX == 0x7FFFFFFF
			typedef unsigned int  u32;
			typedef signed int    i32;
		#else
			typedef unsigned long int  u32;
			typedef signed long int    i32;
		#endif
		#if LONG_MAX == 0x7FFFFFFFFFFFFFFFL
	typedef unsigned long u64;
			typedef signed long   i64;
		#else
			typedef unsigned long long u64;
			typedef signed long long   i64;
		#endif
	#else /* use stdint standard types instead of c "standard" types */
		#include <stdint.h>

		typedef uint8_t     u8;
		typedef int8_t      i8;
		typedef uint16_t   u16;
		typedef int16_t    i16;
		typedef uint32_t   u32;
		typedef int32_t    i32;
		typedef uint64_t   u64;
		typedef int64_t    i64;
	#endif
	#define df_int_defined
#endif

df_static_assert(size64, sizeof(i64) == 8)
df_static_assert(size32, sizeof(i32) == 4)
df_static_assert(size16, sizeof(i16) == 2)

#ifndef DF_BOOL_DEFINED
    #define DF_BOOL_DEFINED
    typedef u8 DF_Bool;
#endif

#define DF_BOOL(x) (DF_Bool)((x) != 0) /* force a value to be 0 or 1 */
#define DF_TRUE (DF_Bool)1
#define DF_FALSE (DF_Bool)0

#define DF_ENUM(type, name) type name; enum name##_enum
#define DF_BIT(x) (1 << (x))

#ifdef DF_VULKAN

	#if defined(DF_WAYLAND) && defined(DF_X11)
		#define VK_USE_PLATFORM_WAYLAND_KHR
		#define VK_USE_PLATFORM_XLIB_KHR
		#define df_vk_surface ((df_using_wayland()) ? ("VK_KHR_wayland_surface") : ("VK_KHR_xlib_surface"))
	#elif defined(DF_WAYLAND)
		#define VK_USE_PLATFORM_WAYLAND_KHR
		#define df_vk_surface "VK_KHR_wayland_surface"
	#elif defined(DF_X11)
		#define VK_USE_PLATFORM_XLIB_KHR
		#define df_vk_surface "VK_KHR_xlib_surface"
	#elif defined(DF_WINDOWS)
		#define VK_USE_PLATFORM_WIN32_KHR
		#define OEMRESOURCE
		#define df_vk_surface "VK_KHR_win32_surface"
	#elif defined(DF_MACOS) && !defined(DF_MACOS_X11)
		#define VK_USE_PLATFORM_MACOS_MVK
		#define df_vk_surface "VK_MVK_macos_surface"
	#else
		#define df_vk_surface NULL
	#endif

	#ifndef DF_NO_INCLUDE_VULKAN
		#include <vulkan/vulkan.h>
	#endif

	#if defined(DF_X11)
		typedef VkResult (VKAPI_PTR *df_vk_create_xlib_surface_khr_proc)(VkInstance, const VkXlibSurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *df_vk_get_physical_device_xlib_presentation_support_khr_proc)(VkPhysicalDevice, uint32_t, Display*, VisualID);
	#endif
	#ifdef DF_WAYLAND
		typedef VkResult (VKAPI_PTR *df_vk_create_wayland_surface_khr_proc)(VkInstance, const VkWaylandSurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *df_vk_get_physical_device_wayland_presentation_support_khr_proc)(VkPhysicalDevice, uint32_t, struct wl_display*);
	#endif
	#ifdef DF_WINDOWS
		typedef VkResult (VKAPI_PTR *df_vk_create_win32_surface_khr_proc)(VkInstance, const VkWin32SurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *df_vk_get_physical_device_win32_presentation_support_khr_proc)(VkPhysicalDevice, uint32_t);
	#endif
#endif

/*! @brief Flags for RGFW initialization */
typedef DF_ENUM(u8, DF_InitFlags) {
	DF_INIT_OPEN_GL = DF_BIT(0), /*!< Load Native OpenGL */
	DF_INIT_EGL = DF_BIT(1), /*!< Load EGL */
	DF_INIT_VULKAN = DF_BIT(2), /*!< Load Vulkan */
	DF_INIT_X11 = DF_BIT(3), /*!< Force X11 (over Wayland) */
	DF_INIT_LIB_DECOR = DF_BIT(4) /*!< attempt to load libdecor and use it for all window creation */
};

/*! @brief The stucture that contains information about the current RGFW instance */
typedef struct DF_Info DF_Info;

/*! @brief The window stucture for interfacing with the window */
typedef struct DF_Window DF_Window;

/*! @brief The source window stucture for interfacing with the underlying windowing API (e.g. winapi, wayland, cocoa, etc) */
typedef struct DF_WindowSrc DF_WindowSrc;

/*! @brief The color format for pixel data */
typedef DF_ENUM(u8, DF_Format) {
	DF_FORMAT_RGB8 = 0,    /*!< 8-bit RGB (3 channels) */
	DF_FORMAT_BGR8,    /*!< 8-bit BGR (3 channels) */
	DF_FORMAT_RGBA8,   /*!< 8-bit RGBA (4 channels) */
	DF_FORMAT_ARGB8,   /*!< 8-bit RGBA (4 channels) */
	DF_FORMAT_BGRA8,   /*!< 8-bit BGRA (4 channels) */
	DF_FORMAT_ABGR8,   /*!< 8-bit BGRA (4 channels) */
	DF_FORMAT_COUNT
};

/*! @brief layout struct for mapping out format types */
typedef struct DF_ColorLayout {  i32 r, g, b, a; u32 channels;  } DF_ColorLayout;

/*! @brief function type converting raw image data between formats */
typedef void (* df_convert_image_data_func)(u8* dest_data, u8* src_data, const DF_ColorLayout* srcLayout, const DF_ColorLayout* destLayout, size_t count);

/*! @brief a stucture for interfacing with the underlying native image (e.g. XImage, HBITMAP, etc) */
typedef struct DF_NativeImage DF_NativeImage;

/*! @brief a stucture for interfacing with pixel data as a renderable surface */
typedef struct DF_Surface DF_Surface;

/*! @brief gamma struct for monitors */
typedef struct DF_GammaRamp {
	u16* red; /*!< array for the red channel */
	u16* green; /*!< array for the green channel */
	u16* blue; /*!< array for the blue channel */
	size_t count; /*! count of elements in each channel */
} DF_GammaRamp;

/*! @brief monitor mode data | can be changed by the user (with functions)*/
typedef struct DF_MonitorMode {
	i32 w, h; /*!< monitor size */
	float refreshRate; /*!< monitor refresh rate */
	u8 red, blue, green; /*!< sizeof rgb values */
	void* src; /*!< source API mode */
} DF_MonitorMode;

/*! @brief structure for monitor node and source monitor data */
typedef struct DF_MonitorNode DF_MonitorNode;

/*! @brief structure for monitor data */
typedef struct DF_Monitor {
	i32 x, y; /*!< x - y of the monitor */
	char name[128]; /*!< monitor name */
	float scaleX, scaleY; /*!< monitor content scale */
	float pixelRatio; /*!< pixel ratio for monitor (1.0 for regular, 2.0 for hiDPI)  */
	float physW, physH; /*!< monitor physical size in inches */
	DF_MonitorMode mode; /*!< current mode of the monitor */
	void* userPtr; /*!< pointer for user data */
	DF_MonitorNode* node; /*!< source node data of the monitor */
} DF_Monitor;

/*! @brief what type of request you are making for the monitor */
typedef DF_ENUM(u8, DF_ModeRequest) {
	DF_MONITOR_SCALE = DF_BIT(0), /*!< scale the monitor size */
	DF_MONITOR_REFRESH = DF_BIT(1), /*!< change the refresh rate */
	DF_MONITOR_RGB = DF_BIT(2), /*!< change the monitor RGB bits size */
	DF_MONITOR_ALL = DF_MONITOR_SCALE | DF_MONITOR_REFRESH | DF_MONITOR_RGB
};

/*! a raw pointer to the underlying mouse handle for setting and creating custom mouse icons */
typedef void df_mouse;


/*! @brief RGFW's abstract keycodes */
typedef DF_ENUM(u8, DF_Key) {
	DF_KEY_NULL = 0,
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
	DF_KEY_FIRST = DF_KEY_SPACE
};

/*! @brief abstract mouse button codes */
typedef DF_ENUM(u8, DF_MouseButton) {
	DF_MOUSE_LEFT = 0, /*!< left mouse button */
	DF_MOUSE_MIDDLE, /*!< mouse-wheel-button */
	DF_MOUSE_RIGHT, /*!< right mouse button */
	DF_MOUSE_MISC1, DF_MOUSE_MISC2, DF_MOUSE_MISC3, DF_MOUSE_MISC4, DF_MOUSE_MISC5,
	DF_MOUSE_FINAL
};

/*! abstract key modifier codes */
typedef DF_ENUM(u8, DF_Keymod) {
	DF_MOD_CAPS_LOCK = DF_BIT(0),
	DF_MOD_NUM_LOCK  = DF_BIT(1),
	DF_MOD_CONTROL  = DF_BIT(2),
	DF_MOD_ALT = DF_BIT(3),
	DF_MOD_SHIFT  = DF_BIT(4),
	DF_MOD_SUPER = DF_BIT(5),
	DF_MOD_SCROLL_LOCK = DF_BIT(6)
};

/*! types of dnd drag actions */
typedef DF_ENUM(u8, DF_DndActionType) {
	DF_DND_ACTION_NONE = 0,
	DF_DND_ACTION_ENTER, /*!< data has been dragged into the window area */
	DF_DND_ACTION_MOVE, /*!< the data that was dragged into the window area has moved inside the window */
	DF_DND_ACTION_EXIT /*!< the data that was dragged into the window area has left the window */
};

/*! types of transfered data (clipboard, dnd) */
typedef DF_ENUM(u8, DF_DataTransferType) {
	DF_DATA_NONE = 0,
	DF_DATA_TEXT, /*!< plain text string */
	DF_DATA_FILE, /*!< file string */
	DF_DATA_URL, /*!< URL string */
	DF_DATA_IMAGE, /*!< raw image data */
	DF_DATA_UNKNOWN /*!< unknown raw data */
};

/*! struct for data transfers, mostly used for the clipboard API */
typedef struct DF_DataTransfer {
	const char* data; /*!< transfered data */
	size_t length; /*!< the full length of the data in bytes, including null-terminator, if included. null-terminators are ensured when reading data from the platform layer */
	DF_DataTransferType type; /*!< the type of data being transfered */
} DF_DataTransfer;

/*! internal node for a individual data drop */
typedef struct DF_DataDropNode {
	const char* data; /*!< dropped data */
	size_t length; /*!< the size of the data in bytes */
	DF_DataTransferType type; /*!< the type of data being dropped */
	struct DF_DataDropNode* next; /*!< the next drop data node if any [when handling callbacks, this will always be NULL because the linked list is built as events are processed] */
} DF_DataDropNode;

/*! @brief codes for the event types that can be sent */
typedef DF_ENUM(u8, DF_EventType) {
	DF_EVENT_NONE = 0, /*!< no event has been sent */
 	DF_EVENT_KEY_PRESSED, /*!< a key has been pressed */
	DF_EVENT_KEY_RELEASED, /*!< a key has been released */
	DF_EVENT_KEY_CHAR, /*!< keyboard character input event specifically for utf8 input */
	DF_EVENT_MOUSE_BUTTON_PRESSED, /*!< a mouse button has been pressed (left,middle,right) */
	DF_EVENT_MOUSE_BUTTON_RELEASED, /*!< a mouse button has been released (left,middle,right) */
	DF_EVENT_MOUSE_SCROLL, /*!< a mouse scroll event */
	DF_EVENT_MOUSE_MOTION, /*!< the position of the mouse has been changed / the mouse has moved */
	DF_EVENT_MOUSE_RAW_MOTION, /*!< raw mouse motion */
	DF_EVENT_MOUSE_ENTER, /*!< mouse entered the window */
	DF_EVENT_MOUSE_LEAVE, /*!< mouse left the window */
	DF_EVENT_WINDOW_MOVED, /*!< the window was moved (by the user) */
	DF_EVENT_WINDOW_RESIZED, /*!< the window was resized (by the user), [on WASM this means the browser was resized] */
	DF_EVENT_WINDOW_FOCUS_IN, /*!< window is in focus now */
	DF_EVENT_WINDOW_FOCUS_OUT, /*!< window is out of focus now */
	DF_EVENT_WINDOW_REFRESH, /*!< The window content needs to be refreshed */
	DF_EVENT_WINDOW_CLOSE, /*!< the user attempts to close the window */
	DF_EVENT_WINDOW_MAXIMIZED, /*!< the window was maximized */
	DF_EVENT_WINDOW_MINIMIZED, /*!< the window was minimized */
	DF_EVENT_WINDOW_RESTORED, /*!< the window was restored */
	DF_EVENT_DATA_DROP, /*!< data has been dropped into the window */
	DF_EVENT_DATA_DRAG, /*!< the start of a drag and drop event, when data is being dragged */
	DF_EVENT_SCALE_UPDATED, /*!< content scale factor changed */
	DF_EVENT_MONITOR_CONNECTED, /*!< a monitor has been connected */
	DF_EVENT_MONITOR_DISCONNECTED, /*!< a monitor has been disconnected */
	DF_EVENT_COUNT, /*!< the number of event types there are */
	DF_EVENT_MOUSE_POS_CHANGED = DF_EVENT_MOUSE_MOTION /*!< alias for DF_EVENT_MOUSE_MOTION (may be deleted at some point) */
};

/*! @brief flags for toggling whether or not an event should be processed */
typedef DF_ENUM(u32, DF_EventFlag) {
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
    DF_EVENT_SCALE_UPDATED_FLAG = DF_BIT(DF_EVENT_SCALE_UPDATED),
    DF_EVENT_WINDOW_CLOSE_FLAG = DF_BIT(DF_EVENT_WINDOW_CLOSE),
    DF_EVENT_DATA_DROP_FLAG = DF_BIT(DF_EVENT_DATA_DROP),
    DF_EVENT_DATA_DRAG_FLAG = DF_BIT(DF_EVENT_DATA_DRAG),
	DF_EVENT_MONITOR_CONNECTED_FLAG = DF_BIT(DF_EVENT_MONITOR_CONNECTED),
	DF_EVENT_MONITOR_DISCONNECTED_FLAG = DF_BIT(DF_EVENT_MONITOR_DISCONNECTED),
    DF_EVENT_MOUSE_POS_CHANGED_FLAG = DF_EVENT_MOUSE_MOTION_FLAG, /* alias for DF_EVENT_MOUSE_MOTION_FLAG (may be deleted at some point) */

    DF_EVENT_KEY_EVENTS_FLAG = DF_EVENT_KEY_PRESSED_FLAG | DF_EVENT_KEY_RELEASED_FLAG | DF_EVENT_KEY_CHAR_FLAG,
    DF_EVENT_MOUSE_EVENTS_FLAG = DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG | DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG | DF_EVENT_MOUSE_MOTION_FLAG | DF_EVENT_MOUSE_ENTER_FLAG | DF_EVENT_MOUSE_LEAVE_FLAG | DF_EVENT_MOUSE_SCROLL_FLAG | DF_EVENT_MOUSE_RAW_MOTION_FLAG,
    DF_EVENT_WINDOW_EVENTS_FLAG = DF_EVENT_WINDOW_MOVED_FLAG | DF_EVENT_WINDOW_RESIZED_FLAG | DF_EVENT_WINDOW_REFRESH_FLAG | DF_EVENT_WINDOW_MAXIMIZED_FLAG | DF_EVENT_WINDOW_MINIMIZED_FLAG | DF_EVENT_WINDOW_RESTORED_FLAG | DF_EVENT_SCALE_UPDATED_FLAG,
    DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG = DF_EVENT_WINDOW_FOCUS_IN_FLAG | DF_EVENT_WINDOW_FOCUS_OUT_FLAG,
    DF_EVENT_DATA_DRAG_DROP_EVENTS_FLAG = DF_EVENT_DATA_DROP_FLAG | DF_EVENT_DATA_DRAG_FLAG,
	DF_EVENT_MONITOR_EVENTS_FLAG = DF_EVENT_MONITOR_CONNECTED_FLAG | DF_EVENT_MONITOR_DISCONNECTED_FLAG,
    df_all_event_flags = DF_EVENT_KEY_EVENTS_FLAG | DF_EVENT_MOUSE_EVENTS_FLAG | DF_EVENT_WINDOW_EVENTS_FLAG | DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG | DF_EVENT_DATA_DRAG_DROP_EVENTS_FLAG | DF_EVENT_WINDOW_CLOSE_FLAG | DF_EVENT_MONITOR_EVENTS_FLAG
};

/*! Event structure(s) and union for checking/getting events */

/*! @brief common event data across all events */
typedef struct DF_CommonEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
} DF_CommonEvent;

/*! @brief event data for all focus events */
typedef struct DF_WindowFocusEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	DF_Bool state; /*!< wether or not the window is in focus or not */
} DF_WindowFocusEvent;

/*! @brief event data for any mouse button event (press/release) */
typedef struct DF_MouseButtonEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	DF_MouseButton value; /* !< which mouse button was pressed */
	DF_Bool state; /*!< if the button was pressed or released */
} DF_MouseButtonEvent;

/*! @brief event data for any mouse scroll or raw motion event */
typedef struct DF_MouseDeltaEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	float x, y; /*!< the raw mouse scroll or motion delta value */
} DF_MouseDeltaEvent;

/*! @brief event data for a mouse position event (DF_EVENT_MOUSE_MOTION) */
typedef struct DF_MouseMotionEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	i32 x, y; /*!< mouse x, y of event (or drop point) */
	DF_Bool inWindow; /*!< if the mouse is in the window or not */
} DF_MouseMotionEvent;

/*! @brief event data for a key press/release event */
typedef struct DF_KeyEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	DF_Key value; /*!< the physical key of the event, refers to where key is physically */
	DF_Bool repeat; /*!< key press event repeated (the key is being held) */
	DF_Keymod mod; /*!< state of the key modifier state */
	DF_Bool state; /*!< if the key was pressed or released */
} DF_KeyEvent;

/*! @brief event data for a key character event */
typedef struct DF_KeyCharEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	u32 value; /*!< the unicode value of the key */
} DF_KeyCharEvent;

/*! @brief event data for any data drop event */
typedef struct DF_DataDropEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	const DF_DataDropNode* value;
} DF_DataDropEvent;

/*! @brief event data for any data drag event */
typedef struct DF_DataDragEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	i32 x, y; /*!< mouse x, y of event (or drop point) */
	DF_DndActionType action; /*!< the type of drag action, e.g. enter, leave, move */
	DF_DataTransferType dataType; /*!< the type of data being dragged*/
} DF_DataDragEvent;

/*! @brief event data for when the window scale (DPI) is updated */
typedef struct DF_ScaleUpdatedEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	float x, y; /*!< DPI scaling */
} DF_ScaleUpdatedEvent;

/*! @brief event data for when a monitor is connected, disconnected or updated */
typedef struct DF_MonitorEvent {
	DF_EventType type; /*!< which event has been sent?*/
	DF_Window* win; /*!< the window this event applies to (for event queue events) */
	const DF_Monitor* monitor; /*!< the monitor that this event applies to */
	DF_Bool state; /*!< if the monitor is connected or disconnected */
} DF_MonitorEvent;

/*! @breif event data for when the window is updated, moved, resized or refreshed */
typedef struct DF_WindowUpdateEvent {
	DF_EventType type; /*!< the specific event type */
	DF_Window* win; /*!< the window that was updated */
	i32 x; /*!< the new window x OR the x of the rectanglular refresh area */
	i32 y; /*!< the new window y OR the y of the rectanglular refresh area */
	i32 w; /*!< the new window width OR the width of the rectanglular refresh area */
	i32 h; /*!< the new window height OR the height of the rectanglular refresh area */
} DF_WindowUpdateEvent;

/*! @brief union for all of the event stucture types */
typedef union DF_Event {
	DF_EventType type; /*!< which event has been sent?*/
	DF_CommonEvent common; /*!< common event data (e.g.) type and win */
	DF_WindowFocusEvent focus; /*!< event data  for focus in/out events */
	DF_WindowUpdateEvent update; /*!< data for window update/move/resize/refresh events */
	DF_MouseButtonEvent button; /*!< data for a button press/release */
	DF_MouseDeltaEvent delta; /*!< data for a mouse scroll or raw motion */
	DF_MouseMotionEvent mouse; /*!< data for mouse motion events */
	DF_KeyEvent key; /*!< data for key press/release/hold events */
	DF_KeyCharEvent keyChar; /*!< data for key character events */
	DF_DataDropEvent drop; /*!< data dropping events */
	DF_DataDragEvent drag; /*!< data for data dragging events */
	DF_ScaleUpdatedEvent scale; /*!< data for dpi scaling update events */
	DF_MonitorEvent monitor; /*!< data for monitor events */
} DF_Event;

/*!
	@!brief codes for for df_the code is stupid and C++ waitForEvent
	waitMS -> Allows the function to keep checking for events even after there are no more events
			  if waitMS == 0, the loop will not wait for events
			  if waitMS > 0, the loop will wait that many miliseconds after there are no more events until it returns
			  if waitMS == -1 or waitMS == the max size of an unsigned 32-bit int, the loop will not return until it gets another event
*/
typedef DF_ENUM(i32, DF_EventWait) {
	DF_EVENT_NO_WAIT = 0,
	DF_EVENT_WAIT_NEXT = -1
};

/*! @brief generic event callback function type */
typedef void (*df_generic_func)(const DF_Event* e);

/*! brief structure that holds an array to callback data*/
typedef struct DF_Callbacks {
	df_generic_func arr[DF_EVENT_COUNT]; /*!< an array of all the callbacks */
} DF_Callbacks;

typedef DF_ENUM(u8, DF_FullscreenMode) {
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
typedef DF_ENUM(u32, DF_WindowFlags) {
	DF_WINDOW_NO_BORDER = DF_BIT(0), /*!< the window doesn't have a border / frame / decor */
	DF_WINDOW_NO_RESIZE = DF_BIT(1), /*!< the window cannot be resized by the user */
	DF_WINDOW_ALLOW_DND = DF_BIT(2), /*!< the window supports drag and drop */
	DF_WINDOW_HIDE_MOUSE = DF_BIT(3), /*! the window should hide the mouse (can be toggled later on using `df_window_show_mouse`) */
	DF_WINDOW_FULLSCREEN_EXCLUSIVE = DF_BIT(4), /*!< the window is exclusive fullscreen by default */
	DF_WINDOW_TRANSLUCENT = DF_BIT(5), /*!< the window is translucent (only properly works on X11 and MacOS, although it's meant for for windows) */
	DF_WINDOW_TRANSPARENT = DF_WINDOW_TRANSLUCENT,  /*!< the window is translucent (only properly works on X11 and MacOS, although it's meant for for windows) */
	DF_WINDOW_CENTER = DF_BIT(6), /*! center the window on the screen */
	DF_WINDOW_RAW_MOUSE = DF_BIT(7), /*!< use raw mouse mouse on window creation */
	DF_WINDOW_SCALE_TO_MONITOR = DF_BIT(8), /*! scale the window to the screen */
	DF_WINDOW_HIDE = DF_BIT(9), /*! the window is hidden */
	DF_WINDOW_MAXIMIZE = DF_BIT(10), /*!< maximize the window on creation */
	DF_WINDOW_CENTER_CURSOR = DF_BIT(11), /*!< center the cursor to the window on creation */
	DF_WINDOW_FLOATING = DF_BIT(12), /*!< create a floating window */
	DF_WINDOW_FOCUS_ON_SHOW = DF_BIT(13), /*!< focus the window when it's shown */
	DF_WINDOW_MINIMIZE = DF_BIT(14), /*!< focus the window when it's shown */
	DF_WINDOW_FOCUS = DF_BIT(15), /*!< if the window is in focus */
	DF_WINDOW_CAPTURE_MOUSE = DF_BIT(16), /*!< capture the mouse mouse mouse on window creation */
	DF_WINDOW_OPEN_GL = DF_BIT(17), /*!< create an OpenGL context (you can also do this manually with df_window_create_context_open_gl) */
	DF_WINDOW_EGL = DF_BIT(18), /*!< create an EGL context (you can also do this manually with df_window_create_context_egl) */
	DF_WINDOW_FULLSCREEN_BORDERLESS = DF_BIT(19), /*!< the window is borderless fullscreen by default */
	DF_WINDOW_NO_POSITION = DF_BIT(20), /*!< the OS / window manager chooses the initial window position */
	DF_WINDOW_CAPTURE_RAW_MOUSE = DF_WINDOW_CAPTURE_MOUSE | DF_WINDOW_RAW_MOUSE
};

/*! @brief OS window chrome (decorations) — which frame elements the
   window manager should draw. Positive mask: set bits ENABLE the
   element. DF_CHROME_DECOR is every decoration except the taskbar
   button; DF_CHROME_ALL includes it. A window with no decor bits set
   is fully chromeless (what DF_WINDOW_NO_BORDER means). */
typedef DF_ENUM(u32, DF_Chrome) {
	DF_CHROME_FRAME    = DF_BIT(0), /*!< sizing border / thick frame */
	DF_CHROME_CAPTION  = DF_BIT(1), /*!< title bar                  */
	DF_CHROME_MINIMIZE = DF_BIT(2), /*!< minimize button            */
	DF_CHROME_MAXIMIZE = DF_BIT(3), /*!< maximize button            */
	DF_CHROME_CLOSE    = DF_BIT(4), /*!< close button               */
	DF_CHROME_TASKBAR  = DF_BIT(5), /*!< taskbar button             */
	DF_CHROME_DECOR    = DF_CHROME_FRAME | DF_CHROME_CAPTION |
	                      DF_CHROME_MINIMIZE | DF_CHROME_MAXIMIZE |
	                      DF_CHROME_CLOSE,
	DF_CHROME_ALL      = DF_CHROME_DECOR | DF_CHROME_TASKBAR
};

/*! @brief the types of icon to set */
typedef DF_ENUM(u8, DF_Icon) {
	DF_ICON_TASKBAR = DF_BIT(0),
	DF_ICON_WINDOW = DF_BIT(1),
	DF_ICON_BOTH = DF_ICON_TASKBAR | DF_ICON_WINDOW
};

/*! @brief standard mouse icons */
typedef DF_ENUM(u8, DF_MouseIcon) {
	DF_MOUSE_ICON_NORMAL = 0,
	DF_MOUSE_ICON_ARROW,
	DF_MOUSE_ICON_IBEAM,
	DF_MOUSE_ICON_TEXT = DF_MOUSE_ICON_IBEAM,
	DF_MOUSE_ICON_CROSSHAIR,
	DF_MOUSE_ICON_POINTING_HAND,
	DF_MOUSE_ICON_RESIZE_EW,
	DF_MOUSE_ICON_RESIZE_NS,
	DF_MOUSE_ICON_RESIZE_NWSE,
	DF_MOUSE_ICON_RESIZE_NESW,
	DF_MOUSE_ICON_RESIZE_NW,
	DF_MOUSE_ICON_RESIZE_N,
	DF_MOUSE_ICON_RESIZE_NE,
	DF_MOUSE_ICON_RESIZE_E,
	DF_MOUSE_ICON_RESIZE_SE,
	DF_MOUSE_ICON_RESIZE_S,
	DF_MOUSE_ICON_RESIZE_SW,
	DF_MOUSE_ICON_RESIZE_W,
	DF_MOUSE_ICON_RESIZE_ALL,
	DF_MOUSE_ICON_NOT_ALLOWED,
	DF_MOUSE_ICON_WAIT,
	DF_MOUSE_ICON_PROGRESS,
	DF_MOUSE_ICON_ICON_COUNT,
    DF_MOUSE_ICON_ICON_FINAL = 16 /* padding for alignment */
};

/*! @breif flash request type */
typedef DF_ENUM(u8, DF_FlashRequest) {
	DF_FLASH_CANCEL = 0,
	DF_FLASH_BRIEFLY,
	DF_FLASH_UNTIL_FOCUSED
};

/*! @brief the type of debug message */
typedef DF_ENUM(u8, DF_DebugType) {
	DF_DEBUG_ERROR = 0, DF_DEBUG_WARNING, DF_DEBUG_INFO
};

/*! @brief error codes for known failure types */
typedef DF_ENUM(u8, DF_ErrorCode) {
	DF_ERR_NONE = 0, /*!< no error */
	DF_ERR_OUT_OF_MEMORY,
	DF_ERR_OPEN_GL_CONTEXT, DF_ERR_EGL_CONTEXT, /*!< error with the OpenGL context */
	DF_ERR_WAYLAND, DF_ERR_X11,
	DF_ERR_DIRECT_X_CONTEXT,
	DF_ERR_IO_KIT,
	DF_ERR_CLIPBOARD,
	DF_ERR_FAILED_FUNC_LOAD,
	DF_ERR_BUFFER,
	DF_ERR_METAL,
	DF_ERR_OBJC_RUNTIME,
	DF_ERR_PLATFORM,
	DF_ERR_EVENT_QUEUE,
	DF_ERR_NO_INIT,
	DF_INFO_WINDOW, DF_INFO_BUFFER, DF_INFO_GLOBAL, DF_INFO_OPEN_GL,
	DF_WARNING_WAYLAND, DF_WARNING_OPEN_GL
};

/*! @brief data for debug messages */
typedef struct DF_DebugInfo {
	DF_DebugType type; /*!< the type of message */
	DF_ErrorCode code; /*!< the code for the specific type of debug message */
	const char* msg; /*!< string message */
} DF_DebugInfo;

/*! @brief callback function type for debug messags */
typedef void (* df_debug_func)(const DF_DebugInfo* info);

/*! @brief function pointer equivalent of void* */
typedef void (*df_proc)(void);

#if defined(DF_OPENGL) || defined(DF_EGL)

/*! @brief abstract structure for interfacing with the underlying OpenGL API */
typedef struct DF_GlContext DF_GlContext;

/*! @brief abstract structure for interfacing with the underlying EGL API */
typedef struct DF_EglContext DF_EglContext;

/*! values for the releaseBehavior hint */
typedef DF_ENUM(i32, DF_GlReleaseBehavior)   {
	DF_GL_RELEASE_FLUSH = 0, /*!< flush the pipeline will be flushed when the context is release */
	DF_GL_RELEASE_NONE /*!< do nothing on release */
};

/*! values for the profile hint */
typedef DF_ENUM(i32, DF_GlProfile)  {
	DF_GL_CORE = 0, /*!< the core OpenGL version, e.g. just support for that version */
	DF_GL_FORWARD_COMPATIBILITY, /*!< only compatibility for newer versions of OpenGL as well as the requested version */
	DF_GL_COMPATIBILITY, /*!< allow compatibility for older versions of OpenGL as well as the requested version */
	DF_GL_ES, /*!< use OpenGL ES */
	DF_GL_WEB /*!< use WebGL version (otherwise the version is changed to match it's GLES equivalent) */
};

/*! values for the renderer hint */
typedef DF_ENUM(i32, DF_GlRenderer)  {
	DF_GL_ACCELERATED = 0, /*!< hardware accelerated (GPU) */
	DF_GL_SOFTWARE /*!< software rendered (CPU) */
};

/*! OpenGL initalization hints */
typedef struct DF_GlHints {
	i32 stencil;  /*!< set stencil buffer bit size (0 by default) */
	i32 samples; /*!< set number of sample buffers (0 by default) */
	i32 stereo; /*!< hint the context to use stereoscopic frame buffers for 3D (false by default) */
	i32 auxBuffers; /*!< number of aux buffers (0 by default) */
	i32 doubleBuffer; /*!< request double buffering (true by default) */
	i32 red, green, blue, alpha; /*!< set color bit sizes (all 8 by default) */
	i32 depth; /*!< set depth buffer bit size (24 by default) */
	i32 accumRed, accumGreen, accumBlue, accumAlpha; /*!< set accumulated RGBA bit sizes (all 0 by default) */
	DF_Bool sRGB; /*!< request sRGA format (false by default) */
	DF_Bool robustness; /*!< request a "robust" (as in memory-safe) context (false by default). For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/EXT/EXT_robustness.txt */
	DF_Bool debug; /*!< request OpenGL debugging (false by default). */
	DF_Bool noError; /*!< request no OpenGL errors (false by default). This causes OpenGL errors to be undefined behavior. For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_no_error.txt */
	DF_GlReleaseBehavior releaseBehavior; /*!< hint how the OpenGL driver should behave when changing contexts (DF_GL_RELEASE_NONE by default). For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_context_flush_control.txt */
	DF_GlProfile profile; /*!< set OpenGL API profile (DF_GL_CORE by default) */
	i32 major, minor;  /*!< set the OpenGL API profile version (by default DF_GL_MAJOR is 1, DF_GL_MINOR is 0) */
	DF_GlContext* share; /*!< Share this OpenGL context with newly created OpenGL contexts; defaults to NULL. */
	DF_EglContext* shareEGL; /*!< Share this EGL context with newly created OpenGL contexts; defaults to NULL. */
	DF_GlRenderer renderer; /*!< renderer to use e.g. accelerated or software defaults to accelerated */
} DF_GlHints;

#endif /* DF_OPENGL */

/**!
 * @brief Allocates memory using the allocator defined by DF_ALLOC at compile time.
 * @param size The size (in bytes) of the memory block to allocate.
 * @return A pointer to the allocated memory block.
*/
void* df_alloc(size_t size);

/**!
 * @brief Frees memory using the deallocator defined by DF_FREE at compile time.
 * @param ptr A pointer to the memory block to free.
*/
void df_free(void* ptr);

/**!
 * @brief Retrieves the size of the DF_Info structure.
 * @return The size (in bytes) of DF_Info.
*/
size_t df_sizeof_info(void);

/**!
 * @brief Initializes the RGFW library internally.
 * @param className The class name for the application.
 * @param flags The initialization flags.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
*/
i32 df_init(const char* className, DF_InitFlags flags);

/**!
 * @brief Deinitializes the current instance of the RGFW library.
*/
void df_deinit(void);

/**!
 * @brief Initializes RGFW using a user-provided DF_Info structure.
 * @param info A pointer to an DF_Info structure to be used for initialization.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
*/
i32 DF_INIT_PTR(const char* className, DF_InitFlags flags, DF_Info* info);

/**!
 * @brief Deinitializes a specific RGFW instance stored in the provided DF_Info pointer.
 * @param info A pointer to the DF_Info structure representing the instance to deinitialize.
*/
void df_deinit_ptr(DF_Info* info);

/**!
 * @brief Sets the global DF_Info structure pointer.
 * @param info A pointer to the DF_Info structure to set.
*/
void df_set_info(DF_Info* info);

/**!
 * @brief Retrieves the global DF_Info structure pointer.
 * @return A pointer to the current DF_Info structure.
*/
DF_Info* df_get_info(void);


/**!
 * @brief Returns the size (in bytes) of the DF_Window structure.
 * @return The size of the DF_Window structure.
*/
size_t df_sizeof_window(void);

/**!
 * @brief Returns the size (in bytes) of the DF_WindowSrc structure.
 * @return The size of the DF_WindowSrc structure.
*/
size_t df_sizeof_window_src(void);

/**!
 * @brief Checks if Wayland is currently being used.
 * @return DF_TRUE if using Wayland, DF_FALSE otherwise.
*/
DF_Bool df_using_wayland(void);

/**!
 * @brief Retrieves the current Cocoa layer (macOS only).
 * @return A pointer to the Cocoa layer, or NULL if the platform is not in use.
*/
void* df_get_layer_osx(void);

/**!
 * @brief Retrieves the current X11 display connection.
 * @return A pointer to the X11 display, or NULL if the platform is not in use.
*/
void* df_get_display_x11(void);

/**!
 * @brief Retrieves the current Wayland display connection.
 * @return A pointer to the Wayland display (`struct wl_display*`), or NULL if the platform is not in use.
*/
struct wl_display* df_get_display_wayland(void);

/**!
 * @brief (macOS only) Changes the current working directory to the application’s resource folder.
*/
void df_move_to_mac_os_resource_dir(void);

/*! copy image to another image, respecting each image's format */
void df_copy_image_data(u8* dest_data, i32 w, i32 h, DF_Format dest_format, u8* src_data, DF_Format src_format, df_convert_image_data_func func);

/**!
 * @brief Returns the size (in bytes) of the DF_NativeImage structure.
 * @return The size of the DF_NativeImage structure.
*/
size_t df_sizeof_native_image(void);

/**!
 * @brief Returns the size (in bytes) of the DF_Surface structure.
 * @return The size of the DF_Surface structure.
*/
size_t df_sizeof_surface(void);

/**!
 * @brief Returns the native format type for the system
 * @return the native format type for the system as a DF_Format enum value
*/
DF_Format df_native_format(void);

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
 * df_window_create_surface and df_window_create_surface_ptr exist only for X11 to address this issues
 * Of course, you can also manually set the root window with df_set_root_window
*/
DF_Surface* df_create_surface(u8* data, i32 w, i32 h, DF_Format format);

/**!
 * @brief Creates a surface using a pre-allocated DF_Surface structure.
 * @param data A pointer to the pixel data buffer.
 * @param w The width of the surface in pixels.
 * @param h The height of the surface in pixels.
 * @param format The pixel format of the data.
 * @param surface A pointer to a pre-allocated DF_Surface structure.
 * @return DF_TRUE if successful, DF_FALSE otherwise.
*/
DF_Bool df_create_surface_ptr(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface);

/**!
 * @brief Retrieves the native image associated with a surface.
 * @param surface A pointer to the DF_Surface.
 * @return A pointer to the native DF_NativeImage associated with the surface.
*/
DF_NativeImage* df_surface_get_native_image(DF_Surface* surface);

/**!
 * @brief Frees the surface pointer and any buffers used for software rendering.
 * @param surface A pointer to the DF_Surface to free.
*/
void df_surface_free(DF_Surface* surface);

/**!
 * @brief Frees only the internal buffers used for software rendering, leaving the surface struct intact.
 * @param surface A pointer to the DF_Surface whose buffers should be freed.
*/
void df_surface_free_ptr(DF_Surface* surface);


/**!
 * @brief create a mouse icon from bitmap data (similar to df_window_set_icon).
 * @param data A pointer to the bitmap pixel data.
 * @param w The width of the mouse icon in pixels.
 * @param h The height of the mouse icon in pixels.
 * @param format The pixel format of the data.
 * @return A pointer to the newly loaded df_mouse structure.
 *
 * @note The icon is not resized by default.
*/
df_mouse* df_create_mouse(u8* data, i32 w, i32 h, DF_Format format);

/**!
 * @brief create a standard mouse icon
 * @param mouse The standard cursor type (see DF_MouseIcon enum).
 * @return A pointer to the newly loaded df_mouse structure.
*/
df_mouse* df_create_mouse_standard(DF_MouseIcon mouse);

/**!
 * @brief Frees the data associated with an df_mouse structure.
 * @param mouse A pointer to the df_mouse to free.
*/
void df_free_mouse(df_mouse* mouse);

/**!
 * @brief Get an allocated array of the supported modes of a monitor
 * @param monitor the source monitor object
 * @param count [OUTPUT] the count of the array
 * @return the allocated array of supported modes
*/
DF_MonitorMode* df_monitor_get_modes(DF_Monitor* monitor, size_t* count);

/**!
 * @brief Free RGFW allocated modes array
 * @param monitor the source monitor object
 * @param modes a pointer to an allocated array of modes
*/
void df_free_modes(DF_MonitorMode* modes);

/**!
 * @brief Get the supported modes of a monitor using a pre-allocated array
 * @param monitor the source monitor object
 * @param modes [OUTPUT] a pointer to an allocated array of modes
 * @return the number of (possible) modes, if [modes == NULL] the possible nodes *may* be less than the actual modes
*/
size_t df_monitor_get_modes_ptr(DF_Monitor* monitor, DF_MonitorMode** modes);

/**!
 * @brief find the closest monitor mode based on the give mode with size being the highest priority, format being the second and refreshrate being the third.
 * @param monitor the source monitor object
 * @param mode user filled mode to use for comparison
 * @param modes [OUTPUT] a pointer to be filled with the output closest monitor
 * @return returns true if a suitable monitor was found and false if no suitable monitor was found at all
*/

DF_Bool df_monitor_find_closest_mode(DF_Monitor* monitor, DF_MonitorMode* mode, DF_MonitorMode* closest);

/**!
 * @brief Get the allocated gamma ramp
 * @param monitor the source monitor object
*/
DF_GammaRamp* df_monitor_get_gamma_ramp(DF_Monitor* monitor);

/**!
 * @brief Free the gamma ramp allocated by RGFW
 * @param allocated gamma ramp
*/
void df_free_gamma_ramp(DF_GammaRamp* ramp);

/**!
 * @brief Get the monitor's gamma ramp using a pre-allocated struct with allocated data
 * @param monitor the source monitor object
 * @param ramp [OUTPUT] a pointer to an allocated gamma ramp (can be NULL to just get the count)
 * @return the count of the gamma ramp
*/
size_t df_monitor_get_gamma_ramp_ptr(DF_Monitor* monitor, DF_GammaRamp* ramp);

/**!
 * @brief Set the monitor's gamma ramp using a pre-allocated struct with allocated data
 * @param monitor the source monitor object
 * @param ramp a pointer to an allocated gamma ramp
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_set_gamma_ramp(DF_Monitor* monitor, DF_GammaRamp* ramp);

/**!
 * @brief Create and set the monitor's gamma ramp with a base gamma exponent
 * @param monitor the source monitor object
 * @param the gamma exponent
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_set_gamma(DF_Monitor* monitor, float gamma);

/**!
 * @brief Create and set the monitor's gamma ramp with a base gamma exponent using a pre-allocated array
 * @param monitor the source monitor object
 * @param gamma the gamma exponent
 * @param pre-allocated gammaramp channel
 * @param count the length of the allocated channel array
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_set_gamma_ptr(DF_Monitor* monitor, float gamma, u16* ptr, size_t count);

/**!
 * @brief Get the workarea of a monitor, meaning the parts not occupied by OS graphics (i.e. the taskbar)
 * @param monitor the source monitor object
 * @param x [OUTPUT] the x pos of the workarea
 * @param y [OUTPUT] the y pos of the workarea
 * @param w [OUTPUT] the width of the workarea
 * @param h [OUTPUT] the height of the workarea
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_get_workarea(DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height);

/**!
 * @brief Get the position of a monitor (the same as monitor.x / monitor.y)
 * @param x [OUTPUT] the x position of the monitor
 * @param y [OUTPUT] the y position of the monitor
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_get_position(DF_Monitor* monitor, i32* x, i32* y);

/**!
 * @brief Get the name of a monitor (the same as monitor.name)
 * @return the cstring of the monitor's name
*/
const char* df_monitor_get_name(DF_Monitor* monitor);

/**!
 * @brief Get the scale of a monitor (the same as monitor.scaleX / monitor.scaleY)
 * @param monitor the source monitor object
 * @param x [OUTPUT] the x scale of the monitor
 * @param y [OUTPUT] the y scale of the monitor
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_get_scale(DF_Monitor* monitor, float* x, float* y);

/**!
 * @brief Get the physical size of a monitor (the same as monitor.physW / monitor.physH)
 * @param monitor the source monitor object
 * @param w [OUTPUT] the physical width of the monitor
 * @param h [OUTPUT] the physical height of the monitor
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_get_physical_size(DF_Monitor* monitor, float* w, float* h);

/**!
 * @brief Set the user pointer of a monitor (the same as monitor.userPtr = userPtr)
 * @param monitor the source monitor object
 * @param userPtr the new user pointer for the monitor
*/
void df_monitor_set_user_ptr(DF_Monitor* monitor, void* userPtr);

/**!
 * @brief Get the user pointer of a monitor (the same as monitor.userPtr)
 * @param monitor the source monitor object
 * @return the user pointer of the monitor
*/
void* df_monitor_get_user_ptr(DF_Monitor* monitor);

/**!
 * @brief Get the mode of a monitor (the same as monitor.mode)
 * @param monitor the source monitor object
 * @param mode [OUTPUT] current mode the monitor
 * @return a bool if the function was successful
*/
DF_Bool df_monitor_get_mode(DF_Monitor* monitor, DF_MonitorMode* mode);

/**!
 * @brief Poll and check for monitor updates (this is called internally on monitor update events and df_init)
*/
void df_poll_monitors(void);

/**!
 * @brief free all leftlover monitor data (this is called internally df_deinit)
*/
void df_free_monitors(void);

/**!
 * @brief Allocates and returns an array of all available monitors.
 * @param len [OUTPUT] A pointer to store the number of monitors found.
 * @return An allocated array of pointers to DF_Monitor structures that must be freed.
*/
DF_Monitor** df_get_monitors(size_t* len);

/**!
 * @brief fills a pre-allocated array with available monitors.
 * @param maximum number of monitors that the passed [monitors] buffer supports, can be zero to get the length alone
 * @param pre-allocated buffer of monitors, can be NULL to get the length alone
 * @param len [OUTPUT] A pointer to store the number of monitors found, if max is not zero and monitors is not NULL, length will be set to max.
 * @return An array of pointers to DF_Monitor structures or NULL if the function failed.
*/
DF_Bool df_get_monitors_ptr(size_t max, DF_Monitor** monitors, size_t* len);

/**!
 * @brief Retrieves the primary monitor.
 * @return A pointer to the DF_Monitor structure representing the primary monitor.
*/
DF_Monitor* df_get_primary_monitor(void);

/**!
 * @brief Requests the display mode for a monitor (based on what attributes are directly requested).
 * @param mon The monitor to apply the mode change to.
 * @param mode The desired DF_MonitorMode.
 * @param request The DF_ModeRequest describing how to handle the mode change.
 * @return DF_TRUE if the mode was successfully applied, otherwise DF_FALSE.
*/
DF_Bool df_monitor_request_mode(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request);

/**!
 * @brief Sets a specific display mode for a monitor directly.
 * @param mon The monitor to apply the mode change to.
 * @param mode The desired DF_MonitorMode.
 * @param request The DF_ModeRequest describing how to handle the mode change.
 * @return DF_TRUE if the mode was successfully applied, otherwise DF_FALSE.
*/
DF_Bool df_monitor_set_mode(DF_Monitor* mon, DF_MonitorMode* mode);

/**!
 * @brief Compares two monitor modes to check if they are equivalent.
 * @param mon The first monitor mode.
 * @param mon2 The second monitor mode.
 * @param request The DF_ModeRequest that defines the comparison parameters.
 * @return DF_TRUE if both modes are equivalent, otherwise DF_FALSE.
*/
DF_Bool df_monitor_mode_compare(DF_MonitorMode* mon, DF_MonitorMode* mon2, DF_ModeRequest request);

/**!
 * @brief Scales a monitor’s mode to match a window’s size.
 * @param mon The monitor to be scaled.
 * @param win The window whose size should be used as a reference.
 * @return DF_TRUE if the scaling was successful, otherwise DF_FALSE.
*/
DF_Bool df_monitor_scale_to_window(DF_Monitor* mon, struct DF_Window* win);

 /**!
 * @brief set (enable or disable) raw mouse mode globally
 * @param the boolean state of raw mouse mode
 *
*/
void df_set_raw_mouse_mode(DF_Bool state);

/**!
 * @brief toggles building the drag-and-drop (DND) linked list
 * @param allow DF_TRUE to allow DND building, DF_FALSE to disable
 * @note this is for state checking, the list is created by default if you are using the event queue
*/
void df_set_build_dnd(DF_Bool allow);

/**!
* @brief sleep until RGFW gets an event or the timer ends (defined by OS)
* @param waitMS how long to wait for the next event (in miliseconds)
*/
void df_wait_for_event(i32 waitMS);

/**!
* @brief Set if events should be queued or not (enabled by default if the event queue is checked)
* @param queue boolean value if RGFW should queue events or not
*/
void df_set_queue_events(DF_Bool queue);

/**!
 * @brief Sets the callback function for the event.
 * @param the event type for the callback
 * @param func The function to be called when the event is triggered.
 * @return The previously set callback function, if any.
*/
df_generic_func df_set_event_callback(DF_EventType type, df_generic_func func);

/**!
 * @brief Sets the callback function for two continuous events.
 * @param func The function to be called when the event is triggered.
 * @param [OUTPUT] The previously set callback function for the first event, if any.
 * @param [OUTPUT] The previously set callback function for the second event, if any.
*/
void df_set_dual_event_callback(DF_EventType type, df_generic_func func, df_generic_func* first, df_generic_func* second);

/**!
 * @brief Sets the callback function for all events.
 * @param func The function to be called when the event is triggered.
 * @param [OUTPUT] a structure that holds an array of all the event callbacks
*/
void df_set_all_event_callbacks(df_generic_func func, DF_Callbacks* callbacks);

/**!
* @brief check all the events until there are none left and updates window structure attributes
*/
void df_poll_events(void);

/**!
* @brief check all the events until there are none left and updates window structure attributes
* queues events if the queue is checked and/or requested
*/
void df_stop_check_events(void);

/**!
 * @brief polls and pops the next event
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return DF_TRUE if an event was found, DF_FALSE otherwise
 *
 * NOTE: Using this function without a loop may cause event lag.
 * For multi-threaded systems, use df_poll_events combined with df_check_queued_event.
 *
 * Example:
 * DF_Event event;
 * while (df_check_event(win, &event)) {
 *     // handle event
 * }
*/
DF_Bool df_check_event(DF_Event* event);

/**!
 * @brief pops the first queued event
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return DF_TRUE if an event was found, DF_FALSE otherwise
*/
DF_Bool df_check_queued_event(DF_Event* event);

/** * @defgroup Input
* @{ */

/**!
 * @brief returns true if the key is pressed during the current frame
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is pressed or not
*/
DF_Bool df_is_key_pressed(DF_Key key);

/**!
 * @brief returns true if the key was released during the current frame
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is released or not
*/
DF_Bool df_is_key_released(DF_Key key);

/**!
 * @brief returns true if the key is down
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is down or not
*/
DF_Bool df_is_key_down(DF_Key key);

/**!
 * @brief returns true if the mouse button is pressed during the current frame
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is pressed or not
*/
DF_Bool df_is_mouse_pressed(DF_MouseButton button);

/**!
 * @brief returns true if the mouse button is released during the current frame
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is released or not
*/
DF_Bool df_is_mouse_released(DF_MouseButton button);

/**!
 * @brief returns true if the mouse button is down
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is down or not
*/
DF_Bool df_is_mouse_down(DF_MouseButton button);

/**!
 * @brief outputs the current x, y position of the mouse
 * @param X [OUTPUT] a pointer for the output X value
 * @param Y [OUTPUT] a pointer for the output Y value
*/
void df_get_mouse_scroll(float* x, float* y);

/**!
 * @brief outputs the current x, y movement vector of the mouse
 * @param X [OUTPUT] a pointer for the output X vector value
 * @param Y [OUTPUT] a pointer for the output Y vector value
*/
void df_get_mouse_vector(float* x, float* y);
/** @} */

/**!
 * @brief creates a new window
 * @param name the requested title of the window
 * @param x the requested x position of the window
 * @param y the requested y position of the window
 * @param w the requested width of the window
 * @param h the requested height of the window
 * @param flags extra arguments ((u32)0 means no flags used)
 * @return A pointer to the newly created window structure
 *
 * NOTE: (windows) if the executable has an icon resource named DF_ICON, it will be set as the initial icon for the window
*/
DF_Window* df_window_create(const char* name, i32 x, i32 y, i32 w, i32 h, DF_WindowFlags flags);

/**!
 * @brief creates a new window using a pre-allocated window structure
 * @param name the requested title of the window
 * @param x the requested x position of the window
 * @param y the requested y position of the window
 * @param w the requested width of the window
 * @param h the requested height of the window
 * @param flags extra arguments ((u32)0 means no flags used)
 * @param win a pointer the pre-allocated window structure
 * @return A pointer to the newly created window structure
*/
DF_Window* df_create_window_ptr(const char* name, i32 x, i32 y, i32 w, i32 h, DF_WindowFlags flags, DF_Window* win);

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
 * df_window_create_surface and df_window_create_surface_ptr exist only for X11 to address this issues
 * Of course, you can also manually set the root window with df_set_root_window
 */
DF_Surface* df_window_create_surface(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format);

/**!
 * @brief creates a new surface structure using a pre-allocated surface structure
 * @param win the source window of the surface
 * @param data a pointer to the raw data of the structure (you allocate this)
 * @param w the width the data
 * @param h the height of the data
 * @param a pointer to the pre-allocated surface structure
 * @return a bool if the creation was successful or not
*/
DF_Bool df_window_create_surface_ptr(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface);

/**!
 * @brief set the function/callback used for converting surface data between formats
 * @param surface a pointer to the surface
 * @param a function pointer for the function to use [if NULL the default function is used]
*/
void df_surface_set_convert_func(DF_Surface* surface, df_convert_image_data_func func);

/**!
 * @brief blits a surface stucture to the window
 * @param win a pointer the window to blit to
 * @param surface a pointer to the surface
*/
void df_window_blit_surface(DF_Window* win, DF_Surface* surface);

/**!
 * @brief gets the position of the window | with DF_Window.x and window.y
 * @param x [OUTPUT] the x position of the window
 * @param y [OUTPUT] the y position of the window
 * @return a bool if the function was successful
*/
DF_Bool df_window_get_position(DF_Window* win, i32* x, i32* y); /*!<  */

/**!
 * @brief gets the size of the window | with DF_Window.w and window.h
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
DF_Bool df_window_get_size(DF_Window* win, i32* w, i32* h);

/**!
 * @brief gets the size of the window in exact pixels
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
DF_Bool df_window_get_size_in_pixels(DF_Window* win, i32* w, i32* h);

/**!
 * @brief gets the flags of the window | returns DF_Window._flags
 * @param win a pointer to the window
 * @return the window flags
*/
u32 df_window_get_flags(DF_Window* win);

/**!
 * @brief returns the exit key assigned to the window
 * @param win a pointer to the target window
 * @return The key code assigned as the exit key
*/
DF_Key df_window_get_exit_key(DF_Window* win);

/**!
 * @brief sets the exit key for the window
 * @param win a pointer to the target window
 * @param key the key code to assign as the exit key
*/
void df_window_set_exit_key(DF_Window* win, DF_Key key);

/**!
 * @brief sets the types of events you want the window to receive
 * @param win a pointer to the target window
 * @param events the event flags to enable (use df_all_event_flags for all)
*/
void df_window_set_enabled_events(DF_Window* win, DF_EventFlag events);

/**!
 * @brief gets the currently enabled events for the window
 * @param win a pointer to the target window
 * @return The enabled event flags for the window
*/
DF_EventFlag df_window_get_enabled_events(DF_Window* win);

/**!
 * @brief enables all events and disables selected ones
 * @param win a pointer to the target window
 * @param events the event flags to disable
*/
void df_window_set_disabled_events(DF_Window* win, DF_EventFlag events);

/**!
 * @brief directly enables or disables a specific event or group of events
 * @param win a pointer to the target window
 * @param event the event flag or group of flags to modify
 * @param state DF_TRUE to enable, DF_FALSE to disable
*/
void df_window_set_event_state(DF_Window* win, DF_EventFlag event, DF_Bool state);

/**!
 * @brief gets the user pointer associated with the window
 * @param win a pointer to the target window
 * @return The user-defined pointer stored in the window
*/
void* df_window_get_user_ptr(DF_Window* win);

/**!
 * @brief sets a user pointer for the window
 * @param win a pointer to the target window
 * @param ptr a pointer to associate with the window
*/
void df_window_set_user_ptr(DF_Window* win, void* ptr);

/**!
 * @brief retrieves the platform-specific window source pointer
 * @param win a pointer to the target window
 * @return A pointer to the internal DF_WindowSrc structure
*/
DF_WindowSrc* df_window_get_src(DF_Window* win);

/**!
 * @brief sets the macOS layer object associated with the window
 * @param win a pointer to the target window
 * @param layer a pointer to the macOS layer object
 * @note Only available on macOS platforms
*/
void df_window_set_layer_osx(DF_Window* win, void* layer);

/**!
 * @brief retrieves the macOS view object associated with the window
 * @param win a pointer to the target window
 * @return A pointer to the macOS view object, or NULL if not on macOS
*/
void* df_window_get_view_osx(DF_Window* win);

/**!
 * @brief retrieves the macOS window object
 * @param win a pointer to the target window
 * @return A pointer to the macOS window object, or NULL if not on macOS
*/
void* df_window_get_window_osx(DF_Window* win);

/**!
 * @brief retrieves the HWND handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Windows HWND handle, or NULL if not on Windows
*/
void* df_window_get_hwnd(DF_Window* win);

/**!
 * @brief retrieves the HDC handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Windows HDC handle, or NULL if not on Windows
*/
void* df_window_get_hdc(DF_Window* win);

/**!
 * @brief retrieves the X11 Window handle for the window
 * @param win a pointer to the target window
 * @return The X11 Window handle, or 0 if not on X11
*/
u64 df_window_get_window_x11(DF_Window* win);

/**!
 * @brief retrieves the Wayland surface handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Wayland wl_surface, or NULL if not on Wayland
*/
struct wl_surface* df_window_get_window_wayland(DF_Window* win);

/** * @defgroup Window_management
* @{ */

/*! set the window flags (will undo flags if they don't match the old ones) */
void df_window_set_flags(DF_Window* win, DF_WindowFlags);

/**!
 * @brief polls and pops the next event with the matching target window in event queue, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return DF_TRUE if an event was found, DF_FALSE otherwise
 *
 * NOTE: Using this function without a loop may cause event lag.
 * For multi-threaded systems, use df_poll_events combined with df_window_check_queued_event.
 *
 * Example:
 * DF_Event event;
 * while (df_window_check_event(win, &event)) {
 *     // handle event
 * }
*/
DF_Bool df_window_check_event(DF_Window* win, DF_Event* event);

/**!
 * @brief pops the first queued event with the matching target window, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return DF_TRUE if an event was found, DF_FALSE otherwise
*/
DF_Bool df_window_check_queued_event(DF_Window* win, DF_Event* event);

/**!
 * @brief checks if a key was pressed while the window is in focus
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return DF_TRUE if the key was pressed, DF_FALSE otherwise
*/
DF_Bool df_window_is_key_pressed(DF_Window* win, DF_Key key);

/**!
 * @brief checks if a key is currently being held down
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return DF_TRUE if the key is held down, DF_FALSE otherwise
*/
DF_Bool df_window_is_key_down(DF_Window* win, DF_Key key);

/**!
 * @brief checks if a key was released
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return DF_TRUE if the key was released, DF_FALSE otherwise
*/
DF_Bool df_window_is_key_released(DF_Window* win, DF_Key key);

/**!
 * @brief checks if a mouse button was pressed
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return DF_TRUE if the mouse button was pressed, DF_FALSE otherwise
*/
DF_Bool df_window_is_mouse_pressed(DF_Window* win, DF_MouseButton button);

/**!
 * @brief checks if a mouse button is currently held down
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return DF_TRUE if the mouse button is down, DF_FALSE otherwise
*/
DF_Bool df_window_is_mouse_down(DF_Window* win, DF_MouseButton button);

/**!
 * @brief checks if a mouse button was released
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return DF_TRUE if the mouse button was released, DF_FALSE otherwise
*/
DF_Bool df_window_is_mouse_released(DF_Window* win, DF_MouseButton button);

/**!
 * @brief checks if the mouse left the window (true only for the first frame)
 * @param win a pointer to the target window
 * @return DF_TRUE if the mouse left, DF_FALSE otherwise
*/
DF_Bool df_window_did_mouse_leave(DF_Window* win);

/**!
 * @brief checks if the mouse entered the window (true only for the first frame)
 * @param win a pointer to the target window
 * @return DF_TRUE if the mouse entered, DF_FALSE otherwise
*/
DF_Bool df_window_did_mouse_enter(DF_Window* win);

/**!
 * @brief checks if the mouse is currently inside the window bounds
 * @param win a pointer to the target window
 * @return DF_TRUE if the mouse is inside, DF_FALSE otherwise
*/
DF_Bool df_window_is_mouse_inside(DF_Window* win);

/**!
 * @brief checks if there is data being dragged into or within the window
 * @param win a pointer to the target window
 * @return DF_TRUE if data is being dragged, DF_FALSE otherwise
*/
DF_Bool df_window_is_data_dragging(DF_Window* win);

/**!
 * @brief gets the position of a data drag
 * @param win a pointer to the target window
 * @param x [OUTPUT] pointer to store the x position
 * @param y [OUTPUT] pointer to store the y position
 * @return DF_TRUE if there is an active drag, DF_FALSE otherwise
*/
DF_Bool df_window_get_data_drag(DF_Window* win, i32* x, i32* y);

/**!
 * @brief checks if a data drop occurred in the window (first frame only)
 * @param win a pointer to the target window
 * @return DF_TRUE if data was dropped, DF_FALSE otherwise
*/
DF_Bool df_window_did_data_drop(DF_Window* win);

/**!
 * @brief retrieves data from a data drop (drag and drop)
 * @param win a pointer to the target window
 * @return a valid pointer to the root drag node if a data drop occurred, NULL otherwise
*/
DF_DataDropNode* df_window_get_data_drop(DF_Window* win);

/**!
 * @brief closes the window and frees its associated structure
 * @param win a pointer to the target window
*/
void df_window_close(DF_Window* win);

/**!
 * @brief closes the window without freeing its structure
 * @param win a pointer to the target window
*/
void df_window_close_ptr(DF_Window* win);

/**!
 * @brief fetches the size of the window through the OS (and updates the internal values)
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
DF_Bool df_window_fetch_size(DF_Window* win, i32* w, i32* h);

/**!
 * @brief moves the window to a new position on the screen
 * @param win a pointer to the target window
 * @param x the new x position
 * @param y the new y position
*/
void df_window_move(DF_Window* win, i32 x, i32 y);

/**!
 * @brief moves the window to a specific monitor
 * @param win a pointer to the target window
 * @param m the target monitor
*/
void df_window_move_to_monitor(DF_Window* win, DF_Monitor* m);

/**!
 * @brief resizes the window to the given dimensions
 * @param win a pointer to the target window
 * @param w the new width
 * @param h the new height
*/
void df_window_resize(DF_Window* win, i32 w, i32 h);

/**!
 * @brief sets the aspect ratio of the window
 * @param win a pointer to the target window
 * @param w the width ratio
 * @param h the height ratio
*/
void df_window_set_aspect_ratio(DF_Window* win, i32 w, i32 h);

/**!
 * @brief sets the minimum size of the window
 * @param win a pointer to the target window
 * @param w the minimum width
 * @param h the minimum height
*/
void df_window_set_min_size(DF_Window* win, i32 w, i32 h);

/**!
 * @brief sets the maximum size of the window
 * @param win a pointer to the target window
 * @param w the maximum width
 * @param h the maximum height
*/
void df_window_set_max_size(DF_Window* win, i32 w, i32 h);

/**!
 * @brief sets focus to the window
 * @param win a pointer to the target window
*/
void df_window_focus(DF_Window* win);

/**!
 * @brief checks if the window is currently in focus
 * @param win a pointer to the target window
 * @return DF_TRUE if the window is in focus, DF_FALSE otherwise
*/
DF_Bool df_window_is_in_focus(DF_Window* win);

/**!
 * @brief raises the window to the top of the stack
 * @param win a pointer to the target window
*/
void df_window_raise(DF_Window* win);

/**!
 * @brief maximizes the window
 * @param win a pointer to the target window
*/
void df_window_maximize(DF_Window* win);

/**!
 * @brief toggles fullscreen mode for the window
 * @param win a pointer to the target window
 * @param fullscreen the fullscreen mode to use DF_FULLSCREEN_NONE, DF_FULLSCREEN_BORDERLESS, DF_FULLSCREEN_EXCLUSIVE
*/
void df_window_set_fullscreen(DF_Window* win, DF_FullscreenMode mode);

/**!
 * @brief centers the window on the screen
 * @param win a pointer to the target window
*/
void df_window_center(DF_Window* win);

/**!
 * @brief minimizes the window
 * @param win a pointer to the target window
*/
void df_window_minimize(DF_Window* win);

/**!
 * @brief restores the window from minimized state
 * @param win a pointer to the target window
*/
void df_window_restore(DF_Window* win);

/**!
 * @brief makes the window a floating window
 * @param win a pointer to the target window
 * @param floating DF_TRUE to float, DF_FALSE to disable
*/
void df_window_set_floating(DF_Window* win, DF_Bool floating);

/**!
 * @brief sets the opacity level of the window
 * @param win a pointer to the target window
 * @param opacity the opacity level (0–255)
*/
void df_window_set_opacity(DF_Window* win, u8 opacity);

/**!
 * @brief toggles window borders / frame / decor
 * @param win a pointer to the target window
 * @param border DF_TRUE for bordered, DF_FALSE for borderless
*/
void df_window_set_border(DF_Window* win, DF_Bool border);

/**! @brief sets which OS chrome elements (frame, caption, min/max/close
   buttons, taskbar button) the window manager should draw. The mask is
   a combination of DF_Chrome* bits; pass the full desired state.
   Platform support varies: Win32 and macOS honor every bit, X11 honors
   the function bits best-effort, Wayland only supports all-or-nothing
   decorations. */
void df_window_set_chrome(DF_Window* win, DF_Chrome mask);

/**! @brief returns the current OS chrome mask (see df_window_set_chrome) */
DF_Chrome df_window_get_chrome(DF_Window* win);

/**! @brief reapplies the window's chrome mask to the OS window.
   Called internally by df_window_set_chrome; platform implementations
   recompute all decoration state from win->internal.chrome. */
void df_window_update_chrome(DF_Window* win);

/**!
 * @brief checks if the window is borderless (has a border, frame or decor)
 * @param win a pointer to the target window
 * @return DF_TRUE if borderless, DF_FALSE otherwise
*/
DF_Bool df_window_borderless(DF_Window* win);

/**!
 * @brief toggles drag-and-drop (DND) support for the window
 * @param win a pointer to the target window
 * @param allow DF_TRUE to allow DND, DF_FALSE to disable
 * @note DF_WINDOW_ALLOW_DND must still be passed when creating the window
*/
void df_window_set_dnd(DF_Window* win, DF_Bool allow);

/**!
 * @brief checks if drag-and-drop (DND) is allowed
 * @param win a pointer to the target window
 * @return DF_TRUE if DND is enabled, DF_FALSE otherwise
*/
DF_Bool df_window_allows_dnd(DF_Window* win);

#ifndef DF_NO_PASSTHROUGH
/**!
 * @brief toggles mouse passthrough for the window
 * @param win a pointer to the target window
 * @param passthrough DF_TRUE to enable passthrough, DF_FALSE to disable
*/
void df_window_set_mouse_passthrough(DF_Window* win, DF_Bool passthrough);
#endif

/**!
 * @brief renames the window
 * @param win a pointer to the target window
 * @param name the new title string for the window
*/
void df_window_set_name(DF_Window* win, const char* name);

/**!
 * @brief sets the icon for the window and taskbar
 * @param win a pointer to the target window
 * @param data the image data
 * @param w the width of the icon
 * @param h the height of the icon
 * @param format the image format
 * @return DF_TRUE if successful, DF_FALSE otherwise
 *
 * NOTE: The image may be resized by default.
*/
DF_Bool df_window_set_icon(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format);

/**!
 * @brief sets the icon for the window and/or taskbar
 * @param win a pointer to the target window
 * @param data the image data
 * @param w the width of the icon
 * @param h the height of the icon
 * @param format the image format
 * @param type the target icon type (taskbar, window, or both)
 * @return DF_TRUE if successful, DF_FALSE otherwise
*/
DF_Bool df_window_set_icon_ex(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Icon type);

/**!
 * @brief sets the mouse icon for the window using a loaded mouse icon
 * @param win a pointer to the target window
 * @param mouse a pointer to the df_mouse struct containing the icon
*/
DF_Bool df_window_set_mouse(DF_Window* win, df_mouse* mouse);

/**!
 * @brief Sets the mouse to a preloaded [by RGFW] standard system cursor.
 * @param win The target window.
 * @param mouse The standardmouse icon (see DF_MouseIcon enum).
 * @return True if the standard cursor was successfully applied.
*/
DF_Bool df_window_set_mouse_standard(DF_Window* win, DF_MouseIcon icon);

/**!
 * @brief Sets the mouse to the default cursor icon.
 * @param win The target window.
 * @return True if the default cursor was successfully set.
*/
DF_Bool df_window_set_mouse_default(DF_Window* win);

/**!
 * @brief set (enable or disable) raw mouse mode only for the select window
 * @param win The target window.
 * @param the boolean state of raw mouse mode
 *
*/
void df_window_set_raw_mouse_mode(DF_Window* win, DF_Bool state);

/**!
 * @brief lock/unlock the cursor.
 * @param win The target window.
 * @param the boolean state of the mouse's capture state
 *
*/
void df_window_capture_mouse(DF_Window* win, DF_Bool state);

/**!
 * @brief lock/unlock the cursor and enable raw mpuise mode.
 * @param win The target window.
 * @param the boolean state of raw mouse mode
 *
*/
void df_window_capture_raw_mouse(DF_Window* win, DF_Bool state);

/**!
 * @brief Returns true if the mouse is using raw mouse mode
 * @param win The target window.
 * @return True if the mouse is using raw mouse input mode.
*/
DF_Bool df_window_is_raw_mouse_mode(DF_Window* win);


/**!
 * @brief Returns true if the mouse is captured
 * @param win The target window.
 * @return True if the mouse is being captured.
*/
DF_Bool df_window_is_captured(DF_Window* win);

/**!
 * @brief Hides the window from view.
 * @param win The target window.
*/
void df_window_hide(DF_Window* win);

/**!
 * @brief Shows the window if it was hidden.
 * @param win The target window.
*/
void df_window_show(DF_Window* win);

/**!
 * @breif request a window flash to get attention from the user
 * @param win the target window
 * @param request the flash operation requested
*/
void df_window_flash(DF_Window* win, DF_FlashRequest request);

/**!
 * @brief Sets whether the window should close.
 * @param win The target window.
 * @param shouldClose True to signal the window should close, false to keep it open.
 *
 * This can override or trigger the `df_window_should_close` state by modifying window flags.
*/
void df_window_set_should_close(DF_Window* win, DF_Bool shouldClose);

/**!
 * @brief Retrieves the current global mouse position.
 * @param x [OUTPUT] Pointer to store the X position of the mouse on the screen.
 * @param y [OUTPUT] Pointer to store the Y position of the mouse on the screen.
 * @return True if the position was successfully retrieved.
*/
DF_Bool df_get_global_mouse(i32* x, i32* y);

/**!
 * @brief Retrieves the mouse position relative to the window.
 * @param win The target window.
 * @param x [OUTPUT] Pointer to store the X position within the window.
 * @param y [OUTPUT] Pointer to store the Y position within the window.
 * @return True if the position was successfully retrieved.
*/
DF_Bool df_window_get_mouse(DF_Window* win, i32* x, i32* y);

/**!
 * @brief Shows or hides the mouse cursor for the window.
 * @param win The target window.
 * @param show True to show the mouse, false to hide it.
*/
void df_window_show_mouse(DF_Window* win, DF_Bool show);

/**!
 * @brief Checks if the mouse is currently hidden in the window.
 * @param win The target window.
 * @return True if the mouse is hidden.
*/
DF_Bool df_window_is_mouse_hidden(DF_Window* win);

/**!
 * @brief Moves the mouse to the specified position within the window.
 * @param win The target window.
 * @param x The new X position.
 * @param y The new Y position.
*/
void df_window_move_mouse(DF_Window* win, i32 x, i32 y);

/**!
 * @brief Checks if the window should close.
 * @param win The target window.
 * @return True if the window should close (for example, if ESC was pressed or a close event occurred).
*/
DF_Bool df_window_should_close(DF_Window* win);

/**!
 * @brief Checks if the window is currently fullscreen (borderless or exclusive).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
DF_Bool df_window_is_fullscreen(DF_Window* win);

/**!
 * @brief Checks if the window is currently fullscreen (exclusive).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
DF_Bool df_window_is_fullscreen_exclusive(DF_Window* win);

/**!
 * @brief Checks if the window is currently fullscreen (borderless).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
DF_Bool df_window_is_fullscreen_borderless(DF_Window* win);

/**!
 * @brief Checks if the window is currently hidden.
 * @param win The target window.
 * @return True if the window is hidden.
*/
DF_Bool df_window_is_hidden(DF_Window* win);

/**!
 * @brief Checks if the window is minimized.
 * @param win The target window.
 * @return True if the window is minimized.
*/
DF_Bool df_window_is_minimized(DF_Window* win);

/**!
 * @brief Checks if the window is maximized.
 * @param win The target window.
 * @return True if the window is maximized.
*/
DF_Bool df_window_is_maximized(DF_Window* win);

/**!
 * @brief Checks if the window is floating.
 * @param win The target window.
 * @return True if the window is floating.
*/
DF_Bool df_window_is_floating(DF_Window* win);
/** @} */

/** * @defgroup Monitor
* @{ */

/**!
 * @brief Scales the window to match its monitor’s resolution.
 * @param win The target window.
 *
 * This function is automatically called when the flag `df_scale_to_monitor`
 * is used during window creation.
*/
void df_window_scale_to_monitor(DF_Window* win);

/**!
 * @brief Retrieves the monitor structure associated with the window.
 * @param win The target window.
 * @return The monitor structure of the window.
*/
DF_Monitor* df_window_get_monitor(DF_Window* win);

/** @} */

/** * @defgroup Clipboard
* @{ */

/**!
 * @brief Reads clipboard data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
*/
const DF_DataTransfer* df_read_clipboard(DF_DataTransferType requestedType);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param requestedType the requested clipboard data type to attempt to read
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns DF_TRUE on success and DF_FALSE on failure
*/
DF_Bool df_read_clipboard_ptr(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data);

/**!
 * @brief Reads clipboard string data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
*/
const DF_DataTransfer* df_read_clipboard_string(void);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns DF_TRUE on success and DF_FALSE on failure
*/
DF_Bool df_read_clipboard_string_ptr(u8* buffer, size_t capacity, DF_DataTransfer* data);

/**!
 * @brief Writes data to the clipboard.
 * @param data The data to be written to the clipboard, including the length and type.
 * @param returns DF_TRUE on success and DF_FALSE on failure
*/
DF_Bool df_write_clipboard(const DF_DataTransfer* data);
/** @} */



/** * @defgroup error handling
* @{ */
/**!
 * @brief Sets the callback function to handle debug messages from RGFW.
 * @param func The function pointer to be used as the debug callback.
 * @return The previously set debug callback function.
*/
df_debug_func df_set_debug_callback(df_debug_func func);

/**!
 * @brief Sends a debug message manually through the currently set debug callback.
 * @param type The type of debug message being sent.
 * @param err The associated error code.
 * @param msg The debug message text.
*/
void df_debug_callback(DF_DebugType type, DF_ErrorCode code, const char* msg);
/** @} */

/** * @defgroup graphics_API
* @{ */

#if defined(DF_OPENGL) || defined(DF_EGL)
/* these are generic functions that work for both EGL and native OpenGL */

/*! @brief loads the EGL library (EGL builds only; DF_FALSE otherwise) */
DF_Bool df_load_egl(void);

/*! @brief loads the OpenGL library (native GL builds only; DF_FALSE otherwise) */
DF_Bool df_load_gl(void);

/*! @brief unloads the EGL library */
void df_unload_egl(void);

/*! @brief unloads the OpenGL library */
void df_unload_gl(void);

/**!
 * @brief Sets the global OpenGL hints to the specified pointer.
 * @param hints A pointer to the DF_GlHints structure containing the desired OpenGL settings.
*/
void df_set_global_hints_open_gl(DF_GlHints* hints);

/**!
 * @brief Resets the global OpenGL hints to their default values.
*/
void df_reset_global_hints_open_gl(void);

/**!
 * @brief Gets the current global OpenGL hints pointer.
 * @return A pointer to the currently active DF_GlHints structure.
*/
DF_GlHints* df_get_global_hints_open_gl(void);

#endif

/*! native rendering API functions */
#if defined(DF_OPENGL)
/* these are native opengl specific functions and will NOT work with EGL */

/*!< make the window the current OpenGL drawing context

	NOTE:
 	if you want to switch the graphics context's thread,
	you have to run df_window_make_current_context_open_gl(NULL); on the old thread
	then df_window_make_current_context_open_gl(valid_window) on the new thread
*/

/**!
 * @brief Creates and allocates an OpenGL context that can be attached to a window.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return A pointer to the newly created DF_GlContext.
*/
DF_GlContext* df_create_context_open_gl(DF_GlHints* hints);

/**!
 * @brief Creates an OpenGL context that can be attached to a window, using a preallocated context structure.
 * @param ctx A pointer to an already allocated DF_GlContext structure.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return DF_TRUE on success, DF_FALSE on failure.
*/
DF_Bool df_create_context_ptr_open_gl(DF_GlContext* ctx, DF_GlHints* hints);

/**!
 * @brief Deletes and frees the OpenGL context.
 * @param ctx A pointer to the DF_GlContext to delete.
 *
 * @note Only use this version if you allocated a context with df_create_context_open_gl
 * @note This is automatically called by df_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with df_window_set_context_open_gl(win, NULL) after calling this function
*/
void df_delete_context_open_gl(DF_GlContext* ctx);

/**!
 * @brief Deletes the OpenGL context without freeing its memory.
 * @param win A pointer to the DF_Window.
 * @param ctx A pointer to the DF_GlContext to delete.
 *
 * @note Only use this version if you allocated a context with df_create_context_open_gl
 * @note This is automatically called by df_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with df_window_set_context_open_gl(win, NULL) after calling this function
*/
void df_delete_context_ptr_open_gl(DF_GlContext* ctx);

/**!
 * @brief allocates a new context, copying the info from an old context
 * @param ctx A pointer to the DF_GlContext to copy.
 * @return The newly allocated context
*/
DF_GlContext* df_copy_context_open_gl(DF_GlContext* ctx);

/**!
 * @brief copies info from a context to make a new context with the supplied pointer
 * @param ctx A pointer to the DF_GlContext to copy.
 * @param newCtx A pointer to the new context.
 * @return boolean DF_TRUE for success, DF_FALSE for failure
*/
DF_Bool df_copy_context_ptr_open_gl(DF_GlContext* ctx, DF_GlContext* newCtx);

/**!
 * @brief sets the window's context to a context that was already created
 * @param win A pointer to the DF_Window.
 * @param ctx A pointer to the DF_GlContext to use.
 * @return boolean DF_TRUE for success, DF_FALSE for failure
*/
DF_Bool df_window_set_context_open_gl(DF_Window* win, DF_GlContext* ctx);

/**!
 * @brief Retrieves the OpenGL context associated with a window.
 * @param win A pointer to the DF_Window.
 * @return A pointer to the associated DF_GlContext, or NULL if none exists or if the context is EGL-based.
*/
DF_GlContext* df_window_get_context_open_gl(DF_Window* win);

/**!
 * @brief Retrieves the OpenGL surface associated with a window.
 * @param win A pointer to the DF_Window.
 * @return A pointer to the associated surface, or NULL if none exists or if the context is EGL-based.
*/
void* df_window_get_surface_open_gl(DF_Window* win);

/**!
 * @brief Retrieves the native source context from an DF_GlContext.
 * @param ctx A pointer to the DF_GlContext.
 * @return A pointer to the native OpenGL context handle.
*/
void* DF_GL_CONTEXT_GET_SOURCE_CONTEXT(DF_GlContext* ctx);

/**!
 * @brief Makes the OpenGL context of the specified window current.
 * @param win A pointer to the DF_Window whose context should be made current.
 *
 * @note To move a context between threads, call df_window_make_current_context_open_gl(NULL)
 *       on the old thread before making it current on the new one.
*/
void df_window_make_current_context_open_gl(DF_Window* win);

/**!
 * @brief Swaps the OpenGL buffers for the specified window.
 * @param win A pointer to the DF_Window whose buffers should be swapped.
*/
void df_window_swap_buffers_open_gl(DF_Window* win);

/**!
 * @brief Retrieves the current OpenGL context.
 * @return A pointer to the currently active OpenGL context (GLX, WGL, Cocoa, or WebGL backend).
*/
void* df_get_current_context_open_gl(void);

/**!
 * @brief Retrieves the current OpenGL surface.
 * @return A pointer to the currently active OpenGL surface (GLX, WGL, Cocoa, or WebGL backend).
*/
void* df_get_current_surface_open_gl(void);

/**!
 * @brief Retrieves the current OpenGL window.
 * @return A pointer to the DF_Window currently bound as the OpenGL context target.
*/
DF_Window* df_get_current_window_open_gl(void);

/**!
 * @brief Sets the OpenGL swap interval (vsync).
 * @param win A pointer to the DF_Window.
 * @param swapInterval The desired swap interval value (0 to disable vsync, 1 to enable).
*/
void df_window_swap_interval_open_gl(DF_Window* win, i32 swapInterval);

/**!
 * @brief Retrieves the address of a native OpenGL procedure.
 * @param procname The name of the OpenGL function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
df_proc df_get_proc_address_open_gl(const char* procname);

/**!
 * @brief Checks whether a specific OpenGL or OpenGL ES API extension is supported.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return DF_TRUE if supported, DF_FALSE otherwise.
*/
DF_Bool df_extension_supported_open_gl(const char* extension, size_t len);

/**!
 * @brief Checks whether a specific platform-dependent OpenGL extension is supported.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return DF_TRUE if supported, DF_FALSE otherwise.
*/
DF_Bool df_extension_supported_platform_open_gl(const char* extension, size_t len);
#endif

#ifdef DF_EGL

/* these are EGL specific functions, they may fallback to OpenGL */
/**!
 * @brief Creates and allocates an OpenGL/EGL context that can be attached to a window.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return A pointer to the newly created DF_EglContext.
*/
DF_EglContext* df_create_context_egl(DF_GlHints* hints);

/**!
 * @brief Creates an OpenGL/EGL context that can be attached to a window, using a preallocated context structure.
 * @param ctx A pointer to an already allocated DF_EglContext structure.
 * @param hints A pointer to an DF_GlHints structure defining context creation parameters.
 * @return DF_TRUE on success, DF_FALSE on failure.
*/
DF_Bool df_create_context_ptr_egl(DF_EglContext* ctx, DF_GlHints* hints);

/**!
 * @brief Frees and deletes an OpenGL/EGL context.
 * @param ctx A pointer to the DF_EglContext to delete.
 *
 * @note Automatically called by df_window_close if RGFW owns the context.
 * @note you should set the window context to NULL with df_window_set_context_open_gl(win, NULL) after calling this function
*/
void df_delete_context_egl(DF_EglContext* ctx);

/**!
 * @brief Deletes an OpenGL/EGL context without freeing its memory.
 * @param ctx A pointer to the DF_EglContext to delete.
 *
 * @note Automatically called by df_window_close if RGFW owns the context.
 * @note you should set the window context to NULL with df_window_set_context_open_gl(win, NULL) after calling this function
*/
void df_delete_context_ptr_egl(DF_EglContext* ctx);

/**!
 * @brief allocates a new context, copying the info from an old context
 * @param ctx A pointer to the DF_EglContext to copy.
 * @return The newly allocated context
*/
DF_EglContext* df_copy_context_egl(DF_EglContext* ctx);

/**!
 * @brief copies info from a context to make a new context with the supplied pointer
 * @param ctx A pointer to the DF_EglContext to copy.
 * @param newCtx A pointer to the new context.
 * @return boolean DF_TRUE for success, DF_FALSE for failure
*/
DF_Bool df_copy_context_ptr_egl(DF_EglContext* ctx, DF_EglContext* newCtx);

/**!
 * @brief sets the window's context to a context that was already created
 * @param win A pointer to the DF_Window.
 * @param ctx A pointer to the DF_EglContext to use.
 * @return boolean DF_TRUE for success, DF_FALSE for failure
*/
DF_Bool df_window_set_context_egl(DF_Window* win, DF_EglContext* ctx);

/**!
 * @brief Retrieves the OpenGL/EGL context associated with a window.
 * @param win A pointer to the DF_Window.
 * @return A pointer to the associated DF_EglContext, or NULL if none exists or if the context is a native OpenGL context.
*/
DF_EglContext* df_window_get_context_egl(DF_Window* win);

/**!
 * @brief Retrieves the EGL surface associated with a window.
 * @param win A pointer to the DF_Window.
 * @return A pointer to the associated EGLSurface, or NULL if none exists or if the context is a native OpenGL context.
*/
void* df_window_get_surface_egl(DF_Window* win);

/**!
 * @brief Retrieves the EGL display handle.
 * @return A pointer to the native EGLDisplay.
*/
void* df_get_display_egl(void);

/**!
 * @brief Retrieves the native source context from an DF_EglContext.
 * @param ctx A pointer to the DF_EglContext.
 * @return A pointer to the native EGLContext handle.
*/
void* df_egl_context_get_source_context(DF_EglContext* ctx);

/**!
 * @brief Retrieves the EGL surface handle from an DF_EglContext.
 * @param ctx A pointer to the DF_EglContext.
 * @return A pointer to the EGLSurface associated with the context.
*/
void* df_egl_context_get_surface(DF_EglContext* ctx);

/**!
 * @brief Retrieves the Wayland EGL window handle from an DF_EglContext.
 * @param ctx A pointer to the DF_EglContext.
 * @return A pointer to the wl_egl_window associated with the EGL context.
*/
struct wl_egl_window* df_egl_context_wl_egl_window(DF_EglContext* ctx);

/**!
 * @brief Swaps the EGL buffers for the specified window.
 * @param win A pointer to the DF_Window whose buffers should be swapped.
 *
 * @note Typically called by df_window_swap_interval.
*/
void df_window_swap_buffers_egl(DF_Window* win);

/**!
 * @brief Makes the EGL context of the specified window current.
 * @param win A pointer to the DF_Window whose context should be made current.
 *
 * @note To move a context between threads, call df_window_make_current_context_egl(NULL)
 *       on the old thread before making it current on the new one.
*/
void df_window_make_current_context_egl(DF_Window* win);

/**!
 * @brief Retrieves the current EGL context.
 * @return A pointer to the currently active EGLContext.
*/
void* df_get_current_context_egl(void);

/**!
 * @brief Retrieves the current EGL surface.
 * @return A pointer to the currently active EGLSurface.
*/
void* df_get_current_surface_egl(void);

/**!
 * @brief Retrieves the current EGL window.
 * @return A pointer to the DF_Window currently bound as the EGL context target.
*/
DF_Window* df_get_current_window_egl(void);

/**!
 * @brief Sets the EGL swap interval (vsync).
 * @param win A pointer to the DF_Window.
 * @param swapInterval The desired swap interval value (0 to disable vsync, 1 to enable).
*/
void df_window_swap_interval_egl(DF_Window* win, i32 swapInterval);

/**!
 * @brief Retrieves the address of a native OpenGL or OpenGL ES procedure in an EGL context.
 * @param procname The name of the OpenGL function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
df_proc df_get_proc_address_egl(const char* procname);

/**!
 * @brief Checks whether a specific OpenGL or OpenGL ES API extension is supported in the current EGL context.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return DF_TRUE if supported, DF_FALSE otherwise.
*/
DF_Bool df_extension_supported_egl(const char* extension, size_t len);

/**!
 * @brief Checks whether a specific platform-dependent EGL extension is supported in the current context.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return DF_TRUE if supported, DF_FALSE otherwise.
*/
DF_Bool df_extension_supported_platform_egl(const char* extension, size_t len);

#endif /* DF_EGL */

#ifdef DF_VULKAN
/**!
 * @brief Retrieves the address of a Vulkan procedure using a Vulkan instance.
 * @param the Vulkan Instance to use
 * @param procname The name of the Vulkan function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
df_proc df_get_instance_proc_address_vulkan(VkInstance instance, const char* procname);

/**!
 * @brief Retrieves the Vulkan instance extensions required by RGFW.
 * @param count [OUTPUT] A pointer that will receive the number of required extensions (typically 2).
 * @return A pointer to a static array of required Vulkan instance extension names.
*/
const char** df_get_required_instance_extensions_vulkan(size_t* count);

/**!
 * @brief Creates a Vulkan surface for the specified window.
 * @param win A pointer to the DF_Window for which to create the Vulkan surface.
 * @param instance The Vulkan instance used to create the surface.
 * @param surface [OUTPUT] A pointer to a VkSurfaceKHR handle that will receive the created surface.
 * @return A VkResult indicating success or failure.
*/
VkResult df_window_create_surface_vulkan(DF_Window* win, VkInstance instance, VkSurfaceKHR* surface);

/**!
 * @brief Checks whether the specified Vulkan physical device and queue family support presentation for RGFW.
 * @param instance The Vulkan instance.
 * @param physicalDevice The Vulkan physical device to check.
 * @param queueFamilyIndex The index of the queue family to query for presentation support.
 * @return DF_TRUE if presentation is supported, DF_FALSE otherwise.
*/
DF_Bool df_get_physical_device_presentation_support_vulkan(VkInstance instance, VkPhysicalDevice physicalDevice, u32 queueFamilyIndex);
#endif

#ifdef DF_DIRECTX
#ifndef DF_WINDOWS
	#undef DF_DIRECTX
#else
	#define OEMRESOURCE
	#include <dxgi.h>

	#ifndef __cplusplus
		#define __uuidof(T) IID_##T
	#endif
/**!
 * @brief Creates a DirectX swap chain for the specified RGFW window.
 * @param win A pointer to the DF_Window for which to create the swap chain.
 * @param pFactory A pointer to the IDXGIFactory used to create the swap chain.
 * @param pDevice A pointer to the DirectX device (e.g., ID3D11Device or ID3D12Device).
 * @param swapchain [OUTPUT] A pointer to an IDXGISwapChain pointer that will receive the created swap chain.
 * @return An integer result code (0 on success, or a DirectX error code on failure).
*/
i32 df_window_create_swap_chain_direct_x(DF_Window* win, IDXGIFactory* pFactory, IUnknown* pDevice, IDXGISwapChain** swapchain);
#endif
#endif

#ifdef DF_WEBGPU
	#include <webgpu/webgpu.h>
	/**!
	 * @brief Creates a WebGPU surface for the specified RGFW window.
	 * @param window A pointer to the DF_Window for which to create the surface.
	 * @param instance The WebGPU instance used to create the surface.
	 * @return The created WGPUSurface handle.
	*/
	WGPUSurface df_window_create_surface_web_gpu(DF_Window* window, WGPUInstance instance);
#endif

/** @} */

/** * @defgroup Supporting
* @{ */

/**!
 * @brief Sets the root (main) RGFW window.
 * @param win A pointer to the DF_Window to set as the root window.
*/
void df_set_root_window(DF_Window* win);

/**!
 * @brief Retrieves the current root RGFW window.
 * @return A pointer to the current root DF_Window.
*/
DF_Window* df_get_root_window(void);

/**!
 * @brief Pushes an event into the standard RGFW event queue.
 * @param event A pointer to the DF_Event to be added to the queue.
*/
void df_event_queue_push(const DF_Event* event);

/**!
 * @brief Pushes an event into the standard RGFW event queue and call the callback.
 * @param event A pointer to the DF_Event to be added to the queue.
*/
void df_event_queue_push_and_call(const DF_Event* event);

/**!
 * @brief Clears all events from the RGFW event queue without processing them.
*/
void df_event_queue_flush(void);

/**!
 * @brief Pops the next event from the RGFW event queue.
 * @return A pointer to the popped DF_Event, or NULL if the queue is empty.
*/
DF_Event* df_event_queue_pop(void);

/**!
 * @brief Pops the next event from the RGFW event queue that matches the target window, pushes back events that don't matchj.
 * @param win A pointer to the target DF_Window.
 * @return A pointer to the popped DF_Event, or NULL if the queue is empty.
*/
DF_Event* df_window_event_queue_pop(DF_Window* win);

/**!
 * @brief Converts an API keycode to the RGFW unmapped (physical) key.
 * @param keycode The platform-specific keycode.
 * @return The corresponding RGFW keycode.
*/
DF_Key df_api_key_to_rgfw(u32 keycode);

/**!
 * @brief Converts an RGFW keycode to the unmapped (physical) API key.
 * @param keycode The RGFW keycode.
 * @return The corresponding platform-specific keycode.
*/
u32 df_rgfw_to_api_key(DF_Key keycode);

/**!
 * @brief Converts an physical RGFW keycode to a mapped RGFW keycode.
 * @param keycode the physical RGFW keycode.
 * @return The corresponding mapped RGFW keycode.
*/
DF_Key df_physical_to_mapped_key(DF_Key keycode);

/** @} */
#endif /* DF_PLATFORM_H */
