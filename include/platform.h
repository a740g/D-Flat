/*
*
*	RGFW 2.0.0-dev

* Copyright (C) 2022-26 Riley Mabb (@ColleagueRiley)
*
* libpng license
*
* This software is provided 'as-is', without any express or implied
* warranty.  In no event will the authors be held liable for any damages
* arising from the use of this software.

* Permission is granted to anyone to use this software for any purpose,
* including commercial applications, and to alter it and redistribute it
* freely, subject to the following restrictions:
*
* 1. The origin of this software must not be misrepresented; you must not
*    claim that you wrote the original software. If you use this software
*    in a product, an acknowledgment in the product documentation would be
*    appreciated but is not required.
* 2. Altered source versions must be plainly marked as such, and must not be
*    misrepresented as being the original software.
* 3. This notice may not be removed or altered from any source distribution.
*
*
*/

/*
	(MAKE SURE RGFW_IMPLEMENTATION is in exactly one header or you use -D RGFW_IMPLEMENTATION)
	#define RGFW_IMPLEMENTATION - makes it so source code is included with header
*/

/*
	#define RGFW_IMPLEMENTATION - (required) makes it so the source code is included
	#define RGFW_DEBUG - (optional) makes it so RGFW prints debug messages and errors when they're found
	#define RGFW_EGL - (optional) compile with OpenGL functions, allowing you to use to use EGL instead of the native OpenGL functions
	#define RGFW_DIRECTX - (optional) include integration directX functions (windows only)
	#define RGFW_VULKAN - (optional) include helpful vulkan integration functions and macros
	#define RGFW_WEBGPU - (optional) use WebGPU for rendering
	#define RGFW_NATIVE - (optional) define native RGFW types that use native API structures

	#define RGFW_X11 (optional) (unix only) if X11 should be used. This option is turned on by default by unix systems except for MacOS
	#define RGFW_WAYLAND (optional) (unix only) use Wayland. (This can be used with X11)
	#define RGFW_NO_STATIC_CONTEXT - do not initalizize with a static variable, use the heap if RGFW is not manually initalized
	#define RGFW_NO_X11 (optional) (unix only) don't fallback to X11 when using Wayland
	#define RGFW_NO_X11_CURSOR (optional) (unix only) don't use XCursor
	#define RGFW_NO_X11_CURSOR_PRELOAD (optional) (unix only) use XCursor, but don't link it in code, (you'll have to link it with -lXcursor)
	#define RGFW_NO_X11_EXT_PRELOAD (optional) (unix only) use Xext, but don't link it in code, (you'll have to link it with -lXext)
	#define RGFW_NO_LOAD_WINMM (optional) (windows only) use winmm (timeBeginPeriod), but don't link it in code, (you'll have to link it with -lwinmm)
	#define RGFW_NO_IOKIT (optional) (macOS) don't use IOKit
	#define RGFW_NO_UNIX_CLOCK (optional) (unix) don't link unix clock functions
	#define RGFW_USE_XDL (optional) (X11) if XDL (XLib Dynamic Loader) should be used to load X11 dynamically during runtime (must include XDL.h along with RGFW)
	#define RGFW_COCOA_GRAPHICS_SWITCHING - (optional) (cocoa) use automatic graphics switching (allow the system to choose to use GPU or iGPU)
	#define RGFW_COCOA_FRAME_NAME (optional) (cocoa) set frame name
	#define RGFW_ADVANCED_SMOOTH_RESIZE - use advanced methods for smooth resizing (may result in a spike in memory usage or worse performance) (eg. WM_TIMER and XSyncValue)
	#define RGFW_NO_INFO - do not define the RGFW_info struct (without RGFW_IMPLEMENTATION)
	#define RGFW_NO_GLXWINDOW - do not use GLXWindow
	#define RGFW_NO_ALLOCATE_MONITORS - do not allocate monitors on the heap at all (when there's no pre-allocated space left)
	#define RGFW_NO_INCLUDE_VULKAN - do not include the Vulkan.h header, you have to include it yourself

	#define RGFW_ALLOC x  - choose the default allocation function (defaults to standard malloc)
	#define RGFW_FREE x  - choose the default deallocation function (defaults to standard free)
	#define RGFW_USERPTR x - choose the default userptr sent to the malloc call, (NULL by default)

	#define RGFW_EXPORT - use when building RGFW
	#define RGFW_IMPORT - use when linking with RGFW (not as a single-header)

	#define RGFW_USE_INT - force the use c-types rather than stdint.h (for systems that might not have stdint.h (msvc))
	#define RGFW_bool x - choose what type to use for bool, by default u32 is used

	#define RGFW_PREALLOCATED_MONITORS x - choose the default amount of pre-allocated monitors (can be zero)
*/

/*
Example to get you started :

*nix : gcc main.c -lX11 -lXrandr -lm
windows : gcc main.c -lgdi32
macos : gcc main.c -framework Cocoa -framework CoreVideo -framework IOKit

#define RGFW_IMPLEMENTATION
#include "RGFW.h"

int main() {
	RGFW_window* win = RGFW_createWindow("name", 100, 100, 500, 500, 0);

	while (RGFW_window_shouldClose(win) == RGFW_FALSE) {
		RGFW_pollEvents();
	}

	RGFW_window_close(win);
}

	compiling :

	if you wish to compile the library all you have to do is create a new file with this in it

	rgfw.c
	#define RGFW_IMPLEMENTATION
	#include "RGFW.h"

	You may also want to add
	`#define RGFW_EXPORT` when compiling and
	`#define RGFW_IMPORT`when linking RGFW on it's own:
	this reduces inline functions and prevents bloat in the object file

	then you can use gcc (or whatever compile you wish to use) to compile the library into object file

	ex. gcc -c RGFW.c -fPIC

	after you compile the library into an object file, you can also turn the object file into an static or shared library

	(commands ar and gcc can be replaced with whatever equivalent your system uses)

	static : ar rcs RGFW.a RGFW.o
	shared :
		windows:
			gcc -shared RGFW.o -lopengl32 -lgdi32 -o RGFW.dll
		unix:
			gcc -shared RGFW.o -lX11 -lGL -lXrandr -o RGFW.so
		macos:
			gcc -shared RGFW.o -framework CoreVideo -framework Cocoa -framework OpenGL -framework IOKit
*/



/*
	Credits :
		EimaMei/Sacode : Code review, helped with X11, MacOS and Windows support, Silicon, siliapp.h -> referencing

		contributors : (feel free to put yourself here if you contribute)
		krisvers (@krisvers) -> code review
		EimaMei (@SaCode) -> code review
		Nycticebus (@Code-Nycticebus) -> bug fixes
		Rob Rohan (@robrohan) -> X11 bugs and missing features, MacOS/Cocoa fixing memory issues/bugs
		AICDG (@THISISAGOODNAME) -> vulkan support (example)
		@Easymode -> support, testing/debugging, bug fixes and reviews
		Joshua Rowe (omnisci3nce) - bug fix, review (macOS)
		@lesleyrs -> bug fix, review (OpenGL)
		Nick Porcino (@meshula) - testing, organization, review (MacOS, examples)
		@therealmarrakesh -> documentation
		@DarekParodia -> code review (X11) (C++)
		@NishiOwO -> fix BSD support, fix OSMesa example
		@BaynariKattu -> code review and documentation
		Miguel Pinto (@konopimi) -> code review, fix vulkan example
		@m-doescode -> code review (wayland)
		Robert Gonzalez (@uni-dos) -> code review (wayland)
		@TheLastVoyager -> code review
		@yehoravramenko -> code review (winapi)
		@halocupcake -> code review (OpenGL)
		@GideonSerf -> documentation
		Alexandre Almeida (@M374LX) -> code review (keycodes)
		Vũ Xuân Trường (@wanwanvxt) -> code review (winapi)
		Lucas (@lightspeedlucas) -> code review (msvc++)
		Jeffery Myers (@JeffM2501) -> code review (msvc)
		Zeni (@zenitsuyo) -> documentation
		TheYahton (@TheYahton) -> documentation
		nonexistant_object (@DiarrheaMcgee)
		AC Gaudette (@acgaudette)
*/

#if _MSC_VER
	#pragma comment(lib, "gdi32")
	#pragma comment(lib, "shell32")
	#pragma comment(lib, "User32")
	#pragma comment(lib, "Advapi32")
    #pragma warning( push )
	#pragma warning( disable : 4996 4191 4127)
    #if _MSC_VER < 600
        #define RGFW_C89
    #endif
#else
    #if defined(__STDC__) && !defined(__STDC_VERSION__)
        #define RGFW_C89
    #endif
#endif

/* these OS macros look better & are standardized */
/* plus it helps with cross-compiling */

#ifdef __EMSCRIPTEN__
	#define RGFW_WASM
	#ifdef RGFW_EGL
		#define RGFW_OPENGL
	#endif
#endif

#if defined(RGFW_X11) && defined(__APPLE__) && !defined(RGFW_CUSTOM_BACKEND)
	#define RGFW_MACOS_X11
	#define RGFW_UNIX
#endif

#if defined(_WIN32) && !defined(RGFW_X11) && !defined(RGFW_UNIX) && !defined(RGFW_WASM) && !defined(RGFW_CUSTOM_BACKEND) /* (if you're using X11 on windows some how) */
	#define RGFW_WINDOWS
#endif
#if defined(RGFW_WAYLAND)
	#define RGFW_DEBUG /* wayland will be in debug mode by default for now */
	#define RGFW_UNIX
	#ifdef RGFW_OPENGL
		#define RGFW_EGL
	#endif
	#ifdef RGFW_X11
		#define RGFW_DYNAMIC
	#endif
#endif
#if (!defined(RGFW_WAYLAND) && !defined(RGFW_X11)) && (defined(__unix__) || defined(RGFW_MACOS_X11) || defined(RGFW_X11))  && !defined(RGFW_WASM)  && !defined(RGFW_CUSTOM_BACKEND)
		#define RGFW_MACOS_X11
		#define RGFW_X11
		#define RGFW_UNIX
#elif defined(__APPLE__) && !defined(RGFW_MACOS_X11) && !defined(RGFW_X11)  && !defined(RGFW_WASM)  && !defined(RGFW_CUSTOM_BACKEND)
	#define RGFW_MACOS
#endif

#if defined(RGFW_X11) || defined(RGFW_WASM) || defined(RGFW_WAYLAND)
	#ifndef _POSIX_C_SOURCE
		#define _POSIX_C_SOURCE 199309L
	#endif

	/* __USE_POSIX199309 is part of glibc internals, and isn't intended to be used outside. */
	/* However, existing RGFW code may depend on it implicitly. */
	#ifndef __USE_POSIX199309
		#define __USE_POSIX199309
	#endif
#endif

#ifndef RGFW_ASSERT
	#include <assert.h>
	#define RGFW_ASSERT assert
#endif

#ifndef RGFW_STATIC_ASSERT
	#define RGFW_STATIC_ASSERT(check_name, x) typedef char RGFW_check_##check_name[(x) ? 1 : -1];
#endif

#if !defined(__STDC_VERSION__)
    #define RGFW_C89
#endif

#if !defined(RGFW_SNPRINTF) && (defined(RGFW_X11) || defined(RGFW_WAYLAND))
	/* required for X11 errors */
	#include <stdio.h>
	#define RGFW_SNPRINTF snprintf
#endif

#ifndef RGFW_USERPTR
	#define RGFW_USERPTR NULL
#endif

#ifndef RGFW_UNUSED
	#define RGFW_UNUSED(x) (void)(x)
#endif

#ifndef RGFW_ROUND
	#define RGFW_ROUND(x) (i32)((x) >= 0 ? (x) + 0.5f : (x) - 0.5f)
#endif

#ifndef RGFW_ABS
	#define RGFW_ABS(x) (((x) < 0) ? -(x) : (x))
#endif

#ifndef RGFW_ROUNDF
	#define RGFW_ROUNDF(x) (float)((i32)((x) + ((x) < 0.0f ? -0.5f : 0.5f)))
#endif

#ifndef RGFW_MIN
	#define RGFW_MIN(x, y) ((x < y) ? x : y)
#endif

#ifndef RGFW_ALLOC
	#include <stdlib.h>
	#define RGFW_ALLOC malloc
	#define RGFW_FREE free
#endif

#if !defined(RGFW_MEMCPY) || !defined(RGFW_STRNCMP) || !defined(RGFW_STRNCPY) || !defined(RGFW_MEMZERO)
	#include <string.h>
#endif

#ifndef RGFW_MEMZERO
	#define RGFW_MEMZERO(ptr, num) memset(ptr, 0, num)
#endif

#ifndef RGFW_MEMCPY
	#define RGFW_MEMCPY(dist, src, len) memcpy(dist, src, len)
#endif

#ifndef RGFW_STRNCMP
	#define RGFW_STRNCMP(s1, s2, max) strncmp(s1, s2, max)
#endif

#ifndef RGFW_STRNCPY
	#define RGFW_STRNCPY(dist, src, len) strncpy(dist, src, len)
#endif

#ifndef RGFW_STRSTR
	#define RGFW_STRSTR(str, substr) strstr(str, substr)
#endif

#ifndef RGFW_STRTOL
	/* required for X11 XDnD and X11 Monitor DPI */
	#include <stdlib.h>
	#define RGFW_STRTOL(str, endptr, base) strtol(str, endptr, base)
	#define RGFW_ATOF(num) atof(num)
#endif

#if !defined(RGFW_PRINTF) && ( defined(RGFW_DEBUG) || defined(RGFW_WAYLAND) )
    /* required when using RGFW_DEBUG */
    #include <stdio.h>
    #define RGFW_PRINTF printf
#endif

#ifndef RGFW_MAX_EVENTS
	#define RGFW_MAX_EVENTS 32
#endif
#ifndef RGFW_PREALLOCATED_MONITORS
	#define RGFW_PREALLOCATED_MONITORS 6 /* the number of preallocated monitors */
#elif defined(RGFW_NO_ALLOCATE_MONITORS) && (RGFW_PREALLOCATED_MONITORS == 0)
	#warning RGFW monitors have no place to be allocated
#endif

#ifndef RGFW_COCOA_FRAME_NAME
	#define RGFW_COCOA_FRAME_NAME NULL
#endif

#ifdef RGFW_WIN95 /* for windows 95 testing (not that it really works) */
	#define RGFW_NO_PASSTHROUGH
#endif

#if defined(RGFW_EXPORT) ||  defined(RGFW_IMPORT)
	#if defined(_WIN32)
		#if defined(__TINYC__) && (defined(RGFW_EXPORT) ||  defined(RGFW_IMPORT))
			#define __declspec(x) __attribute__((x))
		#endif

		#if defined(RGFW_EXPORT)
			#define RGFWDEF __declspec(dllexport)
		#else
			#define RGFWDEF __declspec(dllimport)
		#endif
	#else
		#if defined(RGFW_EXPORT)
			#define RGFWDEF __attribute__((visibility("default")))
		#endif
	#endif
    #ifndef RGFWDEF
        #define RGFWDEF
    #endif
#endif

#ifndef RGFWDEF
	#ifdef RGFW_C89
		#define RGFWDEF __inline
	#else
		#define RGFWDEF inline
	#endif
#endif

#if defined(__cplusplus) && !defined(__EMSCRIPTEN__)
	extern "C" {
#endif

/* makes sure the header file part is only defined once by default */
#ifndef RGFW_HEADER

#define RGFW_HEADER

#include <stddef.h>
#include <limits.h>

#ifndef RGFW_INT_DEFINED
	#ifdef RGFW_USE_INT /* optional for any system that might not have stdint.h */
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
	#define RGFW_INT_DEFINED
#endif

RGFW_STATIC_ASSERT(size64, sizeof(i64) == 8)
RGFW_STATIC_ASSERT(size32, sizeof(i32) == 4)
RGFW_STATIC_ASSERT(size16, sizeof(i16) == 2)

#ifndef RGFW_BOOL_DEFINED
    #define RGFW_BOOL_DEFINED
    typedef u8 RGFW_bool;
#endif

#define RGFW_BOOL(x) (RGFW_bool)((x) != 0) /* force a value to be 0 or 1 */
#define RGFW_TRUE (RGFW_bool)1
#define RGFW_FALSE (RGFW_bool)0

#define RGFW_ENUM(type, name) type name; enum name##_enum
#define RGFW_BIT(x) (1 << (x))

#ifdef RGFW_VULKAN

	#if defined(RGFW_WAYLAND) && defined(RGFW_X11)
		#define VK_USE_PLATFORM_WAYLAND_KHR
		#define VK_USE_PLATFORM_XLIB_KHR
		#define RGFW_VK_SURFACE ((RGFW_usingWayland()) ? ("VK_KHR_wayland_surface") : ("VK_KHR_xlib_surface"))
	#elif defined(RGFW_WAYLAND)
		#define VK_USE_PLATFORM_WAYLAND_KHR
		#define RGFW_VK_SURFACE "VK_KHR_wayland_surface"
	#elif defined(RGFW_X11)
		#define VK_USE_PLATFORM_XLIB_KHR
		#define RGFW_VK_SURFACE "VK_KHR_xlib_surface"
	#elif defined(RGFW_WINDOWS)
		#define VK_USE_PLATFORM_WIN32_KHR
		#define OEMRESOURCE
		#define RGFW_VK_SURFACE "VK_KHR_win32_surface"
	#elif defined(RGFW_MACOS) && !defined(RGFW_MACOS_X11)
		#define VK_USE_PLATFORM_MACOS_MVK
		#define RGFW_VK_SURFACE "VK_MVK_macos_surface"
	#else
		#define RGFW_VK_SURFACE NULL
	#endif

	#ifndef RGFW_NO_INCLUDE_VULKAN
		#include <vulkan/vulkan.h>
	#endif

	#if defined(RGFW_X11)
		typedef VkResult (VKAPI_PTR *RGFW_vkCreateXlibSurfaceKHRProc)(VkInstance, const VkXlibSurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *RGFW_vkGetPhysicalDeviceXlibPresentationSupportKHRProc)(VkPhysicalDevice, uint32_t, Display*, VisualID);
	#endif
	#ifdef RGFW_WAYLAND
		typedef VkResult (VKAPI_PTR *RGFW_vkCreateWaylandSurfaceKHRProc)(VkInstance, const VkWaylandSurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *RGFW_vkGetPhysicalDeviceWaylandPresentationSupportKHRProc)(VkPhysicalDevice, uint32_t, struct wl_display*);
	#endif
	#ifdef RGFW_WINDOWS
		typedef VkResult (VKAPI_PTR *RGFW_vkCreateWin32SurfaceKHRProc)(VkInstance, const VkWin32SurfaceCreateInfoKHR*, const VkAllocationCallbacks*, VkSurfaceKHR*);
		typedef VkBool32 (VKAPI_PTR *RGFW_vkGetPhysicalDeviceWin32PresentationSupportKHRProc)(VkPhysicalDevice, uint32_t);
	#endif
#endif

/*! @brief Flags for RGFW initialization */
typedef RGFW_ENUM(u8, RGFW_initFlags) {
	RGFW_initOpenGL = RGFW_BIT(0), /*!< Load Native OpenGL */
	RGFW_initEGL = RGFW_BIT(1), /*!< Load EGL */
	RGFW_initVulkan = RGFW_BIT(2), /*!< Load Vulkan */
	RGFW_initX11 = RGFW_BIT(3), /*!< Force X11 (over Wayland) */
	RGFW_initLibDecor = RGFW_BIT(4) /*!< attempt to load libdecor and use it for all window creation */
};

/*! @brief The stucture that contains information about the current RGFW instance */
typedef struct RGFW_info RGFW_info;

/*! @brief The window stucture for interfacing with the window */
typedef struct RGFW_window RGFW_window;

/*! @brief The source window stucture for interfacing with the underlying windowing API (e.g. winapi, wayland, cocoa, etc) */
typedef struct RGFW_window_src RGFW_window_src;

/*! @brief The color format for pixel data */
typedef RGFW_ENUM(u8, RGFW_format) {
	RGFW_formatRGB8 = 0,    /*!< 8-bit RGB (3 channels) */
	RGFW_formatBGR8,    /*!< 8-bit BGR (3 channels) */
	RGFW_formatRGBA8,   /*!< 8-bit RGBA (4 channels) */
	RGFW_formatARGB8,   /*!< 8-bit RGBA (4 channels) */
	RGFW_formatBGRA8,   /*!< 8-bit BGRA (4 channels) */
	RGFW_formatABGR8,   /*!< 8-bit BGRA (4 channels) */
	RGFW_formatCount
};

/*! @brief layout struct for mapping out format types */
typedef struct RGFW_colorLayout {  i32 r, g, b, a; u32 channels;  } RGFW_colorLayout;

/*! @brief function type converting raw image data between formats */
typedef void (* RGFW_convertImageDataFunc)(u8* dest_data, u8* src_data, const RGFW_colorLayout* srcLayout, const RGFW_colorLayout* destLayout, size_t count);

/*! @brief a stucture for interfacing with the underlying native image (e.g. XImage, HBITMAP, etc) */
typedef struct RGFW_nativeImage RGFW_nativeImage;

/*! @brief a stucture for interfacing with pixel data as a renderable surface */
typedef struct RGFW_surface RGFW_surface;

/*! @brief gamma struct for monitors */
typedef struct RGFW_gammaRamp {
	u16* red; /*!< array for the red channel */
	u16* green; /*!< array for the green channel */
	u16* blue; /*!< array for the blue channel */
	size_t count; /*! count of elements in each channel */
} RGFW_gammaRamp;

/*! @brief monitor mode data | can be changed by the user (with functions)*/
typedef struct RGFW_monitorMode {
	i32 w, h; /*!< monitor size */
	float refreshRate; /*!< monitor refresh rate */
	u8 red, blue, green; /*!< sizeof rgb values */
	void* src; /*!< source API mode */
} RGFW_monitorMode;

/*! @brief structure for monitor node and source monitor data */
typedef struct RGFW_monitorNode RGFW_monitorNode;

/*! @brief structure for monitor data */
typedef struct RGFW_monitor {
	i32 x, y; /*!< x - y of the monitor */
	char name[128]; /*!< monitor name */
	float scaleX, scaleY; /*!< monitor content scale */
	float pixelRatio; /*!< pixel ratio for monitor (1.0 for regular, 2.0 for hiDPI)  */
	float physW, physH; /*!< monitor physical size in inches */
	RGFW_monitorMode mode; /*!< current mode of the monitor */
	void* userPtr; /*!< pointer for user data */
	RGFW_monitorNode* node; /*!< source node data of the monitor */
} RGFW_monitor;

/*! @brief what type of request you are making for the monitor */
typedef RGFW_ENUM(u8, RGFW_modeRequest) {
	RGFW_monitorScale = RGFW_BIT(0), /*!< scale the monitor size */
	RGFW_monitorRefresh = RGFW_BIT(1), /*!< change the refresh rate */
	RGFW_monitorRGB = RGFW_BIT(2), /*!< change the monitor RGB bits size */
	RGFW_monitorAll = RGFW_monitorScale | RGFW_monitorRefresh | RGFW_monitorRGB
};

/*! a raw pointer to the underlying mouse handle for setting and creating custom mouse icons */
typedef void RGFW_mouse;


/*! @brief RGFW's abstract keycodes */
typedef RGFW_ENUM(u8, RGFW_key) {
	RGFW_keyNULL = 0,
	RGFW_keyEscape = '\033',
	RGFW_keyBacktick = '`',
	RGFW_key0 = '0',
	RGFW_key1 = '1',
	RGFW_key2 = '2',
	RGFW_key3 = '3',
	RGFW_key4 = '4',
	RGFW_key5 = '5',
	RGFW_key6 = '6',
	RGFW_key7 = '7',
	RGFW_key8 = '8',
	RGFW_key9 = '9',
	RGFW_keyMinus = '-',
	RGFW_keyEqual = '=',
	RGFW_keyEquals = RGFW_keyEqual,
	RGFW_keyBackSpace = '\b',
	RGFW_keyTab = '\t',
	RGFW_keySpace = ' ',
	RGFW_keyA = 'a',
	RGFW_keyB = 'b',
	RGFW_keyC = 'c',
	RGFW_keyD = 'd',
	RGFW_keyE = 'e',
	RGFW_keyF = 'f',
	RGFW_keyG = 'g',
	RGFW_keyH = 'h',
	RGFW_keyI = 'i',
	RGFW_keyJ = 'j',
	RGFW_keyK = 'k',
	RGFW_keyL = 'l',
	RGFW_keyM = 'm',
	RGFW_keyN = 'n',
	RGFW_keyO = 'o',
	RGFW_keyP = 'p',
	RGFW_keyQ = 'q',
	RGFW_keyR = 'r',
	RGFW_keyS = 's',
	RGFW_keyT = 't',
	RGFW_keyU = 'u',
	RGFW_keyV = 'v',
	RGFW_keyW = 'w',
	RGFW_keyX = 'x',
	RGFW_keyY = 'y',
	RGFW_keyZ = 'z',
	RGFW_keyPeriod = '.',
	RGFW_keyComma = ',',
	RGFW_keySlash = '/',
	RGFW_keyBracket = '[',
    RGFW_keyCloseBracket = ']',
    RGFW_keySemicolon = ';',
	RGFW_keyApostrophe = '\'',
	RGFW_keyBackSlash = '\\',
	RGFW_keyReturn = '\n',
	RGFW_keyEnter = RGFW_keyReturn,
	RGFW_keyDelete = '\177', /* 127 */
	RGFW_keyF1,
	RGFW_keyF2,
	RGFW_keyF3,
	RGFW_keyF4,
	RGFW_keyF5,
	RGFW_keyF6,
	RGFW_keyF7,
	RGFW_keyF8,
	RGFW_keyF9,
	RGFW_keyF10,
	RGFW_keyF11,
	RGFW_keyF12,
    RGFW_keyF13,
    RGFW_keyF14,
    RGFW_keyF15,
    RGFW_keyF16,
    RGFW_keyF17,
    RGFW_keyF18,
    RGFW_keyF19,
    RGFW_keyF20,
    RGFW_keyF21,
    RGFW_keyF22,
    RGFW_keyF23,
    RGFW_keyF24,
    RGFW_keyF25,
	RGFW_keyCapsLock,
	RGFW_keyShiftL,
	RGFW_keyControlL,
	RGFW_keyAltL,
	RGFW_keySuperL,
	RGFW_keyShiftR,
	RGFW_keyControlR,
	RGFW_keyAltR,
	RGFW_keySuperR,
	RGFW_keyUp,
	RGFW_keyDown,
	RGFW_keyLeft,
	RGFW_keyRight,
	RGFW_keyInsert,
	RGFW_keyMenu,
	RGFW_keyEnd,
	RGFW_keyHome,
	RGFW_keyPageUp,
	RGFW_keyPageDown,
	RGFW_keyNumLock,
	RGFW_keyPadSlash,
	RGFW_keyPadMultiply,
	RGFW_keyPadPlus,
	RGFW_keyPadMinus,
	RGFW_keyPadEqual,
	RGFW_keyPadEquals = RGFW_keyPadEqual,
	RGFW_keyPad1,
	RGFW_keyPad2,
	RGFW_keyPad3,
	RGFW_keyPad4,
	RGFW_keyPad5,
	RGFW_keyPad6,
	RGFW_keyPad7,
	RGFW_keyPad8,
	RGFW_keyPad9,
	RGFW_keyPad0,
	RGFW_keyPadPeriod,
	RGFW_keyPadReturn,
	RGFW_keyScrollLock,
    RGFW_keyPrintScreen,
    RGFW_keyPause,
	RGFW_keyWorld1,
    RGFW_keyWorld2,
	RGFW_keyCount,
    RGFW_keyFinal = 256, /* padding for alignment */
	RGFW_keyFirst = RGFW_keySpace
};

/*! @brief abstract mouse button codes */
typedef RGFW_ENUM(u8, RGFW_mouseButton) {
	RGFW_mouseLeft = 0, /*!< left mouse button */
	RGFW_mouseMiddle, /*!< mouse-wheel-button */
	RGFW_mouseRight, /*!< right mouse button */
	RGFW_mouseMisc1, RGFW_mouseMisc2, RGFW_mouseMisc3, RGFW_mouseMisc4, RGFW_mouseMisc5,
	RGFW_mouseFinal
};

/*! abstract key modifier codes */
typedef RGFW_ENUM(u8, RGFW_keymod) {
	RGFW_modCapsLock = RGFW_BIT(0),
	RGFW_modNumLock  = RGFW_BIT(1),
	RGFW_modControl  = RGFW_BIT(2),
	RGFW_modAlt = RGFW_BIT(3),
	RGFW_modShift  = RGFW_BIT(4),
	RGFW_modSuper = RGFW_BIT(5),
	RGFW_modScrollLock = RGFW_BIT(6)
};

/*! types of dnd drag actions */
typedef RGFW_ENUM(u8, RGFW_dndActionType) {
	RGFW_dndActionNone = 0,
	RGFW_dndActionEnter, /*!< data has been dragged into the window area */
	RGFW_dndActionMove, /*!< the data that was dragged into the window area has moved inside the window */
	RGFW_dndActionExit /*!< the data that was dragged into the window area has left the window */
};

/*! types of transfered data (clipboard, dnd) */
typedef RGFW_ENUM(u8, RGFW_dataTransferType) {
	RGFW_dataNone = 0,
	RGFW_dataText, /*!< plain text string */
	RGFW_dataFile, /*!< file string */
	RGFW_dataURL, /*!< URL string */
	RGFW_dataImage, /*!< raw image data */
	RGFW_dataUnknown /*!< unknown raw data */
};

/*! struct for data transfers, mostly used for the clipboard API */
typedef struct RGFW_dataTransfer {
	const char* data; /*!< transfered data */
	size_t length; /*!< the full length of the data in bytes, including null-terminator, if included. null-terminators are ensured when reading data from RGFW */
	RGFW_dataTransferType type; /*!< the type of data being transfered */
} RGFW_dataTransfer;

/*! internal node for a individual data drop */
typedef struct RGFW_dataDropNode {
	const char* data; /*!< dropped data */
	size_t length; /*!< the size of the data in bytes */
	RGFW_dataTransferType type; /*!< the type of data being dropped */
	struct RGFW_dataDropNode* next; /*!< the next drop data node if any [when handling callbacks, this will always be NULL because the linked list is built as events are processed] */
} RGFW_dataDropNode;

/*! @brief codes for the event types that can be sent */
typedef RGFW_ENUM(u8, RGFW_eventType) {
	RGFW_eventNone = 0, /*!< no event has been sent */
 	RGFW_keyPressed, /*!< a key has been pressed */
	RGFW_keyReleased, /*!< a key has been released */
	RGFW_keyChar, /*!< keyboard character input event specifically for utf8 input */
	RGFW_mouseButtonPressed, /*!< a mouse button has been pressed (left,middle,right) */
	RGFW_mouseButtonReleased, /*!< a mouse button has been released (left,middle,right) */
	RGFW_mouseScroll, /*!< a mouse scroll event */
	RGFW_mouseMotion, /*!< the position of the mouse has been changed / the mouse has moved */
	RGFW_mouseRawMotion, /*!< raw mouse motion */
	RGFW_mouseEnter, /*!< mouse entered the window */
	RGFW_mouseLeave, /*!< mouse left the window */
	RGFW_windowMoved, /*!< the window was moved (by the user) */
	RGFW_windowResized, /*!< the window was resized (by the user), [on WASM this means the browser was resized] */
	RGFW_windowFocusIn, /*!< window is in focus now */
	RGFW_windowFocusOut, /*!< window is out of focus now */
	RGFW_windowRefresh, /*!< The window content needs to be refreshed */
	RGFW_windowClose, /*!< the user attempts to close the window */
	RGFW_windowMaximized, /*!< the window was maximized */
	RGFW_windowMinimized, /*!< the window was minimized */
	RGFW_windowRestored, /*!< the window was restored */
	RGFW_dataDrop, /*!< data has been dropped into the window */
	RGFW_dataDrag, /*!< the start of a drag and drop event, when data is being dragged */
	RGFW_scaleUpdated, /*!< content scale factor changed */
	RGFW_monitorConnected, /*!< a monitor has been connected */
	RGFW_monitorDisconnected, /*!< a monitor has been disconnected */
	RGFW_eventCount, /*!< the number of event types there are */
	RGFW_mousePosChanged = RGFW_mouseMotion /*!< alias for RGFW_mouseMotion (may be deleted at some point) */
};

/*! @brief flags for toggling whether or not an event should be processed */
typedef RGFW_ENUM(u32, RGFW_eventFlag) {
    RGFW_keyPressedFlag = RGFW_BIT(RGFW_keyPressed),
    RGFW_keyReleasedFlag = RGFW_BIT(RGFW_keyReleased),
    RGFW_keyCharFlag = RGFW_BIT(RGFW_keyChar),
    RGFW_mouseScrollFlag = RGFW_BIT(RGFW_mouseScroll),
    RGFW_mouseButtonPressedFlag = RGFW_BIT(RGFW_mouseButtonPressed),
    RGFW_mouseButtonReleasedFlag = RGFW_BIT(RGFW_mouseButtonReleased),
    RGFW_mouseMotionFlag = RGFW_BIT(RGFW_mouseMotion),
    RGFW_mouseRawMotionFlag = RGFW_BIT(RGFW_mouseRawMotion),
    RGFW_mouseEnterFlag = RGFW_BIT(RGFW_mouseEnter),
    RGFW_mouseLeaveFlag = RGFW_BIT(RGFW_mouseLeave),
    RGFW_windowMovedFlag = RGFW_BIT(RGFW_windowMoved),
    RGFW_windowResizedFlag = RGFW_BIT(RGFW_windowResized),
    RGFW_windowFocusInFlag = RGFW_BIT(RGFW_windowFocusIn),
    RGFW_windowFocusOutFlag = RGFW_BIT(RGFW_windowFocusOut),
    RGFW_windowRefreshFlag = RGFW_BIT(RGFW_windowRefresh),
    RGFW_windowMaximizedFlag = RGFW_BIT(RGFW_windowMaximized),
    RGFW_windowMinimizedFlag = RGFW_BIT(RGFW_windowMinimized),
    RGFW_windowRestoredFlag = RGFW_BIT(RGFW_windowRestored),
    RGFW_scaleUpdatedFlag = RGFW_BIT(RGFW_scaleUpdated),
    RGFW_windowCloseFlag = RGFW_BIT(RGFW_windowClose),
    RGFW_dataDropFlag = RGFW_BIT(RGFW_dataDrop),
    RGFW_dataDragFlag = RGFW_BIT(RGFW_dataDrag),
	RGFW_monitorConnectedFlag = RGFW_BIT(RGFW_monitorConnected),
	RGFW_monitorDisconnectedFlag = RGFW_BIT(RGFW_monitorDisconnected),
    RGFW_mousePosChangedFlag = RGFW_mouseMotionFlag, /* alias for RGFW_mouseMotionFlag (may be deleted at some point) */

    RGFW_keyEventsFlag = RGFW_keyPressedFlag | RGFW_keyReleasedFlag | RGFW_keyCharFlag,
    RGFW_mouseEventsFlag = RGFW_mouseButtonPressedFlag | RGFW_mouseButtonReleasedFlag | RGFW_mouseMotionFlag | RGFW_mouseEnterFlag | RGFW_mouseLeaveFlag | RGFW_mouseScrollFlag | RGFW_mouseRawMotionFlag,
    RGFW_windowEventsFlag = RGFW_windowMovedFlag | RGFW_windowResizedFlag | RGFW_windowRefreshFlag | RGFW_windowMaximizedFlag | RGFW_windowMinimizedFlag | RGFW_windowRestoredFlag | RGFW_scaleUpdatedFlag,
    RGFW_windowFocusEventsFlag = RGFW_windowFocusInFlag | RGFW_windowFocusOutFlag,
    RGFW_dataDragDropEventsFlag = RGFW_dataDropFlag | RGFW_dataDragFlag,
	RGFW_monitorEventsFlag = RGFW_monitorConnectedFlag | RGFW_monitorDisconnectedFlag,
    RGFW_allEventFlags = RGFW_keyEventsFlag | RGFW_mouseEventsFlag | RGFW_windowEventsFlag | RGFW_windowFocusEventsFlag | RGFW_dataDragDropEventsFlag | RGFW_windowCloseFlag | RGFW_monitorEventsFlag
};

/*! Event structure(s) and union for checking/getting events */

/*! @brief common event data across all events */
typedef struct RGFW_commonEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
} RGFW_commonEvent;

/*! @brief event data for all focus events */
typedef struct RGFW_windowFocusEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	RGFW_bool state; /*!< wether or not the window is in focus or not */
} RGFW_windowFocusEvent;

/*! @brief event data for any mouse button event (press/release) */
typedef struct RGFW_mouseButtonEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	RGFW_mouseButton value; /* !< which mouse button was pressed */
	RGFW_bool state; /*!< if the button was pressed or released */
} RGFW_mouseButtonEvent;

/*! @brief event data for any mouse scroll or raw motion event */
typedef struct RGFW_mouseDeltaEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	float x, y; /*!< the raw mouse scroll or motion delta value */
} RGFW_mouseDeltaEvent;

/*! @brief event data for a mouse position event (RGFW_mouseMotion) */
typedef struct RGFW_mouseMotionEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	i32 x, y; /*!< mouse x, y of event (or drop point) */
	RGFW_bool inWindow; /*!< if the mouse is in the window or not */
} RGFW_mouseMotionEvent;

/*! @brief event data for a key press/release event */
typedef struct RGFW_keyEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	RGFW_key value; /*!< the physical key of the event, refers to where key is physically */
	RGFW_bool repeat; /*!< key press event repeated (the key is being held) */
	RGFW_keymod mod; /*!< state of the key modifier state */
	RGFW_bool state; /*!< if the key was pressed or released */
} RGFW_keyEvent;

/*! @brief event data for a key character event */
typedef struct RGFW_keyCharEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	u32 value; /*!< the unicode value of the key */
} RGFW_keyCharEvent;

/*! @brief event data for any data drop event */
typedef struct RGFW_dataDropEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	const RGFW_dataDropNode* value;
} RGFW_dataDropEvent;

/*! @brief event data for any data drag event */
typedef struct RGFW_dataDragEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	i32 x, y; /*!< mouse x, y of event (or drop point) */
	RGFW_dndActionType action; /*!< the type of drag action, e.g. enter, leave, move */
	RGFW_dataTransferType dataType; /*!< the type of data being dragged*/
} RGFW_dataDragEvent;

/*! @brief event data for when the window scale (DPI) is updated */
typedef struct RGFW_scaleUpdatedEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	float x, y; /*!< DPI scaling */
} RGFW_scaleUpdatedEvent;

/*! @brief event data for when a monitor is connected, disconnected or updated */
typedef struct RGFW_monitorEvent {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_window* win; /*!< the window this event applies to (for event queue events) */
	const RGFW_monitor* monitor; /*!< the monitor that this event applies to */
	RGFW_bool state; /*!< if the monitor is connected or disconnected */
} RGFW_monitorEvent;

/*! @breif event data for when the window is updated, moved, resized or refreshed */
typedef struct RGFW_windowUpdateEvent {
	RGFW_eventType type; /*!< the specific event type */
	RGFW_window* win; /*!< the window that was updated */
	i32 x; /*!< the new window x OR the x of the rectanglular refresh area */
	i32 y; /*!< the new window y OR the y of the rectanglular refresh area */
	i32 w; /*!< the new window width OR the width of the rectanglular refresh area */
	i32 h; /*!< the new window height OR the height of the rectanglular refresh area */
} RGFW_windowUpdateEvent;

/*! @brief union for all of the event stucture types */
typedef union RGFW_event {
	RGFW_eventType type; /*!< which event has been sent?*/
	RGFW_commonEvent common; /*!< common event data (e.g.) type and win */
	RGFW_windowFocusEvent focus; /*!< event data  for focus in/out events */
	RGFW_windowUpdateEvent update; /*!< data for window update/move/resize/refresh events */
	RGFW_mouseButtonEvent button; /*!< data for a button press/release */
	RGFW_mouseDeltaEvent delta; /*!< data for a mouse scroll or raw motion */
	RGFW_mouseMotionEvent mouse; /*!< data for mouse motion events */
	RGFW_keyEvent key; /*!< data for key press/release/hold events */
	RGFW_keyCharEvent keyChar; /*!< data for key character events */
	RGFW_dataDropEvent drop; /*!< data dropping events */
	RGFW_dataDragEvent drag; /*!< data for data dragging events */
	RGFW_scaleUpdatedEvent scale; /*!< data for dpi scaling update events */
	RGFW_monitorEvent monitor; /*!< data for monitor events */
} RGFW_event;

/*!
	@!brief codes for for RGFW_the code is stupid and C++ waitForEvent
	waitMS -> Allows the function to keep checking for events even after there are no more events
			  if waitMS == 0, the loop will not wait for events
			  if waitMS > 0, the loop will wait that many miliseconds after there are no more events until it returns
			  if waitMS == -1 or waitMS == the max size of an unsigned 32-bit int, the loop will not return until it gets another event
*/
typedef RGFW_ENUM(i32, RGFW_eventWait) {
	RGFW_eventNoWait = 0,
	RGFW_eventWaitNext = -1
};

/*! @brief generic event callback function type */
typedef void (*RGFW_genericFunc)(const RGFW_event* e);

/*! brief structure that holds an array to callback data*/
typedef struct RGFW_callbacks {
	RGFW_genericFunc arr[RGFW_eventCount]; /*!< an array of all the callbacks */
} RGFW_callbacks;

typedef RGFW_ENUM(u8, RGFW_fullscreenMode) {
	RGFW_fullscreenNone,
	/*!< borderless/windowed fullscreen | the window changes it's size to match the monitor's current mode
										   the window is not hidden and maintains it's size when it is unfocused */
	RGFW_fullscreenBorderless, /*!< borderless/windowed fullscreen */
	/*!< exclusive fullscreen | the monitor's mode tries to change to match the window's size.
								The original mode is toggled when the window goes in and out of focus and
								the window is hidden when it is not in focus */
	RGFW_fullscreenExclusive, /*!< exclusive fullscreen */
};

/*! @brief optional bitwise arguments for making a windows, these can be OR'd together */
typedef RGFW_ENUM(u32, RGFW_windowFlags) {
	RGFW_windowNoBorder = RGFW_BIT(0), /*!< the window doesn't have a border / frame / decor */
	RGFW_windowNoResize = RGFW_BIT(1), /*!< the window cannot be resized by the user */
	RGFW_windowAllowDND = RGFW_BIT(2), /*!< the window supports drag and drop */
	RGFW_windowHideMouse = RGFW_BIT(3), /*! the window should hide the mouse (can be toggled later on using `RGFW_window_showMouse`) */
	RGFW_windowFullscreenExclusive = RGFW_BIT(4), /*!< the window is exclusive fullscreen by default */
	RGFW_windowTranslucent = RGFW_BIT(5), /*!< the window is translucent (only properly works on X11 and MacOS, although it's meant for for windows) */
	RGFW_windowTransparent = RGFW_windowTranslucent,  /*!< the window is translucent (only properly works on X11 and MacOS, although it's meant for for windows) */
	RGFW_windowCenter = RGFW_BIT(6), /*! center the window on the screen */
	RGFW_windowRawMouse = RGFW_BIT(7), /*!< use raw mouse mouse on window creation */
	RGFW_windowScaleToMonitor = RGFW_BIT(8), /*! scale the window to the screen */
	RGFW_windowHide = RGFW_BIT(9), /*! the window is hidden */
	RGFW_windowMaximize = RGFW_BIT(10), /*!< maximize the window on creation */
	RGFW_windowCenterCursor = RGFW_BIT(11), /*!< center the cursor to the window on creation */
	RGFW_windowFloating = RGFW_BIT(12), /*!< create a floating window */
	RGFW_windowFocusOnShow = RGFW_BIT(13), /*!< focus the window when it's shown */
	RGFW_windowMinimize = RGFW_BIT(14), /*!< focus the window when it's shown */
	RGFW_windowFocus = RGFW_BIT(15), /*!< if the window is in focus */
	RGFW_windowCaptureMouse = RGFW_BIT(16), /*!< capture the mouse mouse mouse on window creation */
	RGFW_windowOpenGL = RGFW_BIT(17), /*!< create an OpenGL context (you can also do this manually with RGFW_window_createContext_OpenGL) */
	RGFW_windowEGL = RGFW_BIT(18), /*!< create an EGL context (you can also do this manually with RGFW_window_createContext_EGL) */
	RGFW_windowFullscreenBorderless = RGFW_BIT(19), /*!< the window is borderless fullscreen by default */
	RGFW_windowNoPosition = RGFW_BIT(20), /*!< the OS / window manager chooses the initial window position */
	RGFW_windowCaptureRawMouse = RGFW_windowCaptureMouse | RGFW_windowRawMouse
};

/*! @brief OS window chrome (decorations) — which frame elements the
   window manager should draw. Positive mask: set bits ENABLE the
   element. RGFW_chromeDecor is every decoration except the taskbar
   button; RGFW_chromeAll includes it. A window with no decor bits set
   is fully chromeless (what RGFW_windowNoBorder means). */
typedef RGFW_ENUM(u32, RGFW_chrome) {
	RGFW_chromeFrame    = RGFW_BIT(0), /*!< sizing border / thick frame */
	RGFW_chromeCaption  = RGFW_BIT(1), /*!< title bar                  */
	RGFW_chromeMinimize = RGFW_BIT(2), /*!< minimize button            */
	RGFW_chromeMaximize = RGFW_BIT(3), /*!< maximize button            */
	RGFW_chromeClose    = RGFW_BIT(4), /*!< close button               */
	RGFW_chromeTaskbar  = RGFW_BIT(5), /*!< taskbar button             */
	RGFW_chromeDecor    = RGFW_chromeFrame | RGFW_chromeCaption |
	                      RGFW_chromeMinimize | RGFW_chromeMaximize |
	                      RGFW_chromeClose,
	RGFW_chromeAll      = RGFW_chromeDecor | RGFW_chromeTaskbar
};

/*! @brief the types of icon to set */
typedef RGFW_ENUM(u8, RGFW_icon) {
	RGFW_iconTaskbar = RGFW_BIT(0),
	RGFW_iconWindow = RGFW_BIT(1),
	RGFW_iconBoth = RGFW_iconTaskbar | RGFW_iconWindow
};

/*! @brief standard mouse icons */
typedef RGFW_ENUM(u8, RGFW_mouseIcon) {
	RGFW_mouseNormal = 0,
	RGFW_mouseArrow,
	RGFW_mouseIbeam,
	RGFW_mouseText = RGFW_mouseIbeam,
	RGFW_mouseCrosshair,
	RGFW_mousePointingHand,
	RGFW_mouseResizeEW,
	RGFW_mouseResizeNS,
	RGFW_mouseResizeNWSE,
	RGFW_mouseResizeNESW,
	RGFW_mouseResizeNW,
	RGFW_mouseResizeN,
	RGFW_mouseResizeNE,
	RGFW_mouseResizeE,
	RGFW_mouseResizeSE,
	RGFW_mouseResizeS,
	RGFW_mouseResizeSW,
	RGFW_mouseResizeW,
	RGFW_mouseResizeAll,
	RGFW_mouseNotAllowed,
	RGFW_mouseWait,
	RGFW_mouseProgress,
	RGFW_mouseIconCount,
    RGFW_mouseIconFinal = 16 /* padding for alignment */
};

/*! @breif flash request type */
typedef RGFW_ENUM(u8, RGFW_flashRequest) {
	RGFW_flashCancel = 0,
	RGFW_flashBriefly,
	RGFW_flashUntilFocused
};

/*! @brief the type of debug message */
typedef RGFW_ENUM(u8, RGFW_debugType) {
	RGFW_typeError = 0, RGFW_typeWarning, RGFW_typeInfo
};

/*! @brief error codes for known failure types */
typedef RGFW_ENUM(u8, RGFW_errorCode) {
	RGFW_noError = 0, /*!< no error */
	RGFW_errOutOfMemory,
	RGFW_errOpenGLContext, RGFW_errEGLContext, /*!< error with the OpenGL context */
	RGFW_errWayland, RGFW_errX11,
	RGFW_errDirectXContext,
	RGFW_errIOKit,
	RGFW_errClipboard,
	RGFW_errFailedFuncLoad,
	RGFW_errBuffer,
	RGFW_errMetal,
	RGFW_errObjcRuntime,
	RGFW_errPlatform,
	RGFW_errEventQueue,
	RGFW_errNoInit,
	RGFW_infoWindow, RGFW_infoBuffer, RGFW_infoGlobal, RGFW_infoOpenGL,
	RGFW_warningWayland, RGFW_warningOpenGL
};

/*! @brief data for debug messages */
typedef struct RGFW_debugInfo {
	RGFW_debugType type; /*!< the type of message */
	RGFW_errorCode code; /*!< the code for the specific type of debug message */
	const char* msg; /*!< string message */
} RGFW_debugInfo;

/*! @brief callback function type for debug messags */
typedef void (* RGFW_debugFunc)(const RGFW_debugInfo* info);

/*! @brief function pointer equivalent of void* */
typedef void (*RGFW_proc)(void);

#if defined(RGFW_OPENGL) || defined(RGFW_EGL)

/*! @brief abstract structure for interfacing with the underlying OpenGL API */
typedef struct RGFW_glContext RGFW_glContext;

/*! @brief abstract structure for interfacing with the underlying EGL API */
typedef struct RGFW_eglContext RGFW_eglContext;

/*! values for the releaseBehavior hint */
typedef RGFW_ENUM(i32, RGFW_glReleaseBehavior)   {
	RGFW_glReleaseFlush = 0, /*!< flush the pipeline will be flushed when the context is release */
	RGFW_glReleaseNone /*!< do nothing on release */
};

/*! values for the profile hint */
typedef RGFW_ENUM(i32, RGFW_glProfile)  {
	RGFW_glCore = 0, /*!< the core OpenGL version, e.g. just support for that version */
	RGFW_glForwardCompatibility, /*!< only compatibility for newer versions of OpenGL as well as the requested version */
	RGFW_glCompatibility, /*!< allow compatibility for older versions of OpenGL as well as the requested version */
	RGFW_glES, /*!< use OpenGL ES */
	RGFW_glWeb /*!< use WebGL version (otherwise the version is changed to match it's GLES equivalent) */
};

/*! values for the renderer hint */
typedef RGFW_ENUM(i32, RGFW_glRenderer)  {
	RGFW_glAccelerated = 0, /*!< hardware accelerated (GPU) */
	RGFW_glSoftware /*!< software rendered (CPU) */
};

/*! OpenGL initalization hints */
typedef struct RGFW_glHints {
	i32 stencil;  /*!< set stencil buffer bit size (0 by default) */
	i32 samples; /*!< set number of sample buffers (0 by default) */
	i32 stereo; /*!< hint the context to use stereoscopic frame buffers for 3D (false by default) */
	i32 auxBuffers; /*!< number of aux buffers (0 by default) */
	i32 doubleBuffer; /*!< request double buffering (true by default) */
	i32 red, green, blue, alpha; /*!< set color bit sizes (all 8 by default) */
	i32 depth; /*!< set depth buffer bit size (24 by default) */
	i32 accumRed, accumGreen, accumBlue, accumAlpha; /*!< set accumulated RGBA bit sizes (all 0 by default) */
	RGFW_bool sRGB; /*!< request sRGA format (false by default) */
	RGFW_bool robustness; /*!< request a "robust" (as in memory-safe) context (false by default). For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/EXT/EXT_robustness.txt */
	RGFW_bool debug; /*!< request OpenGL debugging (false by default). */
	RGFW_bool noError; /*!< request no OpenGL errors (false by default). This causes OpenGL errors to be undefined behavior. For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_no_error.txt */
	RGFW_glReleaseBehavior releaseBehavior; /*!< hint how the OpenGL driver should behave when changing contexts (RGFW_glReleaseNone by default). For more information check the overview section: https://registry.khronos.org/OpenGL/extensions/KHR/KHR_context_flush_control.txt */
	RGFW_glProfile profile; /*!< set OpenGL API profile (RGFW_glCore by default) */
	i32 major, minor;  /*!< set the OpenGL API profile version (by default RGFW_glMajor is 1, RGFW_glMinor is 0) */
	RGFW_glContext* share; /*!< Share this OpenGL context with newly created OpenGL contexts; defaults to NULL. */
	RGFW_eglContext* shareEGL; /*!< Share this EGL context with newly created OpenGL contexts; defaults to NULL. */
	RGFW_glRenderer renderer; /*!< renderer to use e.g. accelerated or software defaults to accelerated */
} RGFW_glHints;

#endif /* RGFW_OPENGL */

/**!
 * @brief Allocates memory using the allocator defined by RGFW_ALLOC at compile time.
 * @param size The size (in bytes) of the memory block to allocate.
 * @return A pointer to the allocated memory block.
*/
RGFWDEF void* RGFW_alloc(size_t size);

/**!
 * @brief Frees memory using the deallocator defined by RGFW_FREE at compile time.
 * @param ptr A pointer to the memory block to free.
*/
RGFWDEF void RGFW_free(void* ptr);

/**!
 * @brief Retrieves the size of the RGFW_info structure.
 * @return The size (in bytes) of RGFW_info.
*/
RGFWDEF size_t RGFW_sizeofInfo(void);

/**!
 * @brief Initializes the RGFW library internally.
 * @param className The class name for the application.
 * @param flags The initialization flags.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
*/
RGFWDEF i32 RGFW_init(const char* className, RGFW_initFlags flags);

/**!
 * @brief Deinitializes the current instance of the RGFW library.
*/
RGFWDEF void RGFW_deinit(void);

/**!
 * @brief Initializes RGFW using a user-provided RGFW_info structure.
 * @param info A pointer to an RGFW_info structure to be used for initialization.
 * @return  0 on success, a negative number error error on failure and a positive number for a warning.
*/
RGFWDEF i32 RGFW_init_ptr(const char* className, RGFW_initFlags flags, RGFW_info* info);

/**!
 * @brief Deinitializes a specific RGFW instance stored in the provided RGFW_info pointer.
 * @param info A pointer to the RGFW_info structure representing the instance to deinitialize.
*/
RGFWDEF void RGFW_deinit_ptr(RGFW_info* info);

/**!
 * @brief Sets the global RGFW_info structure pointer.
 * @param info A pointer to the RGFW_info structure to set.
*/
RGFWDEF void RGFW_setInfo(RGFW_info* info);

/**!
 * @brief Retrieves the global RGFW_info structure pointer.
 * @return A pointer to the current RGFW_info structure.
*/
RGFWDEF RGFW_info* RGFW_getInfo(void);


/**!
 * @brief Returns the size (in bytes) of the RGFW_window structure.
 * @return The size of the RGFW_window structure.
*/
RGFWDEF size_t RGFW_sizeofWindow(void);

/**!
 * @brief Returns the size (in bytes) of the RGFW_window_src structure.
 * @return The size of the RGFW_window_src structure.
*/
RGFWDEF size_t RGFW_sizeofWindowSrc(void);

/**!
 * @brief Checks if Wayland is currently being used.
 * @return RGFW_TRUE if using Wayland, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_usingWayland(void);

/**!
 * @brief Retrieves the current Cocoa layer (macOS only).
 * @return A pointer to the Cocoa layer, or NULL if the platform is not in use.
*/
RGFWDEF void* RGFW_getLayer_OSX(void);

/**!
 * @brief Retrieves the current X11 display connection.
 * @return A pointer to the X11 display, or NULL if the platform is not in use.
*/
RGFWDEF void* RGFW_getDisplay_X11(void);

/**!
 * @brief Retrieves the current Wayland display connection.
 * @return A pointer to the Wayland display (`struct wl_display*`), or NULL if the platform is not in use.
*/
RGFWDEF struct wl_display* RGFW_getDisplay_Wayland(void);

/**!
 * @brief (macOS only) Changes the current working directory to the application’s resource folder.
*/
RGFWDEF void RGFW_moveToMacOSResourceDir(void);

/*! copy image to another image, respecting each image's format */
RGFWDEF void RGFW_copyImageData(u8* dest_data, i32 w, i32 h, RGFW_format dest_format, u8* src_data, RGFW_format src_format, RGFW_convertImageDataFunc func);

/**!
 * @brief Returns the size (in bytes) of the RGFW_nativeImage structure.
 * @return The size of the RGFW_nativeImage structure.
*/
RGFWDEF size_t RGFW_sizeofNativeImage(void);

/**!
 * @brief Returns the size (in bytes) of the RGFW_surface structure.
 * @return The size of the RGFW_surface structure.
*/
RGFWDEF size_t RGFW_sizeofSurface(void);

/**!
 * @brief Returns the native format type for the system
 * @return the native format type for the system as a RGFW_format enum value
*/
RGFWDEF RGFW_format RGFW_nativeFormat(void);

/**!
 * @brief Creates a new surface from raw pixel data.
 * @param data A pointer to the pixel data buffer.
 * @param w The width of the surface in pixels.
 * @param h The height of the surface in pixels.
 * @param format The pixel format of the data.
 * @return A pointer to the newly created RGFW_surface.
 *
 * NOTE: when you create a surface using RGFW_createSurface / ptr, on X11 it uses the root window's visual
 * this means it may fail to render on any other window if the visual does not match
 * RGFW_window_createSurface and RGFW_window_createSurfacePtr exist only for X11 to address this issues
 * Of course, you can also manually set the root window with RGFW_setRootWindow
*/
RGFWDEF RGFW_surface* RGFW_createSurface(u8* data, i32 w, i32 h, RGFW_format format);

/**!
 * @brief Creates a surface using a pre-allocated RGFW_surface structure.
 * @param data A pointer to the pixel data buffer.
 * @param w The width of the surface in pixels.
 * @param h The height of the surface in pixels.
 * @param format The pixel format of the data.
 * @param surface A pointer to a pre-allocated RGFW_surface structure.
 * @return RGFW_TRUE if successful, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_createSurfacePtr(u8* data, i32 w, i32 h, RGFW_format format, RGFW_surface* surface);

/**!
 * @brief Retrieves the native image associated with a surface.
 * @param surface A pointer to the RGFW_surface.
 * @return A pointer to the native RGFW_nativeImage associated with the surface.
*/
RGFWDEF RGFW_nativeImage* RGFW_surface_getNativeImage(RGFW_surface* surface);

/**!
 * @brief Frees the surface pointer and any buffers used for software rendering.
 * @param surface A pointer to the RGFW_surface to free.
*/
RGFWDEF void RGFW_surface_free(RGFW_surface* surface);

/**!
 * @brief Frees only the internal buffers used for software rendering, leaving the surface struct intact.
 * @param surface A pointer to the RGFW_surface whose buffers should be freed.
*/
RGFWDEF void RGFW_surface_freePtr(RGFW_surface* surface);


/**!
 * @brief create a mouse icon from bitmap data (similar to RGFW_window_setIcon).
 * @param data A pointer to the bitmap pixel data.
 * @param w The width of the mouse icon in pixels.
 * @param h The height of the mouse icon in pixels.
 * @param format The pixel format of the data.
 * @return A pointer to the newly loaded RGFW_mouse structure.
 *
 * @note The icon is not resized by default.
*/
RGFWDEF RGFW_mouse* RGFW_createMouse(u8* data, i32 w, i32 h, RGFW_format format);

/**!
 * @brief create a standard mouse icon
 * @param mouse The standard cursor type (see RGFW_mouseIcon enum).
 * @return A pointer to the newly loaded RGFW_mouse structure.
*/
RGFWDEF RGFW_mouse* RGFW_createMouseStandard(RGFW_mouseIcon mouse);

/**!
 * @brief Frees the data associated with an RGFW_mouse structure.
 * @param mouse A pointer to the RGFW_mouse to free.
*/
RGFWDEF void RGFW_freeMouse(RGFW_mouse* mouse);

/**!
 * @brief Get an allocated array of the supported modes of a monitor
 * @param monitor the source monitor object
 * @param count [OUTPUT] the count of the array
 * @return the allocated array of supported modes
*/
RGFWDEF RGFW_monitorMode* RGFW_monitor_getModes(RGFW_monitor* monitor, size_t* count);

/**!
 * @brief Free RGFW allocated modes array
 * @param monitor the source monitor object
 * @param modes a pointer to an allocated array of modes
*/
RGFWDEF void RGFW_freeModes(RGFW_monitorMode* modes);

/**!
 * @brief Get the supported modes of a monitor using a pre-allocated array
 * @param monitor the source monitor object
 * @param modes [OUTPUT] a pointer to an allocated array of modes
 * @return the number of (possible) modes, if [modes == NULL] the possible nodes *may* be less than the actual modes
*/
RGFWDEF size_t RGFW_monitor_getModesPtr(RGFW_monitor* monitor, RGFW_monitorMode** modes);

/**!
 * @brief find the closest monitor mode based on the give mode with size being the highest priority, format being the second and refreshrate being the third.
 * @param monitor the source monitor object
 * @param mode user filled mode to use for comparison
 * @param modes [OUTPUT] a pointer to be filled with the output closest monitor
 * @return returns true if a suitable monitor was found and false if no suitable monitor was found at all
*/

RGFWDEF RGFW_bool RGFW_monitor_findClosestMode(RGFW_monitor* monitor, RGFW_monitorMode* mode, RGFW_monitorMode* closest);

/**!
 * @brief Get the allocated gamma ramp
 * @param monitor the source monitor object
*/
RGFWDEF RGFW_gammaRamp* RGFW_monitor_getGammaRamp(RGFW_monitor* monitor);

/**!
 * @brief Free the gamma ramp allocated by RGFW
 * @param allocated gamma ramp
*/
RGFWDEF void RGFW_freeGammaRamp(RGFW_gammaRamp* ramp);

/**!
 * @brief Get the monitor's gamma ramp using a pre-allocated struct with allocated data
 * @param monitor the source monitor object
 * @param ramp [OUTPUT] a pointer to an allocated gamma ramp (can be NULL to just get the count)
 * @return the count of the gamma ramp
*/
RGFWDEF size_t RGFW_monitor_getGammaRampPtr(RGFW_monitor* monitor, RGFW_gammaRamp* ramp);

/**!
 * @brief Set the monitor's gamma ramp using a pre-allocated struct with allocated data
 * @param monitor the source monitor object
 * @param ramp a pointer to an allocated gamma ramp
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_setGammaRamp(RGFW_monitor* monitor, RGFW_gammaRamp* ramp);

/**!
 * @brief Create and set the monitor's gamma ramp with a base gamma exponent
 * @param monitor the source monitor object
 * @param the gamma exponent
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_setGamma(RGFW_monitor* monitor, float gamma);

/**!
 * @brief Create and set the monitor's gamma ramp with a base gamma exponent using a pre-allocated array
 * @param monitor the source monitor object
 * @param gamma the gamma exponent
 * @param pre-allocated gammaramp channel
 * @param count the length of the allocated channel array
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_setGammaPtr(RGFW_monitor* monitor, float gamma, u16* ptr, size_t count);

/**!
 * @brief Get the workarea of a monitor, meaning the parts not occupied by OS graphics (i.e. the taskbar)
 * @param monitor the source monitor object
 * @param x [OUTPUT] the x pos of the workarea
 * @param y [OUTPUT] the y pos of the workarea
 * @param w [OUTPUT] the width of the workarea
 * @param h [OUTPUT] the height of the workarea
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_getWorkarea(RGFW_monitor* monitor, i32* x, i32* y, i32* width, i32* height);

/**!
 * @brief Get the position of a monitor (the same as monitor.x / monitor.y)
 * @param x [OUTPUT] the x position of the monitor
 * @param y [OUTPUT] the y position of the monitor
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_getPosition(RGFW_monitor* monitor, i32* x, i32* y);

/**!
 * @brief Get the name of a monitor (the same as monitor.name)
 * @return the cstring of the monitor's name
*/
RGFWDEF const char* RGFW_monitor_getName(RGFW_monitor* monitor);

/**!
 * @brief Get the scale of a monitor (the same as monitor.scaleX / monitor.scaleY)
 * @param monitor the source monitor object
 * @param x [OUTPUT] the x scale of the monitor
 * @param y [OUTPUT] the y scale of the monitor
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_getScale(RGFW_monitor* monitor, float* x, float* y);

/**!
 * @brief Get the physical size of a monitor (the same as monitor.physW / monitor.physH)
 * @param monitor the source monitor object
 * @param w [OUTPUT] the physical width of the monitor
 * @param h [OUTPUT] the physical height of the monitor
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_getPhysicalSize(RGFW_monitor* monitor, float* w, float* h);

/**!
 * @brief Set the user pointer of a monitor (the same as monitor.userPtr = userPtr)
 * @param monitor the source monitor object
 * @param userPtr the new user pointer for the monitor
*/
RGFWDEF void RGFW_monitor_setUserPtr(RGFW_monitor* monitor, void* userPtr);

/**!
 * @brief Get the user pointer of a monitor (the same as monitor.userPtr)
 * @param monitor the source monitor object
 * @return the user pointer of the monitor
*/
RGFWDEF void* RGFW_monitor_getUserPtr(RGFW_monitor* monitor);

/**!
 * @brief Get the mode of a monitor (the same as monitor.mode)
 * @param monitor the source monitor object
 * @param mode [OUTPUT] current mode the monitor
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_monitor_getMode(RGFW_monitor* monitor, RGFW_monitorMode* mode);

/**!
 * @brief Poll and check for monitor updates (this is called internally on monitor update events and RGFW_init)
*/
RGFWDEF void RGFW_pollMonitors(void);

/**!
 * @brief free all leftlover monitor data (this is called internally RGFW_deinit)
*/
RGFWDEF void RGFW_freeMonitors(void);

/**!
 * @brief Allocates and returns an array of all available monitors.
 * @param len [OUTPUT] A pointer to store the number of monitors found.
 * @return An allocated array of pointers to RGFW_monitor structures that must be freed.
*/
RGFWDEF RGFW_monitor** RGFW_getMonitors(size_t* len);

/**!
 * @brief fills a pre-allocated array with available monitors.
 * @param maximum number of monitors that the passed [monitors] buffer supports, can be zero to get the length alone
 * @param pre-allocated buffer of monitors, can be NULL to get the length alone
 * @param len [OUTPUT] A pointer to store the number of monitors found, if max is not zero and monitors is not NULL, length will be set to max.
 * @return An array of pointers to RGFW_monitor structures or NULL if the function failed.
*/
RGFWDEF RGFW_bool RGFW_getMonitorsPtr(size_t max, RGFW_monitor** monitors, size_t* len);

/**!
 * @brief Retrieves the primary monitor.
 * @return A pointer to the RGFW_monitor structure representing the primary monitor.
*/
RGFWDEF RGFW_monitor* RGFW_getPrimaryMonitor(void);

/**!
 * @brief Requests the display mode for a monitor (based on what attributes are directly requested).
 * @param mon The monitor to apply the mode change to.
 * @param mode The desired RGFW_monitorMode.
 * @param request The RGFW_modeRequest describing how to handle the mode change.
 * @return RGFW_TRUE if the mode was successfully applied, otherwise RGFW_FALSE.
*/
RGFWDEF RGFW_bool RGFW_monitor_requestMode(RGFW_monitor* mon, RGFW_monitorMode* mode, RGFW_modeRequest request);

/**!
 * @brief Sets a specific display mode for a monitor directly.
 * @param mon The monitor to apply the mode change to.
 * @param mode The desired RGFW_monitorMode.
 * @param request The RGFW_modeRequest describing how to handle the mode change.
 * @return RGFW_TRUE if the mode was successfully applied, otherwise RGFW_FALSE.
*/
RGFWDEF RGFW_bool RGFW_monitor_setMode(RGFW_monitor* mon, RGFW_monitorMode* mode);

/**!
 * @brief Compares two monitor modes to check if they are equivalent.
 * @param mon The first monitor mode.
 * @param mon2 The second monitor mode.
 * @param request The RGFW_modeRequest that defines the comparison parameters.
 * @return RGFW_TRUE if both modes are equivalent, otherwise RGFW_FALSE.
*/
RGFWDEF RGFW_bool RGFW_monitorModeCompare(RGFW_monitorMode* mon, RGFW_monitorMode* mon2, RGFW_modeRequest request);

/**!
 * @brief Scales a monitor’s mode to match a window’s size.
 * @param mon The monitor to be scaled.
 * @param win The window whose size should be used as a reference.
 * @return RGFW_TRUE if the scaling was successful, otherwise RGFW_FALSE.
*/
RGFWDEF RGFW_bool RGFW_monitor_scaleToWindow(RGFW_monitor* mon, struct RGFW_window* win);

 /**!
 * @brief set (enable or disable) raw mouse mode globally
 * @param the boolean state of raw mouse mode
 *
*/
RGFWDEF void RGFW_setRawMouseMode(RGFW_bool state);

/**!
 * @brief toggles building the drag-and-drop (DND) linked list
 * @param allow RGFW_TRUE to allow DND building, RGFW_FALSE to disable
 * @note this is for state checking, the list is created by default if you are using the event queue
*/
RGFWDEF void RGFW_setBuildDND(RGFW_bool allow);

/**!
* @brief sleep until RGFW gets an event or the timer ends (defined by OS)
* @param waitMS how long to wait for the next event (in miliseconds)
*/
RGFWDEF void RGFW_waitForEvent(i32 waitMS);

/**!
* @brief Set if events should be queued or not (enabled by default if the event queue is checked)
* @param queue boolean value if RGFW should queue events or not
*/
RGFWDEF void RGFW_setQueueEvents(RGFW_bool queue);

/**!
 * @brief Sets the callback function for the event.
 * @param the event type for the callback
 * @param func The function to be called when the event is triggered.
 * @return The previously set callback function, if any.
*/
RGFWDEF RGFW_genericFunc RGFW_setEventCallback(RGFW_eventType type, RGFW_genericFunc func);

/**!
 * @brief Sets the callback function for two continuous events.
 * @param func The function to be called when the event is triggered.
 * @param [OUTPUT] The previously set callback function for the first event, if any.
 * @param [OUTPUT] The previously set callback function for the second event, if any.
*/
RGFWDEF void RGFW_setDualEventCallback(RGFW_eventType type, RGFW_genericFunc func, RGFW_genericFunc* first, RGFW_genericFunc* second);

/**!
 * @brief Sets the callback function for all events.
 * @param func The function to be called when the event is triggered.
 * @param [OUTPUT] a structure that holds an array of all the event callbacks
*/
RGFWDEF void RGFW_setAllEventCallbacks(RGFW_genericFunc func, RGFW_callbacks* callbacks);

/**!
* @brief check all the events until there are none left and updates window structure attributes
*/
RGFWDEF void RGFW_pollEvents(void);

/**!
* @brief check all the events until there are none left and updates window structure attributes
* queues events if the queue is checked and/or requested
*/
RGFWDEF void RGFW_stopCheckEvents(void);

/**!
 * @brief polls and pops the next event
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return RGFW_TRUE if an event was found, RGFW_FALSE otherwise
 *
 * NOTE: Using this function without a loop may cause event lag.
 * For multi-threaded systems, use RGFW_pollEvents combined with RGFW_checkQueuedEvent.
 *
 * Example:
 * RGFW_event event;
 * while (RGFW_checkEvent(win, &event)) {
 *     // handle event
 * }
*/
RGFWDEF RGFW_bool RGFW_checkEvent(RGFW_event* event);

/**!
 * @brief pops the first queued event
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return RGFW_TRUE if an event was found, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_checkQueuedEvent(RGFW_event* event);

/** * @defgroup Input
* @{ */

/**!
 * @brief returns true if the key is pressed during the current frame
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is pressed or not
*/
RGFWDEF RGFW_bool RGFW_isKeyPressed(RGFW_key key);

/**!
 * @brief returns true if the key was released during the current frame
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is released or not
*/
RGFWDEF RGFW_bool RGFW_isKeyReleased(RGFW_key key);

/**!
 * @brief returns true if the key is down
 * @param key the key code of the key you want to check
 * @return The boolean value if the key is down or not
*/
RGFWDEF RGFW_bool RGFW_isKeyDown(RGFW_key key);

/**!
 * @brief returns true if the mouse button is pressed during the current frame
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is pressed or not
*/
RGFWDEF RGFW_bool RGFW_isMousePressed(RGFW_mouseButton button);

/**!
 * @brief returns true if the mouse button is released during the current frame
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is released or not
*/
RGFWDEF RGFW_bool RGFW_isMouseReleased(RGFW_mouseButton button);

/**!
 * @brief returns true if the mouse button is down
 * @param button the mouse button code of the button you want to check
 * @return The boolean value if the button is down or not
*/
RGFWDEF RGFW_bool RGFW_isMouseDown(RGFW_mouseButton button);

/**!
 * @brief outputs the current x, y position of the mouse
 * @param X [OUTPUT] a pointer for the output X value
 * @param Y [OUTPUT] a pointer for the output Y value
*/
RGFWDEF void RGFW_getMouseScroll(float* x, float* y);

/**!
 * @brief outputs the current x, y movement vector of the mouse
 * @param X [OUTPUT] a pointer for the output X vector value
 * @param Y [OUTPUT] a pointer for the output Y vector value
*/
RGFWDEF void RGFW_getMouseVector(float* x, float* y);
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
 * NOTE: (windows) if the executable has an icon resource named RGFW_ICON, it will be set as the initial icon for the window
*/
RGFWDEF RGFW_window* RGFW_createWindow(const char* name, i32 x, i32 y, i32 w, i32 h, RGFW_windowFlags flags);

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
RGFWDEF RGFW_window* RGFW_createWindowPtr(const char* name, i32 x, i32 y, i32 w, i32 h, RGFW_windowFlags flags, RGFW_window* win);

/**!
 * @brief creates a new surface structure
 * @param win the source window of the surface
 * @param data a pointer to the raw data of the structure (you allocate this)
 * @param w the width the data
 * @param h the height of the data
 * @return A pointer to the newly created surface structure
 *
 * NOTE: when you create a surface using RGFW_createSurface / ptr, on X11 it uses the root window's visual
 * this means it may fail to render on any other window if the visual does not match
 * RGFW_window_createSurface and RGFW_window_createSurfacePtr exist only for X11 to address this issues
 * Of course, you can also manually set the root window with RGFW_setRootWindow
 */
RGFWDEF RGFW_surface* RGFW_window_createSurface(RGFW_window* win, u8* data, i32 w, i32 h, RGFW_format format);

/**!
 * @brief creates a new surface structure using a pre-allocated surface structure
 * @param win the source window of the surface
 * @param data a pointer to the raw data of the structure (you allocate this)
 * @param w the width the data
 * @param h the height of the data
 * @param a pointer to the pre-allocated surface structure
 * @return a bool if the creation was successful or not
*/
RGFWDEF RGFW_bool RGFW_window_createSurfacePtr(RGFW_window* win, u8* data, i32 w, i32 h, RGFW_format format, RGFW_surface* surface);

/**!
 * @brief set the function/callback used for converting surface data between formats
 * @param surface a pointer to the surface
 * @param a function pointer for the function to use [if NULL the default function is used]
*/
RGFWDEF void RGFW_surface_setConvertFunc(RGFW_surface* surface, RGFW_convertImageDataFunc func);

/**!
 * @brief blits a surface stucture to the window
 * @param win a pointer the window to blit to
 * @param surface a pointer to the surface
*/
RGFWDEF void RGFW_window_blitSurface(RGFW_window* win, RGFW_surface* surface);

/**!
 * @brief gets the position of the window | with RGFW_window.x and window.y
 * @param x [OUTPUT] the x position of the window
 * @param y [OUTPUT] the y position of the window
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_window_getPosition(RGFW_window* win, i32* x, i32* y); /*!<  */

/**!
 * @brief gets the size of the window | with RGFW_window.w and window.h
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_window_getSize(RGFW_window* win, i32* w, i32* h);

/**!
 * @brief gets the size of the window in exact pixels
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_window_getSizeInPixels(RGFW_window* win, i32* w, i32* h);

/**!
 * @brief gets the flags of the window | returns RGFW_window._flags
 * @param win a pointer to the window
 * @return the window flags
*/
RGFWDEF u32 RGFW_window_getFlags(RGFW_window* win);

/**!
 * @brief returns the exit key assigned to the window
 * @param win a pointer to the target window
 * @return The key code assigned as the exit key
*/
RGFWDEF RGFW_key RGFW_window_getExitKey(RGFW_window* win);

/**!
 * @brief sets the exit key for the window
 * @param win a pointer to the target window
 * @param key the key code to assign as the exit key
*/
RGFWDEF void RGFW_window_setExitKey(RGFW_window* win, RGFW_key key);

/**!
 * @brief sets the types of events you want the window to receive
 * @param win a pointer to the target window
 * @param events the event flags to enable (use RGFW_allEventFlags for all)
*/
RGFWDEF void RGFW_window_setEnabledEvents(RGFW_window* win, RGFW_eventFlag events);

/**!
 * @brief gets the currently enabled events for the window
 * @param win a pointer to the target window
 * @return The enabled event flags for the window
*/
RGFWDEF RGFW_eventFlag RGFW_window_getEnabledEvents(RGFW_window* win);

/**!
 * @brief enables all events and disables selected ones
 * @param win a pointer to the target window
 * @param events the event flags to disable
*/
RGFWDEF void RGFW_window_setDisabledEvents(RGFW_window* win, RGFW_eventFlag events);

/**!
 * @brief directly enables or disables a specific event or group of events
 * @param win a pointer to the target window
 * @param event the event flag or group of flags to modify
 * @param state RGFW_TRUE to enable, RGFW_FALSE to disable
*/
RGFWDEF void RGFW_window_setEventState(RGFW_window* win, RGFW_eventFlag event, RGFW_bool state);

/**!
 * @brief gets the user pointer associated with the window
 * @param win a pointer to the target window
 * @return The user-defined pointer stored in the window
*/
RGFWDEF void* RGFW_window_getUserPtr(RGFW_window* win);

/**!
 * @brief sets a user pointer for the window
 * @param win a pointer to the target window
 * @param ptr a pointer to associate with the window
*/
RGFWDEF void RGFW_window_setUserPtr(RGFW_window* win, void* ptr);

/**!
 * @brief retrieves the platform-specific window source pointer
 * @param win a pointer to the target window
 * @return A pointer to the internal RGFW_window_src structure
*/
RGFWDEF RGFW_window_src* RGFW_window_getSrc(RGFW_window* win);

/**!
 * @brief sets the macOS layer object associated with the window
 * @param win a pointer to the target window
 * @param layer a pointer to the macOS layer object
 * @note Only available on macOS platforms
*/
RGFWDEF void RGFW_window_setLayer_OSX(RGFW_window* win, void* layer);

/**!
 * @brief retrieves the macOS view object associated with the window
 * @param win a pointer to the target window
 * @return A pointer to the macOS view object, or NULL if not on macOS
*/
RGFWDEF void* RGFW_window_getView_OSX(RGFW_window* win);

/**!
 * @brief retrieves the macOS window object
 * @param win a pointer to the target window
 * @return A pointer to the macOS window object, or NULL if not on macOS
*/
RGFWDEF void* RGFW_window_getWindow_OSX(RGFW_window* win);

/**!
 * @brief retrieves the HWND handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Windows HWND handle, or NULL if not on Windows
*/
RGFWDEF void* RGFW_window_getHWND(RGFW_window* win);

/**!
 * @brief retrieves the HDC handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Windows HDC handle, or NULL if not on Windows
*/
RGFWDEF void* RGFW_window_getHDC(RGFW_window* win);

/**!
 * @brief retrieves the X11 Window handle for the window
 * @param win a pointer to the target window
 * @return The X11 Window handle, or 0 if not on X11
*/
RGFWDEF u64 RGFW_window_getWindow_X11(RGFW_window* win);

/**!
 * @brief retrieves the Wayland surface handle for the window
 * @param win a pointer to the target window
 * @return A pointer to the Wayland wl_surface, or NULL if not on Wayland
*/
RGFWDEF struct wl_surface* RGFW_window_getWindow_Wayland(RGFW_window* win);

/** * @defgroup Window_management
* @{ */

/*! set the window flags (will undo flags if they don't match the old ones) */
RGFWDEF void RGFW_window_setFlags(RGFW_window* win, RGFW_windowFlags);

/**!
 * @brief polls and pops the next event with the matching target window in event queue, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return RGFW_TRUE if an event was found, RGFW_FALSE otherwise
 *
 * NOTE: Using this function without a loop may cause event lag.
 * For multi-threaded systems, use RGFW_pollEvents combined with RGFW_window_checkQueuedEvent.
 *
 * Example:
 * RGFW_event event;
 * while (RGFW_window_checkEvent(win, &event)) {
 *     // handle event
 * }
*/
RGFWDEF RGFW_bool RGFW_window_checkEvent(RGFW_window* win, RGFW_event* event);

/**!
 * @brief pops the first queued event with the matching target window, pushes back events that don't match
 * @param win a pointer to the target window
 * @param event [OUTPUT] a pointer to store the retrieved event
 * @return RGFW_TRUE if an event was found, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_checkQueuedEvent(RGFW_window* win, RGFW_event* event);

/**!
 * @brief checks if a key was pressed while the window is in focus
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return RGFW_TRUE if the key was pressed, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isKeyPressed(RGFW_window* win, RGFW_key key);

/**!
 * @brief checks if a key is currently being held down
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return RGFW_TRUE if the key is held down, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isKeyDown(RGFW_window* win, RGFW_key key);

/**!
 * @brief checks if a key was released
 * @param win a pointer to the target window
 * @param key the key code to check
 * @return RGFW_TRUE if the key was released, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isKeyReleased(RGFW_window* win, RGFW_key key);

/**!
 * @brief checks if a mouse button was pressed
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return RGFW_TRUE if the mouse button was pressed, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isMousePressed(RGFW_window* win, RGFW_mouseButton button);

/**!
 * @brief checks if a mouse button is currently held down
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return RGFW_TRUE if the mouse button is down, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isMouseDown(RGFW_window* win, RGFW_mouseButton button);

/**!
 * @brief checks if a mouse button was released
 * @param win a pointer to the target window
 * @param button the mouse button code to check
 * @return RGFW_TRUE if the mouse button was released, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isMouseReleased(RGFW_window* win, RGFW_mouseButton button);

/**!
 * @brief checks if the mouse left the window (true only for the first frame)
 * @param win a pointer to the target window
 * @return RGFW_TRUE if the mouse left, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_didMouseLeave(RGFW_window* win);

/**!
 * @brief checks if the mouse entered the window (true only for the first frame)
 * @param win a pointer to the target window
 * @return RGFW_TRUE if the mouse entered, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_didMouseEnter(RGFW_window* win);

/**!
 * @brief checks if the mouse is currently inside the window bounds
 * @param win a pointer to the target window
 * @return RGFW_TRUE if the mouse is inside, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isMouseInside(RGFW_window* win);

/**!
 * @brief checks if there is data being dragged into or within the window
 * @param win a pointer to the target window
 * @return RGFW_TRUE if data is being dragged, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isDataDragging(RGFW_window* win);

/**!
 * @brief gets the position of a data drag
 * @param win a pointer to the target window
 * @param x [OUTPUT] pointer to store the x position
 * @param y [OUTPUT] pointer to store the y position
 * @return RGFW_TRUE if there is an active drag, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_getDataDrag(RGFW_window* win, i32* x, i32* y);

/**!
 * @brief checks if a data drop occurred in the window (first frame only)
 * @param win a pointer to the target window
 * @return RGFW_TRUE if data was dropped, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_didDataDrop(RGFW_window* win);

/**!
 * @brief retrieves data from a data drop (drag and drop)
 * @param win a pointer to the target window
 * @return a valid pointer to the root drag node if a data drop occurred, NULL otherwise
*/
RGFWDEF RGFW_dataDropNode* RGFW_window_getDataDrop(RGFW_window* win);

/**!
 * @brief closes the window and frees its associated structure
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_close(RGFW_window* win);

/**!
 * @brief closes the window without freeing its structure
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_closePtr(RGFW_window* win);

/**!
 * @brief fetches the size of the window through the OS (and updates the internal values)
 * @param win a pointer to the window
 * @param w [OUTPUT] the width of the window
 * @param h [OUTPUT] the height of the window
 * @return a bool if the function was successful
*/
RGFWDEF RGFW_bool RGFW_window_fetchSize(RGFW_window* win, i32* w, i32* h);

/**!
 * @brief moves the window to a new position on the screen
 * @param win a pointer to the target window
 * @param x the new x position
 * @param y the new y position
*/
RGFWDEF void RGFW_window_move(RGFW_window* win, i32 x, i32 y);

/**!
 * @brief moves the window to a specific monitor
 * @param win a pointer to the target window
 * @param m the target monitor
*/
RGFWDEF void RGFW_window_moveToMonitor(RGFW_window* win, RGFW_monitor* m);

/**!
 * @brief resizes the window to the given dimensions
 * @param win a pointer to the target window
 * @param w the new width
 * @param h the new height
*/
RGFWDEF void RGFW_window_resize(RGFW_window* win, i32 w, i32 h);

/**!
 * @brief sets the aspect ratio of the window
 * @param win a pointer to the target window
 * @param w the width ratio
 * @param h the height ratio
*/
RGFWDEF void RGFW_window_setAspectRatio(RGFW_window* win, i32 w, i32 h);

/**!
 * @brief sets the minimum size of the window
 * @param win a pointer to the target window
 * @param w the minimum width
 * @param h the minimum height
*/
RGFWDEF void RGFW_window_setMinSize(RGFW_window* win, i32 w, i32 h);

/**!
 * @brief sets the maximum size of the window
 * @param win a pointer to the target window
 * @param w the maximum width
 * @param h the maximum height
*/
RGFWDEF void RGFW_window_setMaxSize(RGFW_window* win, i32 w, i32 h);

/**!
 * @brief sets focus to the window
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_focus(RGFW_window* win);

/**!
 * @brief checks if the window is currently in focus
 * @param win a pointer to the target window
 * @return RGFW_TRUE if the window is in focus, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_isInFocus(RGFW_window* win);

/**!
 * @brief raises the window to the top of the stack
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_raise(RGFW_window* win);

/**!
 * @brief maximizes the window
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_maximize(RGFW_window* win);

/**!
 * @brief toggles fullscreen mode for the window
 * @param win a pointer to the target window
 * @param fullscreen the fullscreen mode to use RGFW_fullscreenNone, RGFW_fullscreenBorderless, RGFW_fullscreenExclusive
*/
RGFWDEF void RGFW_window_setFullscreen(RGFW_window* win, RGFW_fullscreenMode mode);

/**!
 * @brief centers the window on the screen
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_center(RGFW_window* win);

/**!
 * @brief minimizes the window
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_minimize(RGFW_window* win);

/**!
 * @brief restores the window from minimized state
 * @param win a pointer to the target window
*/
RGFWDEF void RGFW_window_restore(RGFW_window* win);

/**!
 * @brief makes the window a floating window
 * @param win a pointer to the target window
 * @param floating RGFW_TRUE to float, RGFW_FALSE to disable
*/
RGFWDEF void RGFW_window_setFloating(RGFW_window* win, RGFW_bool floating);

/**!
 * @brief sets the opacity level of the window
 * @param win a pointer to the target window
 * @param opacity the opacity level (0–255)
*/
RGFWDEF void RGFW_window_setOpacity(RGFW_window* win, u8 opacity);

/**!
 * @brief toggles window borders / frame / decor
 * @param win a pointer to the target window
 * @param border RGFW_TRUE for bordered, RGFW_FALSE for borderless
*/
RGFWDEF void RGFW_window_setBorder(RGFW_window* win, RGFW_bool border);

/**! @brief sets which OS chrome elements (frame, caption, min/max/close
   buttons, taskbar button) the window manager should draw. The mask is
   a combination of RGFW_chrome* bits; pass the full desired state.
   Platform support varies: Win32 and macOS honor every bit, X11 honors
   the function bits best-effort, Wayland only supports all-or-nothing
   decorations. */
RGFWDEF void RGFW_window_setChrome(RGFW_window* win, RGFW_chrome mask);

/**! @brief returns the current OS chrome mask (see RGFW_window_setChrome) */
RGFWDEF RGFW_chrome RGFW_window_getChrome(RGFW_window* win);

/**! @brief reapplies the window's chrome mask to the OS window.
   Called internally by RGFW_window_setChrome; platform implementations
   recompute all decoration state from win->internal.chrome. */
RGFWDEF void RGFW_window_updateChrome(RGFW_window* win);

/**!
 * @brief checks if the window is borderless (has a border, frame or decor)
 * @param win a pointer to the target window
 * @return RGFW_TRUE if borderless, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_borderless(RGFW_window* win);

/**!
 * @brief toggles drag-and-drop (DND) support for the window
 * @param win a pointer to the target window
 * @param allow RGFW_TRUE to allow DND, RGFW_FALSE to disable
 * @note RGFW_windowAllowDND must still be passed when creating the window
*/
RGFWDEF void RGFW_window_setDND(RGFW_window* win, RGFW_bool allow);

/**!
 * @brief checks if drag-and-drop (DND) is allowed
 * @param win a pointer to the target window
 * @return RGFW_TRUE if DND is enabled, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_allowsDND(RGFW_window* win);

#ifndef RGFW_NO_PASSTHROUGH
/**!
 * @brief toggles mouse passthrough for the window
 * @param win a pointer to the target window
 * @param passthrough RGFW_TRUE to enable passthrough, RGFW_FALSE to disable
*/
RGFWDEF void RGFW_window_setMousePassthrough(RGFW_window* win, RGFW_bool passthrough);
#endif

/**!
 * @brief renames the window
 * @param win a pointer to the target window
 * @param name the new title string for the window
*/
RGFWDEF void RGFW_window_setName(RGFW_window* win, const char* name);

/**!
 * @brief sets the icon for the window and taskbar
 * @param win a pointer to the target window
 * @param data the image data
 * @param w the width of the icon
 * @param h the height of the icon
 * @param format the image format
 * @return RGFW_TRUE if successful, RGFW_FALSE otherwise
 *
 * NOTE: The image may be resized by default.
*/
RGFWDEF RGFW_bool RGFW_window_setIcon(RGFW_window* win, u8* data, i32 w, i32 h, RGFW_format format);

/**!
 * @brief sets the icon for the window and/or taskbar
 * @param win a pointer to the target window
 * @param data the image data
 * @param w the width of the icon
 * @param h the height of the icon
 * @param format the image format
 * @param type the target icon type (taskbar, window, or both)
 * @return RGFW_TRUE if successful, RGFW_FALSE otherwise
*/
RGFWDEF RGFW_bool RGFW_window_setIconEx(RGFW_window* win, u8* data, i32 w, i32 h, RGFW_format format, RGFW_icon type);

/**!
 * @brief sets the mouse icon for the window using a loaded mouse icon
 * @param win a pointer to the target window
 * @param mouse a pointer to the RGFW_mouse struct containing the icon
*/
RGFWDEF RGFW_bool RGFW_window_setMouse(RGFW_window* win, RGFW_mouse* mouse);

/**!
 * @brief Sets the mouse to a preloaded [by RGFW] standard system cursor.
 * @param win The target window.
 * @param mouse The standardmouse icon (see RGFW_mouseIcon enum).
 * @return True if the standard cursor was successfully applied.
*/
RGFWDEF RGFW_bool RGFW_window_setMouseStandard(RGFW_window* win, RGFW_mouseIcon icon);

/**!
 * @brief Sets the mouse to the default cursor icon.
 * @param win The target window.
 * @return True if the default cursor was successfully set.
*/
RGFWDEF RGFW_bool RGFW_window_setMouseDefault(RGFW_window* win);

/**!
 * @brief set (enable or disable) raw mouse mode only for the select window
 * @param win The target window.
 * @param the boolean state of raw mouse mode
 *
*/
RGFWDEF void RGFW_window_setRawMouseMode(RGFW_window* win, RGFW_bool state);

/**!
 * @brief lock/unlock the cursor.
 * @param win The target window.
 * @param the boolean state of the mouse's capture state
 *
*/
RGFWDEF void RGFW_window_captureMouse(RGFW_window* win, RGFW_bool state);

/**!
 * @brief lock/unlock the cursor and enable raw mpuise mode.
 * @param win The target window.
 * @param the boolean state of raw mouse mode
 *
*/
RGFWDEF void RGFW_window_captureRawMouse(RGFW_window* win, RGFW_bool state);

/**!
 * @brief Returns true if the mouse is using raw mouse mode
 * @param win The target window.
 * @return True if the mouse is using raw mouse input mode.
*/
RGFWDEF RGFW_bool RGFW_window_isRawMouseMode(RGFW_window* win);


/**!
 * @brief Returns true if the mouse is captured
 * @param win The target window.
 * @return True if the mouse is being captured.
*/
RGFWDEF RGFW_bool RGFW_window_isCaptured(RGFW_window* win);

/**!
 * @brief Hides the window from view.
 * @param win The target window.
*/
RGFWDEF void RGFW_window_hide(RGFW_window* win);

/**!
 * @brief Shows the window if it was hidden.
 * @param win The target window.
*/
RGFWDEF void RGFW_window_show(RGFW_window* win);

/**!
 * @breif request a window flash to get attention from the user
 * @param win the target window
 * @param request the flash operation requested
*/
RGFWDEF void RGFW_window_flash(RGFW_window* win, RGFW_flashRequest request);

/**!
 * @brief Sets whether the window should close.
 * @param win The target window.
 * @param shouldClose True to signal the window should close, false to keep it open.
 *
 * This can override or trigger the `RGFW_window_shouldClose` state by modifying window flags.
*/
RGFWDEF void RGFW_window_setShouldClose(RGFW_window* win, RGFW_bool shouldClose);

/**!
 * @brief Retrieves the current global mouse position.
 * @param x [OUTPUT] Pointer to store the X position of the mouse on the screen.
 * @param y [OUTPUT] Pointer to store the Y position of the mouse on the screen.
 * @return True if the position was successfully retrieved.
*/
RGFWDEF RGFW_bool RGFW_getGlobalMouse(i32* x, i32* y);

/**!
 * @brief Retrieves the mouse position relative to the window.
 * @param win The target window.
 * @param x [OUTPUT] Pointer to store the X position within the window.
 * @param y [OUTPUT] Pointer to store the Y position within the window.
 * @return True if the position was successfully retrieved.
*/
RGFWDEF RGFW_bool RGFW_window_getMouse(RGFW_window* win, i32* x, i32* y);

/**!
 * @brief Shows or hides the mouse cursor for the window.
 * @param win The target window.
 * @param show True to show the mouse, false to hide it.
*/
RGFWDEF void RGFW_window_showMouse(RGFW_window* win, RGFW_bool show);

/**!
 * @brief Checks if the mouse is currently hidden in the window.
 * @param win The target window.
 * @return True if the mouse is hidden.
*/
RGFWDEF RGFW_bool RGFW_window_isMouseHidden(RGFW_window* win);

/**!
 * @brief Moves the mouse to the specified position within the window.
 * @param win The target window.
 * @param x The new X position.
 * @param y The new Y position.
*/
RGFWDEF void RGFW_window_moveMouse(RGFW_window* win, i32 x, i32 y);

/**!
 * @brief Checks if the window should close.
 * @param win The target window.
 * @return True if the window should close (for example, if ESC was pressed or a close event occurred).
*/
RGFWDEF RGFW_bool RGFW_window_shouldClose(RGFW_window* win);

/**!
 * @brief Checks if the window is currently fullscreen (borderless or exclusive).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
RGFWDEF RGFW_bool RGFW_window_isFullscreen(RGFW_window* win);

/**!
 * @brief Checks if the window is currently fullscreen (exclusive).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
RGFWDEF RGFW_bool RGFW_window_isFullscreenExclusive(RGFW_window* win);

/**!
 * @brief Checks if the window is currently fullscreen (borderless).
 * @param win The target window.
 * @return True if the window is fullscreen.
*/
RGFWDEF RGFW_bool RGFW_window_isFullscreenBorderless(RGFW_window* win);

/**!
 * @brief Checks if the window is currently hidden.
 * @param win The target window.
 * @return True if the window is hidden.
*/
RGFWDEF RGFW_bool RGFW_window_isHidden(RGFW_window* win);

/**!
 * @brief Checks if the window is minimized.
 * @param win The target window.
 * @return True if the window is minimized.
*/
RGFWDEF RGFW_bool RGFW_window_isMinimized(RGFW_window* win);

/**!
 * @brief Checks if the window is maximized.
 * @param win The target window.
 * @return True if the window is maximized.
*/
RGFWDEF RGFW_bool RGFW_window_isMaximized(RGFW_window* win);

/**!
 * @brief Checks if the window is floating.
 * @param win The target window.
 * @return True if the window is floating.
*/
RGFWDEF RGFW_bool RGFW_window_isFloating(RGFW_window* win);
/** @} */

/** * @defgroup Monitor
* @{ */

/**!
 * @brief Scales the window to match its monitor’s resolution.
 * @param win The target window.
 *
 * This function is automatically called when the flag `RGFW_scaleToMonitor`
 * is used during window creation.
*/
RGFWDEF void RGFW_window_scaleToMonitor(RGFW_window* win);

/**!
 * @brief Retrieves the monitor structure associated with the window.
 * @param win The target window.
 * @return The monitor structure of the window.
*/
RGFWDEF RGFW_monitor* RGFW_window_getMonitor(RGFW_window* win);

/** @} */

/** * @defgroup Clipboard
* @{ */

/**!
 * @brief Reads clipboard data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
*/
RGFWDEF const RGFW_dataTransfer* RGFW_readClipboard(RGFW_dataTransferType requestedType);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param requestedType the requested clipboard data type to attempt to read
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns RGFW_TRUE on success and RGFW_FALSE on failure
*/
RGFWDEF RGFW_bool RGFW_readClipboardPtr(RGFW_dataTransferType requestedType, u8* buffer, size_t capacity, RGFW_dataTransfer* data);

/**!
 * @brief Reads clipboard string data.
 * @param requestedType the requested clipboard data type to attempt to read
 * @return A pointer to the clipboard data object or NULL on failure.
*/
RGFWDEF const RGFW_dataTransfer* RGFW_readClipboardString(void);

/**!
 * @brief Reads clipboard data into your object pointer using your provided buffer, or returns the required length if the buffer is NULL or bufferCapacity is 0.
 * @param buffer the buffer used to fill the output dataTransfer object's data
 * @param capacity the capacity/length of the buffer in bytes
 * @param data [OUTPUT] A pointer to the dataTransfer object that will receive the clipboard data. (cannot be NULL)
 * @return returns RGFW_TRUE on success and RGFW_FALSE on failure
*/
RGFWDEF RGFW_bool RGFW_readClipboardStringPtr(u8* buffer, size_t capacity, RGFW_dataTransfer* data);

/**!
 * @brief Writes data to the clipboard.
 * @param data The data to be written to the clipboard, including the length and type.
 * @param returns RGFW_TRUE on success and RGFW_FALSE on failure
*/
RGFWDEF RGFW_bool RGFW_writeClipboard(const RGFW_dataTransfer* data);
/** @} */



/** * @defgroup error handling
* @{ */
/**!
 * @brief Sets the callback function to handle debug messages from RGFW.
 * @param func The function pointer to be used as the debug callback.
 * @return The previously set debug callback function.
*/
RGFWDEF RGFW_debugFunc RGFW_setDebugCallback(RGFW_debugFunc func);

/**!
 * @brief Sends a debug message manually through the currently set debug callback.
 * @param type The type of debug message being sent.
 * @param err The associated error code.
 * @param msg The debug message text.
*/
RGFWDEF void RGFW_debugCallback(RGFW_debugType type, RGFW_errorCode code, const char* msg);
/** @} */

/** * @defgroup graphics_API
* @{ */

#if defined(RGFW_OPENGL) || defined(RGFW_EGL)
/* these are generic functions that work for both EGL and native OpenGL */

/*! @brief loads the EGL library (EGL builds only; RGFW_FALSE otherwise) */
RGFWDEF RGFW_bool RGFW_loadEGL(void);

/*! @brief loads the OpenGL library (native GL builds only; RGFW_FALSE otherwise) */
RGFWDEF RGFW_bool RGFW_loadGL(void);

/*! @brief unloads the EGL library */
RGFWDEF void RGFW_unloadEGL(void);

/*! @brief unloads the OpenGL library */
RGFWDEF void RGFW_unloadGL(void);

/**!
 * @brief Sets the global OpenGL hints to the specified pointer.
 * @param hints A pointer to the RGFW_glHints structure containing the desired OpenGL settings.
*/
RGFWDEF void RGFW_setGlobalHints_OpenGL(RGFW_glHints* hints);

/**!
 * @brief Resets the global OpenGL hints to their default values.
*/
RGFWDEF void RGFW_resetGlobalHints_OpenGL(void);

/**!
 * @brief Gets the current global OpenGL hints pointer.
 * @return A pointer to the currently active RGFW_glHints structure.
*/
RGFWDEF RGFW_glHints* RGFW_getGlobalHints_OpenGL(void);

#endif

/*! native rendering API functions */
#if defined(RGFW_OPENGL)
/* these are native opengl specific functions and will NOT work with EGL */

/*!< make the window the current OpenGL drawing context

	NOTE:
 	if you want to switch the graphics context's thread,
	you have to run RGFW_window_makeCurrentContext_OpenGL(NULL); on the old thread
	then RGFW_window_makeCurrentContext_OpenGL(valid_window) on the new thread
*/

/**!
 * @brief Creates and allocates an OpenGL context that can be attached to a window.
 * @param hints A pointer to an RGFW_glHints structure defining context creation parameters.
 * @return A pointer to the newly created RGFW_glContext.
*/
RGFWDEF RGFW_glContext* RGFW_createContext_OpenGL(RGFW_glHints* hints);

/**!
 * @brief Creates an OpenGL context that can be attached to a window, using a preallocated context structure.
 * @param ctx A pointer to an already allocated RGFW_glContext structure.
 * @param hints A pointer to an RGFW_glHints structure defining context creation parameters.
 * @return RGFW_TRUE on success, RGFW_FALSE on failure.
*/
RGFWDEF RGFW_bool RGFW_createContextPtr_OpenGL(RGFW_glContext* ctx, RGFW_glHints* hints);

/**!
 * @brief Deletes and frees the OpenGL context.
 * @param ctx A pointer to the RGFW_glContext to delete.
 *
 * @note Only use this version if you allocated a context with RGFW_createContext_OpenGL
 * @note This is automatically called by RGFW_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with RGFW_window_setContext_OpenGL(win, NULL) after calling this function
*/
RGFWDEF void RGFW_deleteContext_OpenGL(RGFW_glContext* ctx);

/**!
 * @brief Deletes the OpenGL context without freeing its memory.
 * @param win A pointer to the RGFW_window.
 * @param ctx A pointer to the RGFW_glContext to delete.
 *
 * @note Only use this version if you allocated a context with RGFW_createContext_OpenGL
 * @note This is automatically called by RGFW_window_close if the window’s context is not NULL.
 * @note you should set the window context to NULL with RGFW_window_setContext_OpenGL(win, NULL) after calling this function
*/
RGFWDEF void RGFW_deleteContextPtr_OpenGL(RGFW_glContext* ctx);

/**!
 * @brief allocates a new context, copying the info from an old context
 * @param ctx A pointer to the RGFW_glContext to copy.
 * @return The newly allocated context
*/
RGFWDEF RGFW_glContext* RGFW_copyContext_OpenGL(RGFW_glContext* ctx);

/**!
 * @brief copies info from a context to make a new context with the supplied pointer
 * @param ctx A pointer to the RGFW_glContext to copy.
 * @param newCtx A pointer to the new context.
 * @return boolean RGFW_TRUE for success, RGFW_FALSE for failure
*/
RGFWDEF RGFW_bool RGFW_copyContextPtr_OpenGL(RGFW_glContext* ctx, RGFW_glContext* newCtx);

/**!
 * @brief sets the window's context to a context that was already created
 * @param win A pointer to the RGFW_window.
 * @param ctx A pointer to the RGFW_glContext to use.
 * @return boolean RGFW_TRUE for success, RGFW_FALSE for failure
*/
RGFWDEF RGFW_bool RGFW_window_setContext_OpenGL(RGFW_window* win, RGFW_glContext* ctx);

/**!
 * @brief Retrieves the OpenGL context associated with a window.
 * @param win A pointer to the RGFW_window.
 * @return A pointer to the associated RGFW_glContext, or NULL if none exists or if the context is EGL-based.
*/
RGFWDEF RGFW_glContext* RGFW_window_getContext_OpenGL(RGFW_window* win);

/**!
 * @brief Retrieves the OpenGL surface associated with a window.
 * @param win A pointer to the RGFW_window.
 * @return A pointer to the associated surface, or NULL if none exists or if the context is EGL-based.
*/
RGFWDEF void* RGFW_window_getSurface_OpenGL(RGFW_window* win);

/**!
 * @brief Retrieves the native source context from an RGFW_glContext.
 * @param ctx A pointer to the RGFW_glContext.
 * @return A pointer to the native OpenGL context handle.
*/
RGFWDEF void* RGFW_glContext_getSourceContext(RGFW_glContext* ctx);

/**!
 * @brief Makes the OpenGL context of the specified window current.
 * @param win A pointer to the RGFW_window whose context should be made current.
 *
 * @note To move a context between threads, call RGFW_window_makeCurrentContext_OpenGL(NULL)
 *       on the old thread before making it current on the new one.
*/
RGFWDEF void RGFW_window_makeCurrentContext_OpenGL(RGFW_window* win);

/**!
 * @brief Swaps the OpenGL buffers for the specified window.
 * @param win A pointer to the RGFW_window whose buffers should be swapped.
*/
RGFWDEF void RGFW_window_swapBuffers_OpenGL(RGFW_window* win);

/**!
 * @brief Retrieves the current OpenGL context.
 * @return A pointer to the currently active OpenGL context (GLX, WGL, Cocoa, or WebGL backend).
*/
RGFWDEF void* RGFW_getCurrentContext_OpenGL(void);

/**!
 * @brief Retrieves the current OpenGL surface.
 * @return A pointer to the currently active OpenGL surface (GLX, WGL, Cocoa, or WebGL backend).
*/
RGFWDEF void* RGFW_getCurrentSurface_OpenGL(void);

/**!
 * @brief Retrieves the current OpenGL window.
 * @return A pointer to the RGFW_window currently bound as the OpenGL context target.
*/
RGFWDEF RGFW_window* RGFW_getCurrentWindow_OpenGL(void);

/**!
 * @brief Sets the OpenGL swap interval (vsync).
 * @param win A pointer to the RGFW_window.
 * @param swapInterval The desired swap interval value (0 to disable vsync, 1 to enable).
*/
RGFWDEF void RGFW_window_swapInterval_OpenGL(RGFW_window* win, i32 swapInterval);

/**!
 * @brief Retrieves the address of a native OpenGL procedure.
 * @param procname The name of the OpenGL function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
RGFWDEF RGFW_proc RGFW_getProcAddress_OpenGL(const char* procname);

/**!
 * @brief Checks whether a specific OpenGL or OpenGL ES API extension is supported.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return RGFW_TRUE if supported, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_extensionSupported_OpenGL(const char* extension, size_t len);

/**!
 * @brief Checks whether a specific platform-dependent OpenGL extension is supported.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return RGFW_TRUE if supported, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_extensionSupportedPlatform_OpenGL(const char* extension, size_t len);
#endif

#ifdef RGFW_EGL

/* these are EGL specific functions, they may fallback to OpenGL */
/**!
 * @brief Creates and allocates an OpenGL/EGL context that can be attached to a window.
 * @param hints A pointer to an RGFW_glHints structure defining context creation parameters.
 * @return A pointer to the newly created RGFW_eglContext.
*/
RGFWDEF RGFW_eglContext* RGFW_createContext_EGL(RGFW_glHints* hints);

/**!
 * @brief Creates an OpenGL/EGL context that can be attached to a window, using a preallocated context structure.
 * @param ctx A pointer to an already allocated RGFW_eglContext structure.
 * @param hints A pointer to an RGFW_glHints structure defining context creation parameters.
 * @return RGFW_TRUE on success, RGFW_FALSE on failure.
*/
RGFWDEF RGFW_bool RGFW_createContextPtr_EGL(RGFW_eglContext* ctx, RGFW_glHints* hints);

/**!
 * @brief Frees and deletes an OpenGL/EGL context.
 * @param ctx A pointer to the RGFW_eglContext to delete.
 *
 * @note Automatically called by RGFW_window_close if RGFW owns the context.
 * @note you should set the window context to NULL with RGFW_window_setContext_OpenGL(win, NULL) after calling this function
*/
RGFWDEF void RGFW_deleteContext_EGL(RGFW_eglContext* ctx);

/**!
 * @brief Deletes an OpenGL/EGL context without freeing its memory.
 * @param ctx A pointer to the RGFW_eglContext to delete.
 *
 * @note Automatically called by RGFW_window_close if RGFW owns the context.
 * @note you should set the window context to NULL with RGFW_window_setContext_OpenGL(win, NULL) after calling this function
*/
RGFWDEF void RGFW_deleteContextPtr_EGL(RGFW_eglContext* ctx);

/**!
 * @brief allocates a new context, copying the info from an old context
 * @param ctx A pointer to the RGFW_eglContext to copy.
 * @return The newly allocated context
*/
RGFWDEF RGFW_eglContext* RGFW_copyContext_EGL(RGFW_eglContext* ctx);

/**!
 * @brief copies info from a context to make a new context with the supplied pointer
 * @param ctx A pointer to the RGFW_eglContext to copy.
 * @param newCtx A pointer to the new context.
 * @return boolean RGFW_TRUE for success, RGFW_FALSE for failure
*/
RGFWDEF RGFW_bool RGFW_copyContextPtr_EGL(RGFW_eglContext* ctx, RGFW_eglContext* newCtx);

/**!
 * @brief sets the window's context to a context that was already created
 * @param win A pointer to the RGFW_window.
 * @param ctx A pointer to the RGFW_eglContext to use.
 * @return boolean RGFW_TRUE for success, RGFW_FALSE for failure
*/
RGFWDEF RGFW_bool RGFW_window_setContext_EGL(RGFW_window* win, RGFW_eglContext* ctx);

/**!
 * @brief Retrieves the OpenGL/EGL context associated with a window.
 * @param win A pointer to the RGFW_window.
 * @return A pointer to the associated RGFW_eglContext, or NULL if none exists or if the context is a native OpenGL context.
*/
RGFWDEF RGFW_eglContext* RGFW_window_getContext_EGL(RGFW_window* win);

/**!
 * @brief Retrieves the EGL surface associated with a window.
 * @param win A pointer to the RGFW_window.
 * @return A pointer to the associated EGLSurface, or NULL if none exists or if the context is a native OpenGL context.
*/
RGFWDEF void* RGFW_window_getSurface_EGL(RGFW_window* win);

/**!
 * @brief Retrieves the EGL display handle.
 * @return A pointer to the native EGLDisplay.
*/
RGFWDEF void* RGFW_getDisplay_EGL(void);

/**!
 * @brief Retrieves the native source context from an RGFW_eglContext.
 * @param ctx A pointer to the RGFW_eglContext.
 * @return A pointer to the native EGLContext handle.
*/
RGFWDEF void* RGFW_eglContext_getSourceContext(RGFW_eglContext* ctx);

/**!
 * @brief Retrieves the EGL surface handle from an RGFW_eglContext.
 * @param ctx A pointer to the RGFW_eglContext.
 * @return A pointer to the EGLSurface associated with the context.
*/
RGFWDEF void* RGFW_eglContext_getSurface(RGFW_eglContext* ctx);

/**!
 * @brief Retrieves the Wayland EGL window handle from an RGFW_eglContext.
 * @param ctx A pointer to the RGFW_eglContext.
 * @return A pointer to the wl_egl_window associated with the EGL context.
*/
RGFWDEF struct wl_egl_window* RGFW_eglContext_wlEGLWindow(RGFW_eglContext* ctx);

/**!
 * @brief Swaps the EGL buffers for the specified window.
 * @param win A pointer to the RGFW_window whose buffers should be swapped.
 *
 * @note Typically called by RGFW_window_swapInterval.
*/
RGFWDEF void RGFW_window_swapBuffers_EGL(RGFW_window* win);

/**!
 * @brief Makes the EGL context of the specified window current.
 * @param win A pointer to the RGFW_window whose context should be made current.
 *
 * @note To move a context between threads, call RGFW_window_makeCurrentContext_EGL(NULL)
 *       on the old thread before making it current on the new one.
*/
RGFWDEF void RGFW_window_makeCurrentContext_EGL(RGFW_window* win);

/**!
 * @brief Retrieves the current EGL context.
 * @return A pointer to the currently active EGLContext.
*/
RGFWDEF void* RGFW_getCurrentContext_EGL(void);

/**!
 * @brief Retrieves the current EGL surface.
 * @return A pointer to the currently active EGLSurface.
*/
RGFWDEF void* RGFW_getCurrentSurface_EGL(void);

/**!
 * @brief Retrieves the current EGL window.
 * @return A pointer to the RGFW_window currently bound as the EGL context target.
*/
RGFWDEF RGFW_window* RGFW_getCurrentWindow_EGL(void);

/**!
 * @brief Sets the EGL swap interval (vsync).
 * @param win A pointer to the RGFW_window.
 * @param swapInterval The desired swap interval value (0 to disable vsync, 1 to enable).
*/
RGFWDEF void RGFW_window_swapInterval_EGL(RGFW_window* win, i32 swapInterval);

/**!
 * @brief Retrieves the address of a native OpenGL or OpenGL ES procedure in an EGL context.
 * @param procname The name of the OpenGL function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
RGFWDEF RGFW_proc RGFW_getProcAddress_EGL(const char* procname);

/**!
 * @brief Checks whether a specific OpenGL or OpenGL ES API extension is supported in the current EGL context.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return RGFW_TRUE if supported, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_extensionSupported_EGL(const char* extension, size_t len);

/**!
 * @brief Checks whether a specific platform-dependent EGL extension is supported in the current context.
 * @param extension The name of the extension to check.
 * @param len The length of the extension string.
 * @return RGFW_TRUE if supported, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_extensionSupportedPlatform_EGL(const char* extension, size_t len);

#endif /* RGFW_EGL */

#ifdef RGFW_VULKAN
/**!
 * @brief Retrieves the address of a Vulkan procedure using a Vulkan instance.
 * @param the Vulkan Instance to use
 * @param procname The name of the Vulkan function to look up.
 * @return A pointer to the function, or NULL if not found.
*/
RGFWDEF RGFW_proc RGFW_getInstanceProcAddress_Vulkan(VkInstance instance, const char* procname);

/**!
 * @brief Retrieves the Vulkan instance extensions required by RGFW.
 * @param count [OUTPUT] A pointer that will receive the number of required extensions (typically 2).
 * @return A pointer to a static array of required Vulkan instance extension names.
*/
RGFWDEF const char** RGFW_getRequiredInstanceExtensions_Vulkan(size_t* count);

/**!
 * @brief Creates a Vulkan surface for the specified window.
 * @param win A pointer to the RGFW_window for which to create the Vulkan surface.
 * @param instance The Vulkan instance used to create the surface.
 * @param surface [OUTPUT] A pointer to a VkSurfaceKHR handle that will receive the created surface.
 * @return A VkResult indicating success or failure.
*/
RGFWDEF VkResult RGFW_window_createSurface_Vulkan(RGFW_window* win, VkInstance instance, VkSurfaceKHR* surface);

/**!
 * @brief Checks whether the specified Vulkan physical device and queue family support presentation for RGFW.
 * @param instance The Vulkan instance.
 * @param physicalDevice The Vulkan physical device to check.
 * @param queueFamilyIndex The index of the queue family to query for presentation support.
 * @return RGFW_TRUE if presentation is supported, RGFW_FALSE otherwise.
*/
RGFWDEF RGFW_bool RGFW_getPhysicalDevicePresentationSupport_Vulkan(VkInstance instance, VkPhysicalDevice physicalDevice, u32 queueFamilyIndex);
#endif

#ifdef RGFW_DIRECTX
#ifndef RGFW_WINDOWS
	#undef RGFW_DIRECTX
#else
	#define OEMRESOURCE
	#include <dxgi.h>

	#ifndef __cplusplus
		#define __uuidof(T) IID_##T
	#endif
/**!
 * @brief Creates a DirectX swap chain for the specified RGFW window.
 * @param win A pointer to the RGFW_window for which to create the swap chain.
 * @param pFactory A pointer to the IDXGIFactory used to create the swap chain.
 * @param pDevice A pointer to the DirectX device (e.g., ID3D11Device or ID3D12Device).
 * @param swapchain [OUTPUT] A pointer to an IDXGISwapChain pointer that will receive the created swap chain.
 * @return An integer result code (0 on success, or a DirectX error code on failure).
*/
RGFWDEF i32 RGFW_window_createSwapChain_DirectX(RGFW_window* win, IDXGIFactory* pFactory, IUnknown* pDevice, IDXGISwapChain** swapchain);
#endif
#endif

#ifdef RGFW_WEBGPU
	#include <webgpu/webgpu.h>
	/**!
	 * @brief Creates a WebGPU surface for the specified RGFW window.
	 * @param window A pointer to the RGFW_window for which to create the surface.
	 * @param instance The WebGPU instance used to create the surface.
	 * @return The created WGPUSurface handle.
	*/
	RGFWDEF WGPUSurface RGFW_window_createSurface_WebGPU(RGFW_window* window, WGPUInstance instance);
#endif

/** @} */

/** * @defgroup Supporting
* @{ */

/**!
 * @brief Sets the root (main) RGFW window.
 * @param win A pointer to the RGFW_window to set as the root window.
*/
RGFWDEF void RGFW_setRootWindow(RGFW_window* win);

/**!
 * @brief Retrieves the current root RGFW window.
 * @return A pointer to the current root RGFW_window.
*/
RGFWDEF RGFW_window* RGFW_getRootWindow(void);

/**!
 * @brief Pushes an event into the standard RGFW event queue.
 * @param event A pointer to the RGFW_event to be added to the queue.
*/
RGFWDEF void RGFW_eventQueuePush(const RGFW_event* event);

/**!
 * @brief Pushes an event into the standard RGFW event queue and call the callback.
 * @param event A pointer to the RGFW_event to be added to the queue.
*/
RGFWDEF void RGFW_eventQueuePushAndCall(const RGFW_event* event);

/**!
 * @brief Clears all events from the RGFW event queue without processing them.
*/
RGFWDEF void RGFW_eventQueueFlush(void);

/**!
 * @brief Pops the next event from the RGFW event queue.
 * @return A pointer to the popped RGFW_event, or NULL if the queue is empty.
*/
RGFWDEF RGFW_event* RGFW_eventQueuePop(void);

/**!
 * @brief Pops the next event from the RGFW event queue that matches the target window, pushes back events that don't matchj.
 * @param win A pointer to the target RGFW_window.
 * @return A pointer to the popped RGFW_event, or NULL if the queue is empty.
*/
RGFWDEF RGFW_event* RGFW_window_eventQueuePop(RGFW_window* win);

/**!
 * @brief Converts an API keycode to the RGFW unmapped (physical) key.
 * @param keycode The platform-specific keycode.
 * @return The corresponding RGFW keycode.
*/
RGFWDEF RGFW_key RGFW_apiKeyToRGFW(u32 keycode);

/**!
 * @brief Converts an RGFW keycode to the unmapped (physical) API key.
 * @param keycode The RGFW keycode.
 * @return The corresponding platform-specific keycode.
*/
RGFWDEF u32 RGFW_rgfwToApiKey(RGFW_key keycode);

/**!
 * @brief Converts an physical RGFW keycode to a mapped RGFW keycode.
 * @param keycode the physical RGFW keycode.
 * @return The corresponding mapped RGFW keycode.
*/
RGFWDEF RGFW_key RGFW_physicalToMappedKey(RGFW_key keycode);

/** @} */
#endif /* RGFW_HEADER */
