/* platform.c - D-Flat platform layer: OS windowing, input events,
   clipboard, OpenGL context, GL text renderer and the VGA cell grid.
   Implementation lives behind DF_IMPLEMENTATION in platform.h. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "df_screen.h"
#include "keys.h"

#define DF_IMPLEMENTATION
#include "platform.h"

#if !defined(DF_PLATFORM_NATIVE_H) && (defined(DF_NATIVE) || defined(DF_IMPLEMENTATION))
#define DF_PLATFORM_NATIVE_H
	#ifdef DF_EGL
		struct DF_EglContext {
			void* ctx;
			void* surface;
			void* config;
			struct wl_egl_window* eglWindow;
		};
	#endif

	#if defined(DF_OPENGL) || defined(DF_EGL)
		typedef union df_gfx_context {
			#ifdef DF_OPENGL
				DF_GlContext* native;
			#endif

			#ifdef DF_EGL
				DF_EglContext* egl;
			#endif
		} df_gfx_context;

		typedef DF_ENUM(u32, df_gfx_context_type) {
			df_gfx_native_open_gl = DF_BIT(0),
			df_gfx_egl = DF_BIT(1)
		};
	#endif

	/*! source data for the window (used by the APIs) */
	#ifdef DF_WINDOWS

	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#ifndef OEMRESOURCE
		#define OEMRESOURCE
	#endif

	#include <windows.h>

	struct DF_NativeImage {
		HBITMAP bitmap;
		u8* bitmapBits;
		DF_Format format;
		HDC hdcMem;
	};

	#ifdef DF_OPENGL
		struct DF_GlContext {    HGLRC ctx;  i32 format;	 };
	#endif

	struct DF_WindowSrc {
		HWND window; /*!< source window */
		HDC hdc; /*!< source HDC */
		HICON hIconSmall, hIconBig; /*!< source window icons */
		i32 maxSizeW, maxSizeH, minSizeW, minSizeH, aspectRatioW, aspectRatioH; /*!< for setting max/min resize (DF_WINDOWS) */
		DF_Bool actionFrame; /* frame after a caption button was toggled (e.g. minimize, maximize or close) */
		WCHAR highSurrogate;
		#if defined(DF_OPENGL) || defined(DF_EGL)
			df_gfx_context ctx;
			df_gfx_context_type gfxType;
		#endif
	};

#elif defined(DF_UNIX)
	#ifdef DF_X11
		#include <X11/Xlib.h>
		#include <X11/Xutil.h>

		#include <X11/extensions/Xrandr.h>
		#include <X11/Xresource.h>

		#ifndef df_xdnd_version
			#define df_xdnd_version 5
		#endif
	#endif

	#ifdef DF_WAYLAND
		#include <stdbool.h>
		struct df_libdecor;
		struct df_libdecor_frame;
		struct df_libdecor_state;
		struct df_libdecor_configuration;

		enum df_libdecor_error {
			df_libdecor_error_compositor_incompatible,
			df_libdecor_error_invalid_frame_configuration,
		};

		enum df_libdecor_window_state {
			df_libdecor_window_state_none = 0,
			df_libdecor_window_state_active = 1,
			df_libdecor_window_state_maximized = 2,
			df_libdecor_window_state_fullscreen = 4,
			df_libdecor_window_state_tiled_left = 8,
			df_libdecor_window_state_tiled_right = 16,
			df_libdecor_window_state_tiled_top = 32,
			df_libdecor_window_state_tiled_bottom = 64
		};

		enum df_libdecor_capabilities {
			df_libdecor_action_move = 1,
			df_libdecor_action_resize = 2,
			df_libdecor_action_minimize = 4,
			df_libdecor_action_fullscreen = 8,
			df_libdecor_action_close = 16
		};

		struct df_libdecor_interface {
			void (* error)(struct df_libdecor*,enum df_libdecor_error,const char*);
			void (* reserved0)(void);
			void (* reserved1)(void);
			void (* reserved2)(void);
			void (* reserved3)(void);
			void (* reserved4)(void);
			void (* reserved5)(void);
			void (* reserved6)(void);
			void (* reserved7)(void);
			void (* reserved8)(void);
			void (* reserved9)(void);
		};

		struct df_libdecor_frame_interface {
			void (* configure)(struct df_libdecor_frame*,struct df_libdecor_configuration*,void*);
			void (* close)(struct df_libdecor_frame*,void*);
			void (* commit)(struct df_libdecor_frame*,void*);
			void (* dismiss_popup)(struct df_libdecor_frame*,const char*,void*);
			void (* reserved0)(void);
			void (* reserved1)(void);
			void (* reserved2)(void);
			void (* reserved3)(void);
			void (* reserved4)(void);
			void (* reserved5)(void);
			void (* reserved6)(void);
			void (* reserved7)(void);
			void (* reserved8)(void);
			void (* reserved9)(void);
		};

		typedef struct df_libdecor* (* PFN_DF_libdecor_new)(struct wl_display*,const struct df_libdecor_interface*);
		typedef void (* PFN_DF_libdecor_unref)(struct df_libdecor*);
		typedef int (* PFN_DF_libdecor_get_fd)(struct df_libdecor*);
		typedef int (* PFN_DF_libdecor_dispatch)(struct df_libdecor*,int);
		typedef struct df_libdecor_frame* (* PFN_DF_libdecor_decorate)(struct df_libdecor*,struct wl_surface*,const struct df_libdecor_frame_interface*,void*);
		typedef void (* PFN_DF_libdecor_frame_unref)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_set_app_id)(struct df_libdecor_frame*,const char*);
		typedef void (* PFN_DF_libdecor_frame_set_title)(struct df_libdecor_frame*,const char*);
		typedef void (* PFN_DF_libdecor_frame_set_minimized)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_set_fullscreen)(struct df_libdecor_frame*, void*);
		typedef void (* PFN_DF_libdecor_frame_unset_fullscreen)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_map)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_commit)(struct df_libdecor_frame*,struct df_libdecor_state*,struct df_libdecor_configuration*);
		typedef void (* PFN_DF_libdecor_frame_set_min_content_size)(struct df_libdecor_frame*,int,int);
		typedef void (* PFN_DF_libdecor_frame_set_max_content_size)(struct df_libdecor_frame*,int,int);
		typedef void (* PFN_DF_libdecor_frame_set_maximized)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_unset_maximized)(struct df_libdecor_frame*);
		typedef void (* PFN_DF_libdecor_frame_set_capabilities)(struct df_libdecor_frame*,enum df_libdecor_capabilities);
		typedef void (* PFN_DF_libdecor_frame_unset_capabilities)(struct df_libdecor_frame*,enum df_libdecor_capabilities);
		typedef void (* PFN_DF_libdecor_frame_set_visibility)(struct df_libdecor_frame*,bool visible);
		typedef bool (* PFN_DF_libdecor_frame_is_visible)(struct df_libdecor_frame*);
		typedef struct xdg_toplevel* (* PFN_DF_libdecor_frame_get_xdg_toplevel)(struct df_libdecor_frame*);
		typedef struct xdg_surface* (* PFN_DF_libdecor_frame_get_xdg_surface)(struct df_libdecor_frame*);
		typedef bool (* PFN_DF_libdecor_configuration_get_content_size)(struct df_libdecor_configuration*,struct df_libdecor_frame*,int*,int*);
		typedef bool (* PFN_DF_libdecor_configuration_get_window_state)(struct df_libdecor_configuration*,enum df_libdecor_window_state*);
		typedef struct df_libdecor_state* (* PFN_DF_libdecor_state_new)(int,int);
		typedef void (* PFN_DF_libdecor_state_free)(struct df_libdecor_state*);

		#include <wayland-client.h>
		#include <errno.h>
	#endif

	struct DF_NativeImage {
		#ifdef DF_X11
			XImage* bitmap;
		#endif
		#ifdef DF_WAYLAND
			struct wl_buffer* wl_buffer;
			i32 fd;
			struct wl_shm_pool* pool;
		#endif
		u8* buffer;
		DF_Format format;
	};

	#if defined(DF_OPENGL) || defined(DF_EGL)
		struct DF_GlContext {
			#ifdef DF_X11
				struct __GLXcontextRec* ctx; /*!< source graphics context */
				void* config;
				Window window;
			#endif
			#ifdef DF_WAYLAND
				DF_EglContext egl;
			#endif
		};
	#endif

	struct DF_WindowSrc {
		i32 x, y, w, h;
	#if defined(DF_OPENGL) || defined(DF_EGL)
		df_gfx_context ctx;
		df_gfx_context_type gfxType;
	#endif
#ifdef DF_X11
		Window window; /*!< source window */
		Window parent; /*!< parent window */
		GC gc;
		XIC ic;
		u64 flashEnd;
		#ifdef DF_ADVANCED_SMOOTH_RESIZE
			i64 counter_value;
			XID counter;
		#endif
#endif /* DF_X11 */

#if defined(DF_WAYLAND)
		struct wl_surface* surface;
		struct xdg_surface* xdg_surface;
		struct xdg_toplevel* xdg_toplevel;
		struct zxdg_toplevel_decoration_v1* decoration;
		struct zwp_locked_pointer_v1 *locked_pointer;
		struct xdg_toplevel_icon_v1 *icon;
		u32 decoration_mode;
		/* State flags to configure the window */
		DF_Bool pending_activated;
		DF_Bool activated;
		DF_Bool resizing;
		DF_Bool pending_maximized;
		DF_Bool maximized;
		DF_Bool minimized;
		DF_Bool configured;

		DF_Bool using_custom_cursor;
		struct wl_surface* custom_cursor_surface;

		DF_MonitorNode* active_monitor;

		struct wl_data_source *data_source; // offer data to other clients

		struct df_libdecor_frame* decorFrame;
#endif /* DF_WAYLAND */
	};

#elif defined(DF_MACOS)
	#include <CoreVideo/CoreVideo.h>

	struct DF_NativeImage {
		DF_Format format;
		u8* buffer;
		void* rep;
	};

	#ifdef DF_OPENGL
		struct DF_GlContext {
			void* ctx;
			void* format;
		};
	#endif

	struct DF_WindowSrc {
		void* window;
		void* view; /* apple viewpoint thingy */
		void* mouse;
		void* delegate;
		#if defined(DF_OPENGL) || defined(DF_EGL)
			df_gfx_context ctx;
			df_gfx_context_type gfxType;
		#endif
	};

#elif defined(DF_WASM)

	#include <emscripten/html5.h>
	#include <emscripten/key_codes.h>

	struct DF_NativeImage  {
		DF_Format format;
	};

	#if defined(DF_OPENGL) || defined(DF_EGL)
		struct DF_GlContext {
			EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx;
		};
	#endif

	struct DF_WindowSrc {
		#if defined(DF_OPENGL) || defined(DF_EGL)
			df_gfx_context ctx;
			df_gfx_context_type gfxType;
		#endif
	};

#endif

struct DF_Surface {
	u8* data;
	i32 w, h;
	DF_Format format;
	df_convert_image_data_func convertFunc;
	DF_NativeImage native;
};

/*! internal window data that is not specific to the OS */
typedef struct DF_WindowInternal {
	/*! which key df_window_should_close checks. Settting this to DF_KEY_NULL disables the feature. */
	DF_Key exitKey;
	i32 lastMouseX, lastMouseY; /*!< last cusor point (for raw mouse data) */

	DF_Bool shouldClose;
	DF_Bool rawMouse;
	DF_Bool captureMouse;
	DF_Bool inFocus;
	DF_Bool mouseInside;
	DF_Keymod mod;
	DF_EventFlag enabledEvents;
	u32 flags; /*!< windows flags (for DF to check and modify) */
	DF_Chrome chrome; /*!< OS window chrome mask (decorations) */
	i32 oldX, oldY, oldW, oldH;
	DF_Bool oldBorderless;
	DF_Monitor* monitor;
	DF_MonitorMode oldMode, newMode;
	df_mouse* mouse;
} DF_WindowInternal;

struct DF_Window {
	DF_WindowSrc src; /*!< src window data */
	DF_WindowInternal internal; /*!< internal window data that is not specific to the OS */
	void* userPtr; /* ptr for user data */
	DF_Window* next; /* pointer to the next DF window in the same context */
	i32 x, y, w, h; /*!< position and size of the window */
}; /*!< window structure for the window */

typedef struct DF_WindowState {
	DF_Bool mouseEnter;
	DF_Bool dataDragging;
	DF_Bool dataDrop;
	size_t dataLength;
	i32 dropX, dropY;
	DF_Window* win; /*!< it's not possible for one of these events to happen in the frame that the other event happened */

	DF_Bool mouseLeave;
	DF_Window* winLeave; /*!< if a mouse leaves one window and enters the next */
} DF_WindowState;

typedef struct {
	DF_Bool current;
	DF_Bool prev;
} DF_KEY_STATE;

struct DF_MonitorNode {
	DF_Monitor mon;
	DF_Bool disconnected;
	DF_MonitorNode* next;
#ifdef DF_WAYLAND
	u32 id; /* Add id so wl_outputs can be removed */
	struct wl_output *output;
	struct zxdg_output_v1 *xdg_output;
	DF_MonitorMode* modes;
	size_t modeCount;
#endif
#if defined(DF_X11)
	RROutput rrOutput;
	RRCrtc crtc;
#endif
#ifdef DF_WINDOWS
	HMONITOR hMonitor;
	WCHAR adapterName[32];
	WCHAR deviceName[32];
#endif
#ifdef DF_MACOS
	void* screen;
	CGDirectDisplayID display;
	u32 uintNum;
	CFArrayRef allModes;
#endif
};

typedef struct df_monitor_list {
	DF_MonitorNode* head;
	DF_MonitorNode* cur;
} df_monitor_list;

typedef struct df_monitors {
	df_monitor_list list;
	size_t count;

	DF_MonitorNode* primary;
	#if (DF_PREALLOCATED_MONITORS)
		df_monitor_list freeList;
		DF_MonitorNode data[DF_PREALLOCATED_MONITORS];
	#endif
} df_monitors;

struct DF_Info {
    DF_Window* root, * cur;
    i32 windowCount;

	df_mouse* hiddenMouse;
	df_mouse* standardMice[DF_MOUSE_ICON_ICON_COUNT];

	df_debug_func debugCallbackSrc;
	df_generic_func callbacks[DF_EVENT_COUNT];
    DF_Event events[df_max_events]; /* A circular buffer (FIFO), using eventBottom/Len  */

	i32 eventBottom;
    i32 eventLen;
	DF_Bool queueEvents;
	DF_Bool polledEvents;

    u32 apiKeycodes[DF_KEY_FINAL];
	#if defined(DF_X11) || defined(DF_WAYLAND)
		DF_Key keycodes[256];
	#elif defined(DF_WINDOWS)
		DF_Key keycodes[512];
	#elif defined(DF_MACOS)
		DF_Key keycodes[128];
	#elif defined(DF_WASM)
		DF_Key keycodes[256];
	#endif

    DF_Bool stopCheckEvents_bool ;
    u64 timerOffset;

    DF_DataTransfer* clipboard;

	DF_Bool dndBuild;
	DF_DataDropNode* dndRoot;
	DF_DataDropNode* dndCur;

	#ifdef DF_X11
		const char* className;
        Display* display;
		XContext context;
        Window helperWindow;
        XErrorEvent* x11Error;
		i32 xrandrEventBase;
		XIM im;
		Window x11Source;
		long x11Version;
		i32 x11Format;
		DF_DataTransferType x11TransferType;
		Atom _NET_WORKAREA,
		_NET_CURRENT_DESKTOP,
		_NET_WM_STATE_MAXIMIZED_VERT,
		_NET_WM_STATE_MAXIMIZED_HORZ,
		_NET_WM_BYPASS_COMPOSITOR,
		_NET_WM_STATE,
		_MOTIF_WM_HINTS,
		WM_DELETE_WINDOW,
		_NET_WM_SYNC_REQUEST_COUNTER,
		_NET_WM_SYNC_REQUEST,
		ATOM_PAIR,
		MULTIPLE,
		TARGETS,
		SAVE_TARGETS,
		UTF8_STRING,
		XdndAware,
		XdndTypeList,
		XdndSelection,
		XdndEnter,
		XdndPosition,
		XdndStatus,
		XdndLeave,
		XdndDrop,
		XdndFinished,
		XdndActionCopy,
		WM_PROTOCOLS,
		WM_STATE,
		_NET_WM_STATE_FULLSCREEN,
		_NET_WM_STATE_ABOVE,
		NET_WM_WINDOW_OPACITY,
		_NET_WM_NAME,
		_NET_WM_ICON,
		XSEL_DATA,
		CLIPBOARD,
		CLIPBOARD_MANAGER,
		XtextUriList,
		XtextPlain;
	#endif
    #ifdef DF_WAYLAND
        struct wl_display* wl_display;
        struct xkb_context *xkb_context;
        struct xkb_keymap *keymap;
        struct xkb_state *xkb_state;
        struct zxdg_decoration_manager_v1 *decoration_manager;
        struct zwp_relative_pointer_manager_v1 *relative_pointer_manager;
        struct zwp_relative_pointer_v1 *relative_pointer;
        struct zwp_pointer_constraints_v1 *constraint_manager;
        struct xdg_toplevel_icon_manager_v1 *icon_manager;

        struct zxdg_output_manager_v1 *xdg_output_manager;

        struct wl_data_device_manager *data_device_manager;
        struct wl_data_device *data_device; // supports clipboard and DND
		struct wp_pointer_warp_v1* wp_pointer_warp;

        struct wl_keyboard* wl_keyboard;
        struct wl_pointer* wl_pointer;
        struct wl_compositor* compositor;
        struct xdg_wm_base* xdg_wm_base;
        struct wl_shm* shm;
        struct wl_seat *seat;
        struct wl_registry *registry;
        u32 mouse_enter_serial;
        struct wl_cursor_theme* wl_cursor_theme;
        struct wl_surface* cursor_surface;
		struct xkb_compose_state* composeState;

        DF_Window* kbOwner;
		DF_Window* mouseOwner; /* what window has access to the mouse */

		struct df_libdecor* decorContext; /* shared by every window in the context */
		void* libdecorHandle;
		PFN_DF_libdecor_new libdecor_new;
		PFN_DF_libdecor_unref libdecor_unref;
		PFN_DF_libdecor_get_fd libdecor_get_fd;
		PFN_DF_libdecor_dispatch libdecor_dispatch;
		PFN_DF_libdecor_decorate libdecor_decorate;
		PFN_DF_libdecor_frame_unref libdecor_frame_unref;
		PFN_DF_libdecor_frame_set_app_id libdecor_frame_set_app_id;
		PFN_DF_libdecor_frame_set_title libdecor_frame_set_title;
		PFN_DF_libdecor_frame_set_minimized libdecor_frame_set_minimized;
		PFN_DF_libdecor_frame_set_fullscreen libdecor_frame_set_fullscreen;
		PFN_DF_libdecor_frame_unset_fullscreen libdecor_frame_unset_fullscreen;
		PFN_DF_libdecor_frame_map libdecor_frame_map;
		PFN_DF_libdecor_frame_commit libdecor_frame_commit;
		PFN_DF_libdecor_frame_set_min_content_size libdecor_frame_set_min_content_size;
		PFN_DF_libdecor_frame_set_max_content_size libdecor_frame_set_max_content_size;
		PFN_DF_libdecor_frame_set_maximized libdecor_frame_set_maximized;
		PFN_DF_libdecor_frame_unset_maximized libdecor_frame_unset_maximized;
		PFN_DF_libdecor_frame_set_capabilities libdecor_frame_set_capabilities;
		PFN_DF_libdecor_frame_unset_capabilities libdecor_frame_unset_capabilities;
		PFN_DF_libdecor_frame_set_visibility libdecor_frame_set_visibility;
		PFN_DF_libdecor_frame_is_visible libdecor_frame_is_visible;
		PFN_DF_libdecor_frame_get_xdg_toplevel libdecor_frame_get_xdg_toplevel;
		PFN_DF_libdecor_frame_get_xdg_surface libdecor_frame_get_xdg_surface;
		PFN_DF_libdecor_configuration_get_content_size libdecor_configuration_get_content_size;
		PFN_DF_libdecor_configuration_get_window_state libdecor_configuration_get_window_state;
		PFN_DF_libdecor_state_new libdecor_state_new;
		PFN_DF_libdecor_state_free libdecor_state_free;

		u32 last_key;  /* wayland key repeat data */
		i32 wl_repeat_info_rate, wl_repeat_info_delay;
		u32 last_key_time;

		DF_Bool useWaylandBool;
    #endif
    #ifdef DF_WINDOWS
        HINSTANCE instance;
		WNDCLASSW wndClass;
		HWND helperWindow;
		wchar_t wideClassName[256];
    #endif
    df_monitors monitors;

    #ifdef DF_UNIX
	    int eventWait_forceStop[3];
		DF_DataTransfer* unixClipboard;
    #endif

    #ifdef DF_MACOS
    void* NSApp;
	i64 flash;
	void* customViewClasses[2]; /* NSView and NSOpenGLView  */
	void* customNSAppDelegateClass;
	void* customWindowDelegateClass;
	void* customWindowClass;
	void* customNSAppDelegate;
	void* tisBundle;
    #endif

	#ifdef DF_OPENGL
		void* nativeGL_handle;
		df_proc (*glGetProcAddress)(const char*);
	#endif
	#ifdef DF_EGL
		void* EGL_display;
		void* EGL_handle;
		df_proc (*eglGetProcAddress)(const char*);
	#endif
	#ifdef DF_VULKAN
		void* vulkan_handle;
		df_proc (*vkGetInstanceProcAddress)(void*, const char*);
		#if defined(DF_X11)
			df_vk_create_xlib_surface_khr_proc vkCreateXlibSurfaceKHR;
			df_vk_get_physical_device_xlib_presentation_support_khr_proc vkGetPhysicalDeviceXlibPresentationSupportKHR;
		#endif
		#ifdef DF_WAYLAND
			df_vk_create_wayland_surface_khr_proc vkCreateWaylandSurfaceKHR;
			df_vk_get_physical_device_wayland_presentation_support_khr_proc vkGetPhysicalDeviceWaylandPresentationSupportKHR;
		#endif

		#ifdef DF_WINDOWS
			df_vk_create_win32_surface_khr_proc vkCreateWin32SurfaceKHR;
			df_vk_get_physical_device_win32_presentation_support_khr_proc vkGetPhysicalDeviceWin32PresentationSupportKHR;
		#endif
	#endif

	DF_Bool rawMouse; /* global raw mouse toggle */

	DF_WindowState windowState; /*! for checking window state events */

	DF_KEY_STATE mouseButtons[DF_MOUSE_FINAL];
	DF_KEY_STATE keyboard[DF_KEY_FINAL];
	float scrollX, scrollY;
	float vectorX, vectorY;
};
#endif /* DF_PLATFORM_NATIVE_H */

#ifdef DF_IMPLEMENTATION

#ifndef DF_NO_MATH
#include <math.h>
#endif

#if defined(DF_MACOS) || defined(DF_UNIX)
	#include <dlfcn.h>
#endif

/* global private API */

/* for C++ / C89 */
DF_Window* df_create_window_platform(const char* name, DF_WindowFlags flags, DF_Window* win);
void df_window_close_platform(DF_Window* win);
DF_Bool df_window_set_mouse_platform(DF_Window* win, df_mouse* mouse);
void df_window_show_platform(DF_Window* win);
void df_window_restore_platform(DF_Window* win);
void df_window_minimize_platform(DF_Window* win);
void df_window_move_platform(DF_Window* win, i32 x, i32 y);
void df_window_resize_platform(DF_Window* win, i32 w, i32 h);
void df_window_maximize_platform(DF_Window* win);
void df_window_set_fullscreen_platform(DF_Window* win, DF_Bool fullscreen);
void df_window_set_flags_internal(DF_Window* win, DF_WindowFlags flags, DF_WindowFlags cmpFlags);

void DF_INIT_KEYCODES(void);
void DF_INIT_KEYCODES_PLATFORM(void);
void df_reset_prev_state(void);
void df_reset_key(void);
void DF_KEY_UPDATE_KEY_MODS_EX(DF_Window* win, DF_Bool capital, DF_Bool numlock, DF_Bool control, DF_Bool alt, DF_Bool shift, DF_Bool super, DF_Bool scroll);
void DF_KEY_UPDATE_KEY_MODS(DF_Window* win, DF_Bool capital, DF_Bool numlock, DF_Bool scroll);
void df_window_show_mouse_flags(DF_Window* win, DF_Bool show);
void DF_KEY_UPDATE_KEY_MOD(DF_Window* win, DF_Keymod mod, DF_Bool value);

DF_Bool df_load_gl(void);
void df_unload_gl(void);
DF_Bool df_load_egl(void);
void df_unload_egl(void);
DF_Bool df_load_vulkan(void);
void df_unload_vulkan(void);

void df_monitors_refresh(void);
DF_MonitorNode* df_monitors_add(const DF_Monitor* mon);
void df_monitors_remove(DF_MonitorNode* node, DF_MonitorNode* prev);
void df_monitor_node_free(DF_MonitorNode* node);

void DF_WINDOW_MAXIMIZED_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h);
void DF_WINDOW_MINIMIZED_CALLBACK(DF_Window* win);
void DF_WINDOW_RESTORED_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h);
void DF_WINDOW_MOVED_CALLBACK(DF_Window* win, i32 x, i32 y);
void DF_WINDOW_RESIZED_CALLBACK(DF_Window* win, i32 w, i32 h);
void DF_WINDOW_CLOSE_CALLBACK(DF_Window* win);
void DF_MOUSE_ICON_MOTION_CALLBACK(DF_Window* win, i32 x, i32 y);
void df_raw_motion_callback(DF_Window* win, float x, float y);
void DF_WINDOW_REFRESH_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h);
void DF_WINDOW_FOCUS_CALLBACK(DF_Window* win, DF_Bool inFocus);
void DF_MOUSE_ICON_NOTIFY_CALLBACK(DF_Window* win, i32 x, i32 y, DF_Bool status);
void df_data_drop_callback(DF_Window* win, const char* data, size_t count, DF_DataTransferType dataType);
void df_data_drag_callback(DF_Window* win, DF_DataTransferType dataType, DF_DndActionType action, i32 x, i32 y);
void DF_KEY_CHAR_CALLBACK(DF_Window* win, u32 codepoint);
void DF_KEY_CALLBACK(DF_Window* win, DF_Key key, DF_Keymod mod, DF_Bool repeat, DF_Bool press);
void DF_MOUSE_ICON_BUTTON_CALLBACK(DF_Window* win, DF_MouseButton button, DF_Bool press);
void DF_MOUSE_ICON_SCROLL_CALLBACK(DF_Window* win, float x, float y);
void df_scale_updated_callback(DF_Window* win, float scaleX, float scaleY);
void df_monitor_callback(DF_Window* win, const DF_Monitor* monitor, DF_Bool connected);

void df_set_bit(u32* var, u32 mask, DF_Bool set);
void df_split_bpp(u32 bpp, DF_MonitorMode* mode);

void df_window_capture_mouse_platform(DF_Window* win, DF_Bool state);
void df_window_set_raw_mouse_mode_platform(DF_Window *win, DF_Bool state);

void df_copy_image_data64(u8* dest_data, i32 w, i32 h, DF_Format dest_format,
							u8* src_data, DF_Format src_format, DF_Bool is64bit, df_convert_image_data_func func);

#if defined(DF_OPENGL) || defined(DF_EGL)
typedef struct df_attrib_stack {
	i32* attribs;
	size_t count;
	size_t max;
} df_attrib_stack;
void df_attrib_stack_init(df_attrib_stack* stack, i32* attribs, size_t max);
void df_attrib_stack_push_attrib(df_attrib_stack* stack, i32 attrib);
void df_attrib_stack_push_attribs(df_attrib_stack* stack, i32 attrib1, i32 attrib2);

DF_Bool df_extension_supported_str(const char* extensions, const char* ext, size_t len);
#endif

#ifndef DF_EGL
DF_Bool df_load_egl(void) { return DF_FALSE; }
void df_unload_egl(void) { }
#endif

#ifndef DF_OPENGL
DF_Bool df_load_gl(void) { return DF_FALSE; }
void df_unload_gl(void) { }
#endif

#ifndef DF_VULKAN
DF_Bool df_load_vulkan(void) { return DF_FALSE; }
void df_unload_vulkan(void) { }
#endif

#ifdef DF_X11
DF_Bool DF_XCreateWindow (XVisualInfo visual, const char* name, DF_WindowFlags flags, DF_Window* win);
char* DF_XGetWindowName(Window window);
#endif
#ifdef DF_MACOS
void df_osx_init_view(DF_Window* win, void* view);

	#ifdef DF_OPENGL
	void df_copy_context_osx_open_gl(DF_GlContext* ctx, DF_GlContext* newCtx);
	#endif
#endif
/* end of global private API defs */

DF_Info* df_plat = NULL;
void df_set_info(DF_Info* info) { df_plat = info; }
DF_Info* df_get_info(void) { return df_plat; }


void* df_alloc(size_t size) { return DF_ALLOC(size); }
void df_free(void* ptr) { DF_FREE(ptr); }

void df_set_raw_mouse_mode(DF_Bool state) {
	df_plat->rawMouse = state;
	df_window_set_raw_mouse_mode_platform(df_plat->root, state);
}

const DF_DataTransfer* df_read_clipboard(DF_DataTransferType requestedType) {
	DF_DataTransfer data_check;
	DF_Bool ret = df_read_clipboard_ptr(requestedType, NULL, 0, &data_check);
	if (ret == DF_FALSE || data_check.length == 0) return df_plat->clipboard;

	u8* cont_data = (u8*)DF_ALLOC(sizeof(DF_DataTransfer) + (size_t)data_check.length);
	DF_ASSERT(cont_data != NULL);

	DF_DataTransfer* data = (DF_DataTransfer*)(void*)cont_data;
	ret = df_read_clipboard_ptr(requestedType, (u8*)&cont_data[sizeof(DF_DataTransfer) - 1], data_check.length, data);

	if (ret == DF_FALSE || data->length == 0) {
		DF_FREE(cont_data);
		data = NULL;
	} else if (df_plat->clipboard) {
		DF_FREE(df_plat->clipboard);
	}

	df_plat->clipboard = data;

	return df_plat->clipboard;
}

const DF_DataTransfer* df_read_clipboard_string(void)  { return df_read_clipboard(DF_DATA_TEXT); }
DF_Bool df_read_clipboard_string_ptr(u8* buffer, size_t capacity, DF_DataTransfer* data) { return df_read_clipboard_ptr(DF_DATA_TEXT, buffer, capacity, data); }

/* generic DF defines */
void DF_INIT_KEYCODES(void) {
	DF_MEMZERO(df_plat->keycodes, sizeof(df_plat->keycodes));
	DF_INIT_KEYCODES_PLATFORM();
	size_t i, y;
    for (i = DF_KEY_SPACE; i < DF_KEY_COUNT; i++) {
        for (y = 0; y < (sizeof(df_plat->keycodes) / sizeof(DF_Key)); y++) {
            if (df_plat->keycodes[y] == i) {
                df_plat->apiKeycodes[i] = (u32)y;
                break;
            }
        }
    }


    df_reset_key();
}

DF_Key df_key_from_native(u32 keycode) {
    /* make sure the key isn't out of bounds */
	if (keycode > (sizeof(df_plat->keycodes) / sizeof(DF_Key)))
		return 0;

	return df_plat->keycodes[keycode];
}

u32 df_key_to_native(DF_Key keycode) {
	/* make sure the key isn't out of bounds */
	return df_plat->apiKeycodes[keycode];
}

void df_reset_key(void) { DF_MEMZERO(df_plat->keyboard, sizeof(df_plat->keyboard)); }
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

void df_set_dual_event_callback(DF_EventType type, df_generic_func func, df_generic_func* first, df_generic_func* second) {
	df_generic_func func1 = df_set_event_callback(type, func);
	df_generic_func func2 = df_set_event_callback(type + 1, func);

	if (first) *first = func1;
	if (second) *second = func2;
}

void df_set_all_event_callbacks(df_generic_func func, DF_Callbacks* callbacks) {
	for (DF_EventType i = DF_EVENT_NONE + 1; i < DF_EVENT_COUNT; i++) {
		if (callbacks) callbacks->arr[i] = df_plat->callbacks[i];
		df_set_event_callback(i, func);
	}
}

df_debug_func df_set_debug_callback(df_debug_func func) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

	df_debug_func prev = df_plat->debugCallbackSrc;
	df_plat->debugCallbackSrc = func;
	return prev;
}

void df_event_queue_push_and_call(const DF_Event* event) {
	DF_ASSERT(event->type > DF_EVENT_NONE && event->type < DF_EVENT_COUNT);
	if (df_plat->callbacks[event->type]) (df_plat->callbacks[event->type])(event);
	df_event_queue_push(event);
}

void DF_WINDOW_MAXIMIZED_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h) {
	win->internal.flags |= DF_WINDOW_MAXIMIZE;
	win->x = x;
	win->y = y;
	win->w = w;
	win->h = h;

	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MAXIMIZED_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_WINDOW_MAXIMIZED;
	event.update.x = x;
	event.update.y = y;
	event.update.w = w;
	event.update.h = h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_MINIMIZED_CALLBACK(DF_Window* win) {
	win->internal.flags |= DF_WINDOW_MINIMIZE;

	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MINIMIZED_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_WINDOW_MINIMIZED;
	event.update.x = win->x;
	event.update.y = win->y;
	event.update.w = win->w;
	event.update.h = win->h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_RESTORED_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h) {
	win->internal.flags &= ~(u32)DF_WINDOW_MINIMIZE;
	win->x = x;
	win->y = y;
	win->w = w;
	win->h = h;

	if (df_window_is_maximized(win) == DF_FALSE) win->internal.flags &= ~(u32)DF_WINDOW_MAXIMIZE;

	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_RESTORED_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_WINDOW_RESTORED;
	event.update.x = x;
	event.update.y = y;
	event.update.w = w;
	event.update.h = h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_MOVED_CALLBACK(DF_Window* win, i32 x, i32 y) {
	win->x = x;
	win->y = y;
	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_MOVED_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_WINDOW_MOVED;
	event.update.x = x;
	event.update.y = y;
	event.update.w = win->w;
	event.update.h = win->h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_RESIZED_CALLBACK(DF_Window* win, i32 w, i32 h) {
	win->w = w;
	win->h = h;

	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_RESIZED_FLAG)) return;
	DF_Event event;
	event.type = DF_EVENT_WINDOW_RESIZED;
	event.update.x = win->x;
	event.update.y = win->y;
	event.update.w = w;
	event.update.h = h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_CLOSE_CALLBACK(DF_Window* win) {
	win->internal.shouldClose = DF_TRUE;

	DF_Event event;
	event.type = DF_EVENT_WINDOW_CLOSE;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_MOTION_CALLBACK(DF_Window* win, i32 x, i32 y) {
	win->internal.lastMouseX = x;
	win->internal.lastMouseY = y;

	if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_MOTION_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_MOUSE_MOTION;
	event.mouse.x = x;
	event.mouse.y = y;
	event.mouse.inWindow = win->internal.mouseInside;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void df_raw_motion_callback(DF_Window* win, float x, float y) {
	df_plat->vectorX = x;
	df_plat->vectorY = y;
	if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_RAW_MOTION_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_MOUSE_RAW_MOTION;
	event.delta.x = x;
	event.delta.y = y;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_REFRESH_CALLBACK(DF_Window* win, i32 x, i32 y, i32 w, i32 h) {
	if (!(win->internal.enabledEvents & DF_EVENT_WINDOW_REFRESH_FLAG)) return;
	DF_Event event;
	event.type = DF_EVENT_WINDOW_REFRESH;
	event.update.x = x;
	event.update.y = y;
	event.update.w = w;
	event.update.h = h;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_WINDOW_FOCUS_CALLBACK(DF_Window* win, DF_Bool inFocus) {
	win->internal.inFocus = inFocus;

	if (win->internal.captureMouse) {
		df_window_capture_mouse_platform(win, inFocus);
	}

	DF_Event event;
	event.common.win = win;
	event.focus.state = inFocus;

	#ifdef DF_MACOS
	if (df_window_is_fullscreen(win)) {
		df_window_set_fullscreen_platform(win, inFocus);
	}
	#endif

	if (inFocus == DF_TRUE) {
		if ((win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE) && win->internal.monitor) {
			df_window_raise(win);
			df_monitor_set_mode(win->internal.monitor, &win->internal.newMode);
		}

		event.type = DF_EVENT_WINDOW_FOCUS_IN;
	} else if (inFocus == DF_FALSE) {
		if ((win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE) && win->internal.monitor) {
			df_window_minimize(win);
			df_monitor_set_mode(win->internal.monitor, &win->internal.oldMode);
		}

		size_t key;
		for (key = DF_KEY_SPACE; key < DF_KEY_COUNT; key++) {
			if (df_is_key_down((u8)key) == DF_FALSE) continue;

			df_plat->keyboard[key].current = DF_FALSE;
			if ((win->internal.enabledEvents & DF_BIT(DF_EVENT_KEY_RELEASED))) {
				DF_KEY_CALLBACK(win, (u8)key, win->internal.mod, DF_FALSE, DF_FALSE);
			}
		}

		df_reset_key();
		event.type = DF_EVENT_WINDOW_FOCUS_OUT;
	}

	event.common.win = win;

	df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_NOTIFY_CALLBACK(DF_Window* win, i32 x, i32 y, DF_Bool status) {
	win->internal.mouseInside = status;
	df_plat->windowState.win = win;

	win->internal.lastMouseX = x;
	win->internal.lastMouseY = y;

	DF_Event event;
	event.common.win = win;
	event.mouse.x = x;
	event.mouse.y = y;
	event.mouse.inWindow = win->internal.mouseInside;

	if (status) {
		if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_ENTER_FLAG)) return;
		df_plat->windowState.mouseEnter =  DF_TRUE;
		df_plat->windowState.win = win;
		event.type = DF_EVENT_MOUSE_ENTER;
	} else {
		if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_LEAVE_FLAG)) return;
		df_plat->windowState.winLeave = win;
		df_plat->windowState.mouseLeave =  DF_TRUE;
		event.type = DF_EVENT_MOUSE_LEAVE;
	}

	df_event_queue_push_and_call(&event);
}

void df_data_drop_callback(DF_Window* win, const char* data, size_t length, DF_DataTransferType dataType) {
	if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG) || !(win->internal.flags & DF_WINDOW_ALLOW_DND))
		return;

	df_plat->windowState.win = win;
	df_plat->windowState.dataDrop = DF_TRUE;
	df_plat->windowState.dataLength = length;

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

	if (df_plat->callbacks[event.type]) (df_plat->callbacks[event.type])(&event);

	if (df_plat->queueEvents == DF_TRUE || df_plat->dndBuild) {
		if (df_plat->dndRoot == NULL) {
			df_plat->dndRoot = (DF_DataDropNode*)DF_ALLOC(sizeof(DF_DataDropNode));
			df_plat->dndCur =	df_plat->dndRoot;
		} else if (df_plat->dndCur) {
			df_plat->dndCur->next = (DF_DataDropNode*)DF_ALLOC(sizeof(DF_DataDropNode));
			df_plat->dndCur = df_plat->dndCur->next;
		} else { DF_ASSERT(0); }

		char* dataCopy = (char*)DF_ALLOC(length);
		DF_MEMCPY(dataCopy, data, length);
		node.data = dataCopy;

		DF_MEMCPY(df_plat->dndCur, &node, sizeof(node));

		event.drop.value = df_plat->dndCur;
		df_event_queue_push(&event);
	}
}

void df_data_drag_callback(DF_Window* win, DF_DataTransferType dataType, DF_DndActionType action, i32 x, i32 y) {
	if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG) || !(win->internal.flags & DF_WINDOW_ALLOW_DND)) return;

	df_plat->windowState.win = win;
	df_plat->windowState.dataDragging = DF_TRUE;
	df_plat->windowState.dropX = x;
	df_plat->windowState.dropY = y;

	DF_Event event;
	event.type = DF_EVENT_DATA_DRAG;
	event.drag.x = x;
	event.drag.y = y;
	event.drag.action = action;
	event.drag.dataType = dataType;
	event.common.win = win;

	df_event_queue_push_and_call(&event);
}

void DF_KEY_CHAR_CALLBACK(DF_Window* win, u32 codepoint) {
	if (!(win->internal.enabledEvents & DF_EVENT_KEY_CHAR_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_KEY_CHAR;
	event.keyChar.value = codepoint;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_KEY_CALLBACK(DF_Window* win, DF_Key key, DF_Keymod mod, DF_Bool repeat, DF_Bool state) {
	DF_Event event;

	if (state) {
		if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG)) return;
		event.type = DF_EVENT_KEY_PRESSED;
	} else {
		if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG)) return;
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

void DF_MOUSE_ICON_BUTTON_CALLBACK(DF_Window* win, DF_MouseButton button, DF_Bool press) {
	DF_Event event;

	if (press) {
		if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG)) return;
		event.type = DF_EVENT_MOUSE_BUTTON_PRESSED;
	} else {
		if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG)) return;
		event.type = DF_EVENT_MOUSE_BUTTON_RELEASED;
	}

	df_plat->mouseButtons[button].prev = df_plat->mouseButtons[button].current;
	df_plat->mouseButtons[button].current = press;

	event.button.value = button;
	event.button.state = press;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void DF_MOUSE_ICON_SCROLL_CALLBACK(DF_Window* win, float x, float y) {
	if (!(win->internal.enabledEvents & DF_EVENT_MOUSE_SCROLL_FLAG)) return;
	df_plat->scrollX = x;
	df_plat->scrollY = y;

	DF_Event event;
	event.type = DF_EVENT_MOUSE_SCROLL;
	event.delta.x = x;
	event.delta.y = y;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void df_scale_updated_callback(DF_Window* win, float scaleX, float scaleY) {
	if (!(win->internal.enabledEvents & DF_EVENT_SCALE_UPDATED_FLAG)) return;

	DF_Event event;
	event.type = DF_EVENT_SCALE_UPDATED;
	event.scale.x = scaleX;
	event.scale.y = scaleY;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

void df_monitor_callback(DF_Window* win, const DF_Monitor* monitor, DF_Bool connected) {
	if (win) {
		if (connected && !(win->internal.enabledEvents & DF_EVENT_MONITOR_CONNECTED_FLAG)) return;
		if (!connected && !(win->internal.enabledEvents & DF_EVENT_MONITOR_DISCONNECTED_FLAG)) return;
	}

	DF_Event event;
	event.type = (connected) ? (DF_EventType)(DF_EVENT_MONITOR_CONNECTED) : (DF_EventType)(DF_EVENT_MONITOR_DISCONNECTED);
	event.monitor.monitor = monitor;
	event.monitor.state = connected;
	event.common.win = win;
	df_event_queue_push_and_call(&event);
}

#ifdef DF_DEBUG
#include <stdio.h>
#endif

void df_debug_callback(DF_DebugType type, DF_ErrorCode code, const char* msg) {
	DF_DebugInfo info;
	info.type = type;
	info.code = code;
	info.msg = msg;

	if (df_plat && df_plat->debugCallbackSrc) df_plat->debugCallbackSrc(&info);

    #ifdef DF_DEBUG
	switch (type) {
		case DF_DEBUG_INFO: DF_PRINTF("DF INFO (%i %i): %s", type, code, msg); break;
		case DF_DEBUG_ERROR: DF_PRINTF("DF DEBUG (%i %i): %s", type, code, msg); break;
		case DF_DEBUG_WARNING: DF_PRINTF("DF WARNING (%i %i): %s", type, code, msg); break;
		default: break;
	}

	DF_PRINTF("\n");
	#endif
}

void df_window_check_mode(DF_Window* win);
void df_window_check_mode(DF_Window* win) {
	if (df_window_is_minimized(win) && (win->internal.enabledEvents & DF_EVENT_WINDOW_MINIMIZED_FLAG)) {
		DF_WINDOW_MINIMIZED_CALLBACK(win);
	} else if (df_window_is_maximized(win) && (win->internal.enabledEvents & DF_EVENT_WINDOW_MAXIMIZED_FLAG)) {
		DF_WINDOW_MAXIMIZED_CALLBACK(win, win->x, win->y, win->w, win->h);
	} else if ((((win->internal.flags & DF_WINDOW_MINIMIZE) && !df_window_is_maximized(win)) ||
				(win->internal.flags & DF_WINDOW_MAXIMIZE && !df_window_is_maximized(win))) && (win->internal.enabledEvents & DF_EVENT_WINDOW_RESTORED_FLAG)) {
		DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);
	}
}

/*
no more event call back defines
*/

size_t df_sizeof_info(void) { return sizeof(DF_Info); }
size_t df_sizeof_native_image(void) { return sizeof(DF_NativeImage); }
size_t df_sizeof_surface(void) { return sizeof(DF_Surface); }
size_t df_sizeof_window(void) { return sizeof(DF_Window); }
size_t df_sizeof_window_src(void) { return sizeof(DF_WindowSrc); }

DF_WindowSrc* df_window_get_src(DF_Window* win) { DF_ASSERT(win); return &win->src; }
DF_Bool df_window_get_position(DF_Window* win, i32* x, i32* y) { DF_ASSERT(win); if (x) *x = win->x; if (y) *y = win->y; return DF_TRUE; }
DF_Bool df_window_get_size(DF_Window* win, i32* w, i32* h) { DF_ASSERT(win); if (w) *w = win->w; if (h) *h = win->h; return DF_TRUE; }
u32 df_window_get_flags(DF_Window* win) { DF_ASSERT(win); return win->internal.flags; }
DF_Key df_window_get_exit_key(DF_Window* win) { DF_ASSERT(win); return win->internal.exitKey; }
void df_window_set_exit_key(DF_Window* win, DF_Key key) { DF_ASSERT(win); win->internal.exitKey = key; }
void df_window_set_enabled_events(DF_Window* win, DF_EventFlag events) { DF_ASSERT(win); win->internal.enabledEvents = events; }
DF_EventFlag df_window_get_enabled_events(DF_Window* win) { DF_ASSERT(win); return win->internal.enabledEvents; }
void df_window_set_disabled_events(DF_Window* win, DF_EventFlag events) { DF_ASSERT(win);   df_window_set_enabled_events(win, (df_all_event_flags) & ~(u32)events);  }
void df_window_set_event_state(DF_Window* win, DF_EventFlag event, DF_Bool state) { DF_ASSERT(win);  df_set_bit(&win->internal.enabledEvents, event, state); }
void* df_window_get_user_ptr(DF_Window* win) { DF_ASSERT(win);  return win->userPtr; }
void df_window_set_user_ptr(DF_Window* win, void* ptr) { DF_ASSERT(win); win->userPtr = ptr; }

DF_Bool df_window_get_size_in_pixels(DF_Window* win, i32* w, i32* h) {
	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon == NULL) return DF_FALSE;

	if (w) *w = (i32)((float)win->w * mon->pixelRatio);
	if (h) *h = (i32)((float)win->h * mon->pixelRatio);

	return DF_TRUE;
}


#if defined(DF_USE_XDL) && defined(DF_X11)
	#define XDL_IMPLEMENTATION
	#include "XDL.h"
#endif

#ifndef DF_NO_STATIC_CONTEXT

i32 df_init(const char* className, DF_InitFlags flags) {
	static DF_Info df_plat_global;
	return DF_INIT_PTR(className, flags, &df_plat_global);
}


void df_deinit(void) { df_deinit_ptr(df_plat); }

#else

DF_Info* df_plat_global;

i32 df_init(const char* className, DF_InitFlags flags) {
	if (df_plat_global != NULL) {
		DF_FREE(df_plat_global);
	}

	df_plat_global = (DF_Info*)DF_ALLOC(sizeof(DF_Info));
	return DF_INIT_PTR(className, flags, &df_plat_global);
}

void df_deinit(void) {
	if (df_plat == df_plat_global) {
		DF_FREE(df_plat_global);
		df_plat_global = NULL;
	}
	df_deinit_ptr(df_plat);
}

#endif

i32 DF_INIT_PLATFORM(const char* className, DF_InitFlags flags);
void df_deinit_platform(void);

i32 DF_INIT_PTR(const char* className, DF_InitFlags flags, DF_Info* info) {
    if (info == df_plat || info == NULL) return 1;

	className = className ? className : "DF";

    df_set_info(info);
    DF_MEMZERO(df_plat, sizeof(DF_Info));

	#if (DF_PREALLOCATED_MONITORS)
		df_plat->monitors.freeList.head = &df_plat->monitors.data[0];
		df_plat->monitors.freeList.cur = df_plat->monitors.freeList.head;

		for (size_t i = 1; i < DF_PREALLOCATED_MONITORS; i++) {
			DF_MonitorNode* newNode = &df_plat->monitors.data[i];
			df_plat->monitors.freeList.cur->next = newNode;
			df_plat->monitors.freeList.cur = df_plat->monitors.freeList.cur->next;
		}
	#endif

    DF_INIT_KEYCODES();
    i32 out = DF_INIT_PLATFORM(className, flags);
	if (out != 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_INFO_GLOBAL, "failed to initialize global context");
		df_deinit_platform();
		DF_MEMZERO(df_plat, sizeof(DF_Info));
	    df_set_info(NULL);
		return out;
	}

	for (size_t i = 0; i < DF_MOUSE_ICON_ICON_COUNT; i++) {
        df_plat->standardMice[i] = df_create_mouse_standard((DF_MouseIcon)i);
	}

	df_poll_monitors();

	if (flags & DF_INIT_OPEN_GL) {
		#ifdef DF_WAYLAND
		if (!(flags & DF_INIT_X11)) {
			flags |= DF_INIT_EGL;
		} else
		#endif

		if (df_load_gl() == DF_FALSE) {
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_FAILED_FUNC_LOAD, "Failed to load the OpenGL library");
			return -1;
		}
	}

	if (flags & DF_INIT_VULKAN) {
		if (df_load_vulkan() == DF_FALSE) {
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_FAILED_FUNC_LOAD, "Failed to load the Vulkan library");
			return -1;
		}
	}

	if (flags & DF_INIT_EGL) {
		if (df_load_egl() == DF_FALSE) {
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_FAILED_FUNC_LOAD, "Failed to load the EGL library");
			return -1;
		}
	}

    df_debug_callback(DF_DEBUG_INFO, DF_INFO_GLOBAL, "global context initialized");

	return out;
}

void df_deinit_ptr(DF_Info* info) {
    if (info == NULL) return;

    df_set_info(info);

	for (DF_MouseIcon i = 0; i < DF_MOUSE_ICON_ICON_COUNT; i++) {
		if (df_plat->standardMice[i]) df_free_mouse(df_plat->standardMice[i]);
	}

	df_free_monitors();

	df_debug_callback(DF_DEBUG_INFO, DF_INFO_GLOBAL, "global context deinitialized");
	df_deinit_platform();

	df_unload_egl();
	df_unload_gl();

    df_plat->root = NULL;
	df_plat->cur = NULL;
    df_plat->windowCount = 0;
    df_set_info(NULL);
}

DF_Window* df_window_create(const char* name, i32 x, i32 y, i32 w, i32 h, DF_WindowFlags flags) {
	DF_Window* win = (DF_Window*)DF_ALLOC(sizeof(DF_Window));
	DF_ASSERT(win != NULL);
	DF_Window* ret = df_create_window_ptr(name, x, y, w, h, flags, win);
	if (ret == NULL) DF_FREE(win);
	return ret;
}

void df_window_close(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_window_close_ptr(win);
	DF_FREE(win);
}

DF_Window* df_create_window_ptr(const char* name, i32 x, i32 y, i32 w, i32 h, DF_WindowFlags flags, DF_Window* win) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	DF_ASSERT(win != NULL);
	if (name == NULL) name = "\0";

#ifndef DF_OPENGL
	if ((flags & DF_WINDOW_OPEN_GL)) {
		df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "cannot create an OpenGL context if DF is not compiled with OpenGL support via DF_OPENGL");
		flags &= (DF_WindowFlags)~DF_WINDOW_OPEN_GL;
	}
#endif
#ifndef DF_EGL
	if ((flags & DF_WINDOW_EGL)) {
		df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "cannot create an EGL context if DF is not compiled with EGL support via DF_EGL");
		flags &= (DF_WindowFlags)~DF_WINDOW_EGL;
	}
#endif

	DF_MEMZERO(win, sizeof(DF_Window));

	DF_WindowFlags reservedFlags = flags & (DF_WINDOW_SCALE_TO_MONITOR | DF_WINDOW_FULLSCREEN_EXCLUSIVE | DF_WINDOW_FULLSCREEN_BORDERLESS);

	/* set and init the new window's data */
	win->x = x;
	win->y = y;
	win->w = w;
	win->h = h;
	win->internal.mouse = df_plat->standardMice[DF_MOUSE_ICON_NORMAL];
	win->internal.flags = flags & ~reservedFlags;
	/* default chrome: everything on; DF_WINDOW_NO_BORDER means no
	   decorations at all (the taskbar button is kept, matching the
	   historical borderless behavior) */
	win->internal.chrome = (flags & DF_WINDOW_NO_BORDER)
		? (DF_Chrome)DF_CHROME_TASKBAR : (DF_Chrome)DF_CHROME_ALL;
	win->internal.enabledEvents = df_all_event_flags;
	win->next = NULL;

	DF_Window* ret = df_create_window_platform(name, win->internal.flags, win);
	if (ret == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "failed to create a window");
		return NULL;
	}

	/* the window list only holds created windows */
	df_plat->windowCount++;
	if (df_plat->root == NULL) {
		df_set_root_window(win);
		df_plat->cur = df_plat->root;
	} else {
		df_plat->cur->next = win;
	}

#ifdef DF_OPENGL
	win->src.gfxType = 0;
	if (flags & DF_WINDOW_OPEN_GL) {
		DF_GlContext* context = df_create_context_open_gl(df_get_global_hints_open_gl());
		if (context) df_window_set_context_open_gl(win, context);
	}
#endif

#ifdef DF_EGL
	if (!(flags & DF_WINDOW_OPEN_GL)) win->src.gfxType = 0;
	if (flags & DF_WINDOW_EGL) {
		DF_EglContext* context = df_create_context_egl(df_get_global_hints_open_gl());
		if (context) df_window_set_context_egl(win, context);
	}
#endif

	df_window_set_flags_internal(win, flags, 0);

#ifdef DF_WAYLAND
	/* recieve all events needed to configure the surface */
	/* also gets the wl_outputs */
	if (df_using_wayland()) {
		wl_display_roundtrip(df_plat->wl_display);
		/* NOTE: this is a hack so that way wayland spawns a window, even if nothing is drawn */
		if (!(flags & DF_WINDOW_OPEN_GL) && !(flags & DF_WINDOW_EGL)) {
			u8* data = (u8*)DF_ALLOC((u32)(win->w * win->h * 3));
			DF_MEMZERO(data, (u32)(win->w * win->h * 3) * sizeof(u8));
			DF_Surface* surface = df_create_surface(data, win->w, win->h, DF_FORMAT_BGR8);
			df_window_blit_surface(win, surface);
			DF_FREE(data);
			df_surface_free(surface);
		}
	}
#endif

	if (!(flags & DF_WINDOW_HIDE_MOUSE)) {
		df_window_set_mouse_default(win);
	}

	df_window_set_name(win, name);
	if (!(flags & DF_WINDOW_HIDE)) {
		flags |= DF_WINDOW_HIDE;
		df_window_show(win);
	} else if ((flags & DF_WINDOW_MAXIMIZE) || (flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE) || (flags & DF_WINDOW_FULLSCREEN_BORDERLESS)) {
		df_window_hide(win);
	}

	df_debug_callback(DF_DEBUG_INFO, DF_INFO_WINDOW, "a new window was created");

	return ret;
}

void df_window_close_ptr(DF_Window* win) {
	DF_ASSERT(win != NULL);
	if ((win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE) && win->internal.monitor) {
		df_monitor_set_mode(win->internal.monitor, &win->internal.oldMode);
	}

	if (win->internal.captureMouse) {
		df_window_capture_mouse(win, DF_FALSE);
	}

	#ifdef DF_EGL
	if ((win->src.gfxType & df_gfx_egl) && win->src.ctx.egl) {
		DF_EglContext* ctx = win->src.ctx.egl;
		df_window_set_context_egl(win, NULL);
		df_delete_context_egl(ctx);
	}
	#endif

	#ifdef DF_OPENGL
	if ((win->src.gfxType & df_gfx_native_open_gl) && win->src.ctx.native) {
		DF_GlContext* ctx = win->src.ctx.native;
		df_window_set_context_open_gl(win, NULL);
		df_delete_context_open_gl(ctx);
	}
	#endif

	df_window_close_platform(win);

	if (df_plat->root == win) {
		df_plat->root = win->next;
		if (df_plat->cur == win) df_plat->cur = NULL;
	} else if (df_plat->cur == win) {
		DF_Window* cur;
		for (cur = df_plat->root; cur->next && cur->next != win; cur = cur->next);
		df_plat->cur = cur;
	}

	if (df_plat->clipboard != NULL)
		DF_FREE(df_plat->clipboard);
	df_plat->clipboard = NULL;

	df_plat->windowCount--;
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_WINDOW, "a window was freed");
}

void df_set_queue_events(DF_Bool queue) {  df_plat->queueEvents = DF_BOOL(queue); }

void df_event_queue_flush(void) { df_plat->eventLen = 0; }

void df_event_queue_push(const DF_Event* event) {
	if (df_plat->queueEvents == DF_FALSE) return;
	DF_ASSERT(df_plat->eventLen >= 0);

	if (df_plat->eventLen >= df_max_events) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EVENT_QUEUE, "Event queue limit 'df_max_events' has been reached automatically flushing queue.");
		df_event_queue_flush();
		return;
	}

	i32 eventTop = (df_plat->eventBottom + df_plat->eventLen) % df_max_events;
	df_plat->eventLen += 1;
	df_plat->events[eventTop] = *event;
}

DF_Event* df_event_queue_pop(void) {
	DF_ASSERT(df_plat->eventLen >= 0 && df_plat->eventLen <= df_max_events);
	DF_Event* ev;

	if (df_plat->eventLen == 0) {
		return NULL;
	}

	ev = &df_plat->events[df_plat->eventBottom];
	df_plat->eventLen -= 1;
    df_plat->eventBottom = (df_plat->eventBottom + 1) % df_max_events;

	return ev;
}

DF_Bool df_check_event(DF_Event* event) {
	if (df_plat->eventLen == 0 && df_plat->polledEvents == DF_FALSE) {
		df_plat->queueEvents = DF_TRUE;
		df_poll_events();
		df_plat->polledEvents = DF_TRUE;
	}

	if (df_check_queued_event(event) == DF_FALSE) {
		df_plat->polledEvents = DF_FALSE;
		return DF_FALSE;
	}

	return DF_TRUE;
}

DF_Bool df_check_queued_event(DF_Event* event) {
	DF_Event* ev;
	df_plat->queueEvents = DF_TRUE;
	/* check queued events */
	ev = df_event_queue_pop();
	if (ev != NULL) {
		*event = *ev;
		return DF_TRUE;
    }

	return DF_FALSE;
}

void df_reset_prev_state(void) {
	size_t i; /*!< reset each previous state  */
    for (i = DF_KEY_SPACE; i < DF_KEY_COUNT; i++) df_plat->keyboard[i].prev = df_plat->keyboard[i].current;
    for (i = 0; i < DF_MOUSE_FINAL; i++) df_plat->mouseButtons[i].prev = df_plat->mouseButtons[i].current;
	df_plat->scrollX = 0.0f;
	df_plat->scrollY = 0.0f;
	df_plat->vectorX = (float)0.0f;
	df_plat->vectorY = (float)0.0f;
	DF_MEMZERO(&df_plat->windowState, sizeof(df_plat->windowState));

	for (DF_DataDropNode* node = df_plat->dndRoot; node; ) {
		DF_DataDropNode* next = node->next;
		DF_FREE(node);
		node = next;
	}

	df_plat->dndRoot = NULL;
	df_plat->dndCur = NULL;
}

DF_Bool df_is_key_pressed(DF_Key key) {
	DF_ASSERT(df_plat != NULL);
    return df_plat->keyboard[key].current && !df_plat->keyboard[key].prev;
}
DF_Bool df_is_key_down(DF_Key key) {
	DF_ASSERT(df_plat != NULL);
	return df_plat->keyboard[key].current;
}
DF_Bool df_is_key_released(DF_Key key) {
	DF_ASSERT(df_plat != NULL);
	return !df_plat->keyboard[key].current && df_plat->keyboard[key].prev;
}


DF_Bool df_is_mouse_pressed(DF_MouseButton button) {
	DF_ASSERT(df_plat != NULL);
	return df_plat->mouseButtons[button].current && !df_plat->mouseButtons[button].prev;
}
DF_Bool df_is_mouse_down(DF_MouseButton button) {
	DF_ASSERT(df_plat != NULL);
	return df_plat->mouseButtons[button].current;
}
DF_Bool df_is_mouse_released(DF_MouseButton button) {
	DF_ASSERT(df_plat != NULL);
	return !df_plat->mouseButtons[button].current && df_plat->mouseButtons[button].prev;
}

void df_get_mouse_scroll(float* x, float* y) {
	DF_ASSERT(df_plat != NULL);
	if (x) *x = df_plat->scrollX;
	if (y) *y = df_plat->scrollY;
}

void df_get_mouse_vector(float* x, float* y) {
	DF_ASSERT(df_plat != NULL);
	if (x) *x = df_plat->vectorX;
	if (y) *y = df_plat->vectorY;
}

DF_Bool df_window_did_mouse_leave(DF_Window* win) { return df_plat->windowState.winLeave == win && df_plat->windowState.mouseLeave; }
DF_Bool df_window_did_mouse_enter(DF_Window* win) { return df_plat->windowState.win == win && df_plat->windowState.mouseEnter; }
DF_Bool df_window_is_mouse_inside(DF_Window* win) { return win->internal.mouseInside;  }

DF_Bool df_window_is_data_dragging(DF_Window* win) { return df_window_get_data_drag(win, (i32*)NULL, (i32*)NULL); }
DF_Bool df_window_did_data_drop(DF_Window* win) { return df_window_get_data_drop(win) != NULL;}


DF_Bool df_window_get_data_drag(DF_Window* win, i32* x, i32* y) {
	if (df_plat->windowState.win != win || df_plat->windowState.dataDragging == DF_FALSE) return DF_FALSE;
	if (x) *x = df_plat->windowState.dropX;
	if (y) *y =  df_plat->windowState.dropY;
	return DF_TRUE;
}
DF_DataDropNode* df_window_get_data_drop(DF_Window* win) {
	if (df_plat->windowState.win != win || df_plat->windowState.dataDrop == DF_FALSE) return NULL;
	return df_plat->dndRoot;
}

DF_Bool df_window_check_event(DF_Window* win, DF_Event* event) {
	if (df_plat->eventLen == 0 && df_plat->polledEvents == DF_FALSE) {
		df_plat->queueEvents = DF_TRUE;
		df_poll_events();
		df_plat->polledEvents = DF_TRUE;
	}

	if (df_window_check_queued_event(win, event) == DF_FALSE) {
		df_plat->polledEvents = DF_FALSE;
		return DF_FALSE;
	}

	return DF_TRUE;
}

DF_Bool df_window_check_queued_event(DF_Window* win, DF_Event* event) {
	DF_Event* ev;
	DF_ASSERT(win != NULL);
	df_plat->queueEvents = DF_TRUE;
	/* check queued events */
	ev = df_window_event_queue_pop(win);
	if (ev == NULL) return DF_FALSE;

	*event = *ev;
	return DF_TRUE;
}

DF_Event* df_window_event_queue_pop(DF_Window* win) {
	DF_Event* ev = df_event_queue_pop();
	if (ev == NULL) return ev;

	for (i32 i = 1; i < df_plat->eventLen && ev->common.win != win && ev->common.win != NULL; i++) {
		df_event_queue_push(ev);
		ev = df_event_queue_pop();
	}

	if (ev->common.win != win && ev->common.win != NULL) {
		df_event_queue_push(ev);
		return NULL;
	}

	return ev;
}

void df_set_root_window(DF_Window* win) { df_plat->root = win; }
DF_Window* df_get_root_window(void) { return df_plat->root; }

void df_window_set_flags_internal(DF_Window* win, DF_WindowFlags flags, DF_WindowFlags cmpFlags) {
	if (flags & DF_WINDOW_NO_BORDER)            df_window_set_border(win, 0);
	else if (cmpFlags & DF_WINDOW_NO_BORDER)    df_window_set_border(win, 1);
	if (flags & DF_WINDOW_MAXIMIZE)            df_window_maximize(win);
	else if (cmpFlags & DF_WINDOW_MAXIMIZE)    df_window_restore(win);
	if (flags & DF_WINDOW_MINIMIZE)            df_window_minimize(win);
	else if (cmpFlags & DF_WINDOW_MINIMIZE)    df_window_restore(win);
	if (flags & DF_WINDOW_CENTER)              df_window_center(win);
	if (flags & DF_WINDOW_CENTER_CURSOR)        df_window_move_mouse(win, win->x + (win->w / 2), win->y + (win->h / 2));
	if (flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE)          df_window_set_fullscreen(win, DF_FULLSCREEN_EXCLUSIVE);
	else if (cmpFlags & DF_WINDOW_FULLSCREEN_EXCLUSIVE)  df_window_set_fullscreen(win, 0);
	if (flags & DF_WINDOW_FULLSCREEN_BORDERLESS) df_window_set_fullscreen(win, DF_FULLSCREEN_BORDERLESS);
	else if (cmpFlags & DF_FULLSCREEN_BORDERLESS)  df_window_set_fullscreen(win, 0);
	if (flags & DF_WINDOW_HIDE_MOUSE)           df_window_show_mouse(win, 0);
	else if (cmpFlags & DF_WINDOW_HIDE_MOUSE)   df_window_show_mouse(win, 1);
	if (flags & DF_WINDOW_HIDE)                df_window_hide(win);
	else if (cmpFlags & DF_WINDOW_HIDE)        df_window_show(win);
	if (flags & DF_WINDOW_FLOATING)            df_window_set_floating(win, 1);
	else if (cmpFlags & DF_WINDOW_FLOATING)    df_window_set_floating(win, 0);
	if (flags & DF_WINDOW_RAW_MOUSE)			df_window_set_raw_mouse_mode(win, DF_TRUE);
	else if (cmpFlags & DF_WINDOW_RAW_MOUSE)	df_window_set_raw_mouse_mode(win, DF_FALSE);
	if (flags & DF_WINDOW_CAPTURE_MOUSE)			df_window_capture_raw_mouse(win, DF_TRUE);
	else if (cmpFlags & DF_WINDOW_CAPTURE_MOUSE)	df_window_capture_mouse(win, DF_FALSE);
	if (flags & DF_WINDOW_FOCUS)               df_window_focus(win);
	if (flags & DF_WINDOW_SCALE_TO_MONITOR)      df_window_scale_to_monitor(win);

	if (flags & DF_WINDOW_NO_RESIZE) {
	    df_window_set_max_size(win, win->w, win->h);
	    df_window_set_min_size(win, win->w, win->h);
	} else if (cmpFlags & DF_WINDOW_NO_RESIZE) {
		df_window_set_max_size(win, 0, 0);
		df_window_set_min_size(win, 0, 0);
	}

	win->internal.flags = flags;

	/* a resize-lock change alters the effective chrome: the sizing
	   frame and maximize button are masked off while locked */
	if ((flags ^ cmpFlags) & DF_WINDOW_NO_RESIZE)
		df_window_update_chrome(win);
}


void df_window_set_flags(DF_Window* win, DF_WindowFlags flags) { df_window_set_flags_internal(win, flags, win->internal.flags); }

void df_window_set_chrome(DF_Window* win, DF_Chrome mask) {
	DF_ASSERT(win != NULL);
	win->internal.chrome = mask;
	/* keep the legacy borderless flag in sync: it means "no
	   decorations at all" (the taskbar button doesn't count) */
	df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER,
		((mask & DF_CHROME_DECOR) == 0) ? DF_TRUE : DF_FALSE);
	df_window_update_chrome(win);
}

DF_Chrome df_window_get_chrome(DF_Window* win) {
	DF_ASSERT(win != NULL);
	return win->internal.chrome;
}

DF_Bool df_window_is_in_focus(DF_Window* win) {
#ifdef DF_WASM
    return DF_TRUE;
#else
    return DF_BOOL(win->internal.inFocus);
#endif
}

void df_set_build_dnd(DF_Bool state) { df_plat->dndBuild = state; }

DF_Bool df_window_get_mouse(DF_Window* win, i32* x, i32* y) {
	DF_ASSERT(win != NULL);
	if (x) *x = win->internal.lastMouseX;
	if (y) *y = win->internal.lastMouseY;
	return DF_TRUE;
}

DF_Bool df_window_is_key_pressed(DF_Window* win, DF_Key key) { return df_is_key_pressed(key)  && df_window_is_in_focus(win); }
DF_Bool df_window_is_key_down(DF_Window* win, DF_Key key) { return df_is_key_down(key) && df_window_is_in_focus(win); }
DF_Bool df_window_is_key_released(DF_Window* win, DF_Key key) { return df_is_key_released(key) && df_window_is_in_focus(win); }

DF_Bool df_window_is_mouse_pressed(DF_Window* win, DF_MouseButton button) { return df_is_mouse_pressed(button) && df_window_is_in_focus(win); }
DF_Bool df_window_is_mouse_down(DF_Window* win, DF_MouseButton button) { return df_is_mouse_down(button) && df_window_is_in_focus(win); }
DF_Bool df_window_is_mouse_released(DF_Window* win, DF_MouseButton button) { return df_is_mouse_released(button) && df_window_is_in_focus(win); }



#ifndef DF_X11
void* df_get_display_x11(void) { return NULL; }
u64 df_window_get_window_x11(DF_Window* win) { DF_UNUSED(win); return 0; }
#endif

#ifndef DF_WAYLAND
struct wl_display* df_get_display_wayland(void) { return NULL; }
struct wl_surface* df_window_get_window_wayland(DF_Window* win) { DF_UNUSED(win); return NULL; }
DF_Bool df_using_wayland(void) { return DF_FALSE; }
#endif

#ifndef DF_WINDOWS
void* df_window_get_hwnd(DF_Window* win) { DF_UNUSED(win); return NULL; }
void* df_window_get_hdc(DF_Window* win) { DF_UNUSED(win); return NULL; }
#endif

#ifndef DF_MACOS
void* df_window_get_view_osx(DF_Window* win) { DF_UNUSED(win); return NULL; }
void df_window_set_layer_osx(DF_Window* win, void* layer) { DF_UNUSED(win); DF_UNUSED(layer); }
void* df_get_layer_osx(void) { return NULL; }
void* df_window_get_window_osx(DF_Window* win) { DF_UNUSED(win); return NULL; }
#endif

void df_set_bit(u32* var, u32 mask, DF_Bool set) {
	if (set) *var |=  mask;
	else     *var &= ~mask;
}

void df_window_center(DF_Window* win) {
	DF_ASSERT(win != NULL);
	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon == NULL) return;

	df_window_move(win, mon->x + ((i32)(mon->mode.w - win->w) / 2), mon->y + ((mon->mode.h - win->h) / 2));
}

DF_Bool df_monitor_scale_to_window(DF_Monitor* mon, DF_Window* win) {
    DF_ASSERT(win != NULL);
	DF_ASSERT(mon != NULL);

	DF_MonitorMode mode = mon->mode;
	mode.w = win->w;
	mode.h = win->h;
	DF_Bool ret = df_monitor_request_mode(mon, &mode, DF_MONITOR_SCALE);
	if (ret == DF_FALSE) {
		DF_MonitorMode closest;
		ret = df_monitor_find_closest_mode(mon, &mode, &closest);
		if (ret == DF_FALSE) { return ret; }
		ret = df_monitor_set_mode(mon, &closest);
	}

	/* move window to monitor origin so it doesn't move to the next monitor */
	df_window_move(win, mon->x, mon->y);

	return ret;
}

void df_split_bpp(u32 bpp, DF_MonitorMode* mode) {
    if (bpp == 32) bpp = 24;
    mode->red = mode->green = mode->blue = (u8)(bpp / 3);

    u32 delta = bpp - (mode->red * 3); /* handle leftovers */
    if (delta >= 1) mode->green = mode->green + 1;
    if (delta == 2) mode->red = mode->red + 1;
}

DF_Bool df_monitor_mode_compare(DF_MonitorMode* mon, DF_MonitorMode* mon2, DF_ModeRequest request) {
	DF_ASSERT(mon);
	DF_ASSERT(mon2);

	return (((mon->w == mon2->w && mon->h == mon2->h) || !(request & DF_MONITOR_SCALE)) &&
			((mon->refreshRate == mon2->refreshRate) || !(request & DF_MONITOR_REFRESH)) &&
			((mon->red == mon2->red && mon->green == mon2->green && mon->blue == mon2->blue) || !(request & DF_MONITOR_RGB)));
}

DF_Bool df_window_should_close(DF_Window* win) {
	return (win == NULL || win->internal.shouldClose || (win->internal.exitKey && df_is_key_down(win->internal.exitKey)));
}

void df_window_set_should_close(DF_Window* win, DF_Bool shouldClose) {
	if (shouldClose)  {
		DF_WINDOW_CLOSE_CALLBACK(win);
	} else {
		win->internal.shouldClose = DF_FALSE;
	}
}

void df_window_scale_to_monitor(DF_Window* win) {
	DF_Monitor* monitor = df_window_get_monitor(win);
	if (monitor == NULL || (monitor->scaleX == 0 && monitor->scaleY == 0))
		return;

	df_window_resize(win, (i32)(monitor->scaleX * (float)win->w), (i32)(monitor->scaleY * (float)win->h));
}

void df_window_move_to_monitor(DF_Window* win, DF_Monitor* m) {
	DF_ASSERT(m != NULL);
	df_window_move(win, m->x + win->x, m->y + win->y);
}

DF_Surface* df_create_surface(u8* data, i32 w, i32 h, DF_Format format) {
	DF_Surface* surface = (DF_Surface*)DF_ALLOC(sizeof(DF_Surface));
	DF_MEMZERO(surface, sizeof(DF_Surface));
	df_create_surface_ptr(data, w, h, format, surface);
	return surface;
}

void df_surface_set_convert_func(DF_Surface* surface, df_convert_image_data_func func) {
	surface->convertFunc = func;
}

void df_surface_free(DF_Surface* surface) {
	df_surface_free_ptr(surface);
	DF_FREE(surface);
}

DF_NativeImage* df_surface_get_native_image(DF_Surface* surface) {
	return &surface->native;
}

DF_Surface* df_window_create_surface(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format) {
	DF_Surface* surface = (DF_Surface*)DF_ALLOC(sizeof(DF_Surface));
	DF_MEMZERO(surface, sizeof(DF_Surface));
	df_window_create_surface_ptr(win, data, w, h, format, surface);
	return surface;
}

#ifndef DF_X11
DF_Bool df_window_create_surface_ptr(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	DF_UNUSED(win);
	return df_create_surface_ptr(data, w, h, format, surface);
}
#endif

const DF_ColorLayout df_layouts[DF_FORMAT_COUNT] = {
	{ 0, 1, 2, 3, 3 }, /* DF_FORMAT_RGB8 */
	{ 2, 1, 0, 3, 3 }, /* DF_FORMAT_BGR8 */
	{ 0, 1, 2, 3, 4 }, /* DF_FORMAT_RGBA8 */
	{ 1, 2, 3, 0, 4 }, /* DF_FORMAT_ARGB8 */
	{ 2, 1, 0, 3, 4 }, /* DF_FORMAT_BGRA8 */
	{ 3, 2, 1, 0, 4 }, /* DF_FORMAT_ABGR8 */
};


void df_copy_image_data(u8* dest_data, i32 w, i32 h, DF_Format dest_format, u8* src_data, DF_Format src_format, df_convert_image_data_func func) {
	df_copy_image_data64(dest_data, w, h, dest_format, src_data, src_format, DF_FALSE, func);
}

void df_convert_image_data64(u8* dest_data, u8* src_data, const DF_ColorLayout* srcLayout, const DF_ColorLayout* destLayout, size_t count, DF_Bool is64bit);
void df_convert_image_data64(u8* dest_data, u8* src_data, const DF_ColorLayout* srcLayout, const DF_ColorLayout* destLayout, size_t count, DF_Bool is64bit) {
	u32 i, i2 = 0;
	u8 rgba[4] = {0};

	for (i = 0; i < count; i++) {
		const u8* src_px = &src_data[i * srcLayout->channels];
		u8* dst_px = &dest_data[i2 * destLayout->channels];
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

void df_copy_image_data64(u8* dest_data, i32 dest_w, i32 dest_h, DF_Format dest_format, u8* src_data, DF_Format src_format, DF_Bool is64bit, df_convert_image_data_func func) {
	DF_ASSERT(dest_data && src_data);

    u32 count = (u32)(dest_w * dest_h);

	if (src_format == dest_format) {
		u32 channels = (dest_format >= DF_FORMAT_RGBA8) ? 4 : 3;
        DF_MEMCPY(dest_data, src_data, count * channels);
        return;
    }

    const DF_ColorLayout* srcLayout  = &df_layouts[src_format];
    const DF_ColorLayout* destLayout = &df_layouts[dest_format];

	if (is64bit || func == NULL) {
		df_convert_image_data64(dest_data, src_data, srcLayout, destLayout, count, is64bit);
	} else {
		func(dest_data, src_data, srcLayout, destLayout, count);
	}
}

DF_MonitorNode* df_monitors_add(const DF_Monitor* mon) {
	DF_MonitorNode* node = NULL;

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
		node = (DF_MonitorNode*)DF_ALLOC(sizeof(DF_MonitorNode));
	}
	#endif

	if (node == NULL) return NULL;

	node->next = NULL;

	if (df_plat->monitors.list.head == NULL) {
		df_plat->monitors.list.head = node;
	} else {
		df_plat->monitors.list.cur->next = node;
	}

	df_plat->monitors.list.cur = node;

	if (mon) node->mon = *mon;
	node->mon.node = node;
	node->disconnected = DF_FALSE;

	df_plat->monitors.count += 1;
	return node;
}

void df_monitors_remove(DF_MonitorNode* node, DF_MonitorNode* prev) {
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
	} else
	{
	#elif !defined(DF_NO_ALLOCATE_MONITORS)
		DF_FREE(node);
	#endif
	}
}

void df_monitors_refresh(void) {
	DF_MonitorNode* prev = df_plat->monitors.list.head;
	for (DF_MonitorNode* node = df_plat->monitors.list.head; node; node = node->next) {
		if (node->disconnected == DF_FALSE) continue;

		df_monitor_callback(df_plat->root, &node->mon, DF_FALSE);
		df_monitors_remove(node, prev);
		prev = node;
	}
}

void df_free_monitors(void) {
	DF_MonitorNode* node = df_plat->monitors.list.head;
	while (node != NULL) {
		DF_MonitorNode* next = node->next;
		df_monitors_remove(node, node);
		node = next;
	}
}

DF_MonitorMode* df_monitor_get_modes(DF_Monitor* monitor, size_t* count) {
	DF_ASSERT(monitor != NULL);
	size_t num = df_monitor_get_modes_ptr(monitor, NULL);
	DF_MonitorMode* modes = (DF_MonitorMode*)DF_ALLOC(num * sizeof(DF_MonitorNode));
	num = df_monitor_get_modes_ptr(monitor, &modes);

	if (count) *count = num;
	return modes;
}

void df_free_modes(DF_MonitorMode* modes) {
	DF_FREE(modes);
}

DF_Bool df_monitor_find_closest_mode(DF_Monitor* monitor, DF_MonitorMode* mode, DF_MonitorMode* closest) {
	DF_ASSERT(monitor != NULL);
	size_t count = df_monitor_get_modes_ptr(monitor, NULL);
	DF_MonitorMode* modes = (DF_MonitorMode*)DF_ALLOC(count * sizeof(DF_MonitorNode));
	count = df_monitor_get_modes_ptr(monitor, &modes);

	DF_MonitorMode* chosen = NULL;
    u32 sizeScore = UINT_MAX;
    u32 rateScore = UINT_MAX;
    u32 colorScore = UINT_MAX;

	for (size_t i = 0; i < count; i++) {
		DF_MonitorMode* mode2 = &modes[i];

		u32 currColorScore = 0;
        if (mode->red) currColorScore += (u32)DF_ABS(mode2->red - mode->red);
        if (mode->blue) currColorScore += (u32)DF_ABS(mode2->green - mode->green);
        if (mode->green) currColorScore += (u32)DF_ABS(mode2->blue - mode->blue);

        u32 currSizeScore = (u32)DF_ABS((mode2->w - mode->w) * (mode2->w- mode->w) +
                       			 (mode2->h - mode->h) * (mode2->h - mode->h));


		u32 currRateScore = UINT_MAX - (u32)mode2->refreshRate;
		currRateScore = (u32)DF_ABS(mode2->refreshRate - mode->refreshRate);

		if ((currColorScore < colorScore) ||
            (currColorScore == colorScore && currSizeScore < sizeScore) ||
            (currColorScore == colorScore && currSizeScore == sizeScore && currRateScore < rateScore)) {
            sizeScore = currSizeScore;
            rateScore = currRateScore;
            colorScore = currColorScore;
            chosen = mode2;
        }
	}

	if (chosen && closest) *closest = *chosen;

	DF_FREE(modes);

	return (chosen == NULL) ? DF_FALSE : DF_TRUE;
}

DF_Bool df_monitor_get_position(DF_Monitor* monitor, i32* x, i32* y) {
	DF_ASSERT(monitor != NULL);
	if (x) *x = monitor->x;
	if (y) *y = monitor->y;
	return DF_TRUE;
}

const char* df_monitor_get_name(DF_Monitor* monitor) {
	return monitor->name;
}

DF_Bool df_monitor_get_scale(DF_Monitor* monitor, float* x, float* y) {
	DF_ASSERT(monitor != NULL);
	if (x) *x = monitor->scaleX;
	if (y) *y = monitor->scaleY;
	return DF_TRUE;
}

DF_Bool df_monitor_get_physical_size(DF_Monitor* monitor, float* w, float* h) {
	DF_ASSERT(monitor != NULL);
	if (w) *w = monitor->physW;
	if (h) *h = monitor->physH;
	return DF_TRUE;
}

void df_monitor_set_user_ptr(DF_Monitor* monitor, void* userPtr) {
	DF_ASSERT(monitor != NULL);
	monitor->userPtr = userPtr;
}

void* df_monitor_get_user_ptr(DF_Monitor* monitor) {
	DF_ASSERT(monitor != NULL);
	return monitor->userPtr;
}

DF_Bool df_monitor_get_mode(DF_Monitor* monitor, DF_MonitorMode* mode) {
	DF_ASSERT(monitor != NULL);
	if (mode) *mode = monitor->mode;
	return DF_TRUE;
}

DF_GammaRamp* df_monitor_get_gamma_ramp(DF_Monitor* monitor) {
	DF_ASSERT(monitor != NULL);
	DF_GammaRamp* ramp = (DF_GammaRamp*)DF_ALLOC(sizeof(DF_GammaRamp));
	ramp->count = df_monitor_get_gamma_ramp_ptr(monitor, NULL);
	ramp->red = (u16*)DF_ALLOC(sizeof(u16) * ramp->count);
	ramp->green = (u16*)DF_ALLOC(sizeof(u16) * ramp->count);
	ramp->blue = (u16*)DF_ALLOC(sizeof(u16) * ramp->count);
	ramp->count = df_monitor_get_gamma_ramp_ptr(monitor, ramp);

	return ramp;
}

void df_free_gamma_ramp(DF_GammaRamp* ramp) {
	DF_FREE(ramp->red);
	DF_FREE(ramp->green);
	DF_FREE(ramp->blue);
	DF_FREE(ramp);
}

DF_Bool df_monitor_set_gamma_ptr(DF_Monitor* monitor, float gamma, u16* ptr, size_t count) {
	DF_ASSERT(monitor);
    DF_ASSERT(gamma > 0.0f);

	size_t i;
    for (i = 0;  i < count;  i++) {
        float value = (float)i / (float) (count - 1);
		#ifndef DF_NO_MATH
			value = powf(value, 1.f / gamma) * 65535.f + 0.5f;
		#endif
        value = DF_MIN(value, 65535.f);

        ptr[i] = (u16)value;
    }

    DF_GammaRamp ramp;
    ramp.red = ptr;
    ramp.green = ptr;
    ramp.blue = ptr;
    ramp.count = count;

    return df_monitor_set_gamma_ramp(monitor, &ramp);
}

DF_Bool df_monitor_set_gamma(DF_Monitor* monitor, float gamma) {
	DF_ASSERT(monitor != NULL);
	size_t count = df_monitor_get_gamma_ramp_ptr(monitor, NULL);
	u16* ptr = (u16*)DF_ALLOC(count * sizeof(u16));

	DF_Bool ret = df_monitor_set_gamma_ptr(monitor, gamma, ptr, count);
	DF_FREE(ptr);

	return ret;
}

DF_Monitor** df_get_monitors(size_t* len) {
	if (len != NULL) *len = 0;

	size_t count = 0;
	if (df_get_monitors_ptr(0, NULL, &count) == DF_FALSE || count == 0) return NULL;

	DF_Monitor** monitors = (DF_Monitor**)DF_ALLOC(sizeof(DF_Monitor*) * count);

	if (df_get_monitors_ptr(count, monitors, &count) == DF_FALSE) {
		DF_FREE(monitors);
		return NULL;
	}

	if (len != NULL) *len = count;

	return monitors;
}

DF_Bool df_get_monitors_ptr(size_t max, DF_Monitor** monitors, size_t* len) {
	DF_ASSERT(monitors != NULL);
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	if (len != NULL) {
		*len = df_plat->monitors.count;
	}

	if (monitors == NULL || max == 0) return DF_TRUE;


	if (len != NULL) {
		*len = max;
	}

	size_t i = 0;
	DF_MonitorNode* cur_node = df_plat->monitors.list.head;
	while (cur_node != NULL && i < max) {
		monitors[i] = &cur_node->mon;
		i++;
		cur_node = cur_node->next;
	}

	return DF_TRUE;
}

DF_Monitor* df_get_primary_monitor(void) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	if (df_plat->monitors.primary == NULL) {
		df_plat->monitors.primary = df_plat->monitors.list.head;
	}

	return &df_plat->monitors.primary->mon;
}

DF_Bool df_window_set_icon(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format) {
	return df_window_set_icon_ex(win, data, w, h, format, DF_ICON_BOTH);
}

void df_window_capture_mouse(DF_Window* win, DF_Bool state) {
	win->internal.captureMouse = state;
	df_window_capture_mouse_platform(win, state);
}

void df_window_set_raw_mouse_mode(DF_Window* win, DF_Bool state) {
	win->internal.rawMouse = state;
	df_window_set_raw_mouse_mode_platform(win, state);
}

void df_window_capture_raw_mouse(DF_Window* win, DF_Bool state) {
	df_window_capture_mouse(win, state);
	df_window_set_raw_mouse_mode(win, state);
}

DF_Bool df_window_is_raw_mouse_mode(DF_Window* win) { return DF_BOOL(win->internal.rawMouse); }
DF_Bool df_window_is_captured(DF_Window* win) { return DF_BOOL(win->internal.captureMouse);  }

void DF_KEY_UPDATE_KEY_MOD(DF_Window* win, DF_Keymod mod, DF_Bool value) {
	if (value) win->internal.mod |= mod;
	else win->internal.mod &= ~mod;
}

void DF_KEY_UPDATE_KEY_MODS_EX(DF_Window* win, DF_Bool capital, DF_Bool numlock, DF_Bool control, DF_Bool alt, DF_Bool shift, DF_Bool super, DF_Bool scroll) {
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_CAPS_LOCK, capital);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_NUM_LOCK, numlock);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_CONTROL, control);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_ALT, alt);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SHIFT, shift);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SUPER, super);
	DF_KEY_UPDATE_KEY_MOD(win, DF_MOD_SCROLL_LOCK, scroll);
}

void DF_KEY_UPDATE_KEY_MODS(DF_Window* win, DF_Bool capital, DF_Bool numlock, DF_Bool scroll) {
	DF_KEY_UPDATE_KEY_MODS_EX(win, capital, numlock,
					df_is_key_down(DF_KEY_CONTROL_L) || df_is_key_down(DF_KEY_CONTROL_R),
					df_is_key_down(DF_KEY_ALT_L) || df_is_key_down(DF_KEY_ALT_R),
					df_is_key_down(DF_KEY_SHIFT_L) || df_is_key_down(DF_KEY_SHIFT_R),
					df_is_key_down(DF_KEY_SUPER_L) || df_is_key_down(DF_KEY_SUPER_R),
					scroll);
}

void df_window_show_mouse_flags(DF_Window* win, DF_Bool show) {
	if (show && (win->internal.flags & DF_WINDOW_HIDE_MOUSE))
		win->internal.flags ^= DF_WINDOW_HIDE_MOUSE;
	else if (!show && !(win->internal.flags & DF_WINDOW_HIDE_MOUSE))
		win->internal.flags |= DF_WINDOW_HIDE_MOUSE;
}

DF_Bool df_window_is_mouse_hidden(DF_Window* win) {
	return (DF_Bool)DF_BOOL(((DF_Window*)win)->internal.flags & DF_WINDOW_HIDE_MOUSE);
}

DF_Bool df_window_borderless(DF_Window* win) {
	return (DF_Bool)DF_BOOL(win->internal.flags & DF_WINDOW_NO_BORDER);
}

DF_Bool df_window_is_fullscreen_exclusive(DF_Window* win){ return DF_BOOL(win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE); }
DF_Bool df_window_is_fullscreen_borderless(DF_Window* win){ return DF_BOOL(win->internal.flags & DF_WINDOW_FULLSCREEN_BORDERLESS); }
DF_Bool df_window_is_fullscreen(DF_Window* win){ return df_window_is_fullscreen_exclusive(win) || df_window_is_fullscreen_borderless(win); }
DF_Bool df_window_allows_dnd(DF_Window* win) { return DF_BOOL(win->internal.flags & DF_WINDOW_ALLOW_DND); }

DF_Bool df_window_set_mouse_default(DF_Window* win) {
	return df_window_set_mouse_standard(win, DF_MOUSE_ICON_NORMAL);
}

DF_Bool df_window_set_mouse_standard(DF_Window* win, DF_MouseIcon icon) {
	DF_ASSERT(win);
	DF_ASSERT(icon < DF_MOUSE_ICON_ICON_COUNT);
	return df_window_set_mouse(win, df_plat->standardMice[icon]);
}

DF_Bool df_window_set_mouse(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win && mouse);
	if (mouse != df_plat->hiddenMouse) {
		win->internal.mouse = mouse;
	}

	return df_window_set_mouse_platform(win, mouse);
}

#ifndef DF_WINDOWS
void df_window_set_dnd(DF_Window* win, DF_Bool allow) {
	df_set_bit(&win->internal.flags, DF_WINDOW_ALLOW_DND, allow);
}
#endif

#if defined(DF_WAYLAND) || defined(DF_X11) || defined(DF_WINDOWS)
void df_window_show_mouse(DF_Window* win, DF_Bool show) {
	df_window_show_mouse_flags(win, show);
	if (show == DF_FALSE) {
		df_window_set_mouse(win, df_plat->hiddenMouse);
	} else {
		df_window_set_mouse(win, win->internal.mouse);
	}
}
#endif

#ifndef DF_MACOS
void df_move_to_mac_os_resource_dir(void) { }
#endif

DF_Bool df_is_latin(const char *string, size_t length);
DF_Bool df_is_latin(const char *string, size_t length) {
	for (size_t i = 0; i < length; i++) {
        if ((u8)string[i] >= 0x80) {
            return DF_TRUE;
        }
    }
    return DF_FALSE;
}

u32 df_decode_utf8(const char* string, size_t* starting_index);
u32 df_decode_utf8(const char* string, size_t* starting_index) {
    static const u32 offsets[] = {
        0x00000000u, 0x00003080u, 0x000e2080u,
        0x03c82080u, 0xfa082080u, 0x82082080u
    };

    u32 codepoint = (u8)string[(*starting_index)];
	size_t count;
	for (count = 1; (string[count + (*starting_index)] & 0xc0) == 0x80; count++) {
        codepoint = (codepoint << 6) + (u8)string[count + (*starting_index)];
	}

	*starting_index += count;

    DF_ASSERT(count <= 6);
    return codepoint - offsets[count - 1];
}

void df_window_show(DF_Window* win) {
	DF_ASSERT(win != NULL);
	if (win->internal.flags & DF_WINDOW_FOCUS_ON_SHOW) df_window_focus(win);
	df_window_show_platform(win);
	if ((win->internal.flags & DF_WINDOW_MAXIMIZE)) df_window_maximize(win);
}

void df_window_restore(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_window_restore_platform(win);
	win->internal.flags &= ~(u32)DF_WINDOW_MAXIMIZE;
	df_window_show(win);
	df_window_move(win, win->internal.oldX, win->internal.oldY);
	df_window_resize(win, win->internal.oldW, win->internal.oldH);
}

void df_window_minimize(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_window_minimize_platform(win);
	win->internal.flags &= ~(u32)DF_WINDOW_MAXIMIZE;
}

void df_window_maximize(DF_Window* win) {
	DF_ASSERT(win != NULL);
	win->internal.oldX = win->x;
	win->internal.oldY = win->y;
	win->internal.oldW = win->w;
	win->internal.oldH = win->h;
	win->internal.flags |= DF_WINDOW_MAXIMIZE;
	df_window_fetch_size(win, NULL, NULL);

	df_window_maximize_platform(win);
}

void df_window_move(DF_Window* win, i32 x, i32 y) {
	DF_ASSERT(win != NULL);
	win->x = x;
	win->y = y;
	df_window_move_platform(win, x, y);
	win->internal.flags &= ~(u32)DF_WINDOW_MAXIMIZE;
}

void df_window_resize(DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
	win->w = w;
	win->h = h;

	df_window_resize_platform(win, w, h);
	win->internal.flags &= ~(u32)DF_WINDOW_MAXIMIZE;
}

void df_window_set_fullscreen(DF_Window* win, DF_FullscreenMode fullscreen) {
	DF_ASSERT(win != NULL);
	if ((fullscreen == DF_FULLSCREEN_EXCLUSIVE && (win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE)) ||
		(fullscreen == DF_FULLSCREEN_BORDERLESS && DF_BOOL(win->internal.flags & DF_WINDOW_FULLSCREEN_BORDERLESS)) ||
		(fullscreen == 0 && df_window_is_fullscreen(win) == DF_FALSE)) {
			return;
	}

	if ((fullscreen == DF_FULLSCREEN_EXCLUSIVE && DF_BOOL(win->internal.flags & DF_WINDOW_FULLSCREEN_BORDERLESS)) ||
		(fullscreen == DF_FULLSCREEN_BORDERLESS && (win->internal.flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE))) {
		df_window_set_fullscreen(win, DF_FULLSCREEN_NONE);
	}

	if (fullscreen) {
		win->internal.oldX = win->x;
		win->internal.oldY = win->y;
		win->internal.oldW = win->w;
		win->internal.oldH = win->h;

		win->internal.oldBorderless = df_window_borderless(win);
		df_window_set_border(win, 0);

		DF_Monitor* mon  = df_window_get_monitor(win);
		df_window_move(win, mon->x, mon->y);

		if (fullscreen == DF_FULLSCREEN_EXCLUSIVE) {
			win->internal.oldMode = mon->mode;
			df_monitor_scale_to_window(mon, win);
			win->internal.monitor = mon;
			win->internal.newMode = mon->mode;
			win->internal.flags |= DF_WINDOW_FULLSCREEN_EXCLUSIVE;
		} else {
			win->internal.flags |= DF_WINDOW_FULLSCREEN_BORDERLESS;
			win->internal.monitor = NULL;
		}

		df_window_resize(win, mon->mode.w, mon->mode.h);
	}

	df_window_set_fullscreen_platform(win, (fullscreen > 0) ? DF_TRUE : DF_FALSE);

	if (fullscreen == 0) {
		if (win->internal.monitor != NULL) {
			df_monitor_set_mode(win->internal.monitor, &win->internal.oldMode);
		}

		df_window_set_border(win, !win->internal.oldBorderless);

		df_window_move(win, win->internal.oldX, win->internal.oldY);
		df_window_resize(win, win->internal.oldW, win->internal.oldH);

		win->internal.flags &= ~(u32)DF_WINDOW_FULLSCREEN_EXCLUSIVE;
		win->internal.flags &= ~(u32)DF_WINDOW_FULLSCREEN_BORDERLESS;

		win->x  = win->internal.oldX;
		win->y = win->internal.oldY;
		win->w = win->internal.oldW;
		win->h = win->internal.oldH;
		return;
	}
}

/*
	graphics API specific code (end of generic code)
	starts here
*/


/*
	OpenGL defines start here   (Normal, EGL, OSMesa)
*/

#if defined(DF_OPENGL) || defined(DF_EGL)

/* EGL, OpenGL */
#define df_default_gl_hints { \
	/* Stencil         */ 0, \
	/* Samples         */ 0, \
	/* Stereo          */ DF_FALSE, \
	/* AuxBuffers      */ 0, \
	/* DoubleBuffer    */ DF_TRUE, \
	/* Red             */ 8, \
	/* Green           */ 8, \
	/* Blue            */ 8, \
	/* Alpha           */ 8, \
	/* Depth           */ 24, \
	/* AccumRed        */ 0, \
	/* AccumGreen      */ 0, \
	/* AccumBlue       */ 0, \
	/* AccumAlpha      */ 0, \
	/* SRGB            */ DF_FALSE, \
	/* Robustness      */ DF_FALSE, \
	/* Debug           */ DF_FALSE, \
	/* NoError         */ DF_FALSE, \
	/* ReleaseBehavior */ DF_GL_RELEASE_NONE, \
	/* Profile         */ DF_GL_CORE, \
	/* Major           */ 1, \
	/* Minor           */ 0, \
	/* Share */ NULL, \
	/* Share_EGL */ NULL, \
	/* renderer */ DF_GL_ACCELERATED \
}

DF_GlHints df_global_hints_open_gl_src = df_default_gl_hints;
DF_GlHints* df_global_hints_open_gl = &df_global_hints_open_gl_src;

void df_reset_global_hints_open_gl(void) {
#if !defined(__cplusplus) || defined(DF_MACOS)
	df_global_hints_open_gl_src = (DF_GlHints)df_default_gl_hints;
#else
	df_global_hints_open_gl_src = df_default_gl_hints;
#endif
}
void df_set_global_hints_open_gl(DF_GlHints* hints) { df_global_hints_open_gl = hints;  }
DF_GlHints* df_get_global_hints_open_gl(void) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	return df_global_hints_open_gl;
}


void* DF_GL_CONTEXT_GET_SOURCE_CONTEXT(DF_GlContext* ctx) {
	DF_UNUSED(ctx);

#ifdef DF_WAYLAND
	if (df_using_wayland()) return (void*)ctx->egl.ctx;
#endif

#if !defined(DF_WAYLAND) || defined(DF_X11)
	return (void*)ctx->ctx;
#else
	return NULL;

#endif
}

void df_attrib_stack_init(df_attrib_stack* stack, i32* attribs, size_t max) { stack->attribs = attribs; stack->count = 0; stack->max = max; }
void df_attrib_stack_push_attrib(df_attrib_stack* stack, i32 attrib) {
	DF_ASSERT(stack->count < stack->max);
	stack->attribs[stack->count] = attrib;
	stack->count += 1;
}
void df_attrib_stack_push_attribs(df_attrib_stack* stack, i32 attrib1, i32 attrib2) {
	df_attrib_stack_push_attrib(stack, attrib1);
	df_attrib_stack_push_attrib(stack, attrib2);
}

DF_Bool df_extension_supported_str(const char* extensions, const char* ext, size_t len) {
    const char *start = extensions;
    const char *where;
    const char* terminator;

    if (extensions == NULL || ext == NULL) {
        return DF_FALSE;
	}

	while (ext[len - 1] == '\0' && len > 3) {
		len--;
	}

    where = DF_STRSTR(extensions, ext);
    while (where) {
		terminator = where + len;
        if ((where == start || *(where - 1) == ' ') &&
            (*terminator == ' ' || *terminator == '\0')) {
			return DF_TRUE;
        }
        where = DF_STRSTR(terminator, ext);
    }

    return DF_FALSE;
}

DF_Bool df_extension_supported_base(const char* extension, size_t len, df_proc (*getProcAddress)(const char* procname));
DF_Bool df_extension_supported_base(const char* extension, size_t len, df_proc (*getProcAddress)(const char* procname)) {
    #ifdef GL_NUM_EXTENSIONS
    if (df_global_hints_open_gl->major >= 3) {
        i32 i;

        GLint count = 0;

        df_proc DF_GL_GET_STRINGI = getProcAddress("glGetStringi");
        df_proc DF_GL_GET_INTEGERV = getProcAddress("glGetIntegerv");
		if (DF_GL_GET_INTEGERV)
            ((void(*)(GLenum, GLint*))DF_GL_GET_INTEGERV)(GL_NUM_EXTENSIONS, &count);

        for (i = 0; DF_GL_GET_STRINGI && i < count;  i++) {
            const char* en = ((const char* (*)(u32, u32))DF_GL_GET_STRINGI)(GL_EXTENSIONS, (u32)i);
            if (en && DF_STRNCMP(en, extension, len) == 0) {
				return DF_TRUE;
			}
        }
    } else
#endif
    {
        df_proc DF_GL_GET_STRING = getProcAddress("glGetString");
		#define DF_GL_EXTENSIONS 0x1F03
        if (DF_GL_GET_STRING) {
            const char* extensions = ((const char*(*)(u32))DF_GL_GET_STRING)(DF_GL_EXTENSIONS);

            if ((extensions != NULL) && df_extension_supported_str(extensions, extension, len)) {
				return DF_TRUE;
			}
        }
    }
	return DF_FALSE;
}

#endif /* OpenGL or EGL */

#ifdef DF_OPENGL

void df_unload_gl(void) {
	if (!df_plat->nativeGL_handle) return;
	#ifdef DF_WINDOWS
	    FreeLibrary((HMODULE)df_plat->nativeGL_handle);
	#elif defined(DF_UNIX)
	    dlclose(df_plat->nativeGL_handle);
	#endif /* OSX doesn't need it's handle freed */

    df_plat->nativeGL_handle = NULL;
    df_plat->glGetProcAddress = NULL;
}

DF_GlContext* df_create_context_open_gl(DF_GlHints* hints) {
	#ifdef DF_WAYLAND
	if (df_using_wayland()) {
		return (DF_GlContext*)df_create_context_egl(hints);
	}
	#endif
	DF_GlContext* ctx = (DF_GlContext*)DF_ALLOC(sizeof(DF_GlContext));
	if (df_create_context_ptr_open_gl(ctx, hints) == DF_FALSE) {
		DF_FREE(ctx);
		return NULL;
	}
	return ctx;
}

DF_GlContext* df_window_get_context_open_gl(DF_Window* win) {
	if (win->src.gfxType & DF_WINDOW_EGL) return NULL;
	return win->src.ctx.native;
}

void df_delete_context_open_gl(DF_GlContext* ctx) {
	df_delete_context_ptr_open_gl(ctx);
	DF_FREE(ctx);
}

DF_GlContext* df_copy_context_open_gl(DF_GlContext* ctx) {
	DF_GlContext* newCtx = (DF_GlContext*)DF_ALLOC(sizeof(DF_GlContext));
	df_copy_context_ptr_open_gl(ctx, newCtx);
	return newCtx;
}

DF_Bool df_copy_context_ptr_open_gl(DF_GlContext* ctx, DF_GlContext* newCtx) {
	DF_ASSERT(ctx); DF_ASSERT(newCtx);
	DF_MEMCPY(newCtx, ctx, sizeof(DF_GlContext));

#ifdef DF_MACOS
	df_copy_context_osx_open_gl(ctx, newCtx);
#endif
	return DF_TRUE;
}

DF_Bool df_extension_supported_open_gl(const char* extension, size_t len) {
	if (df_extension_supported_base(extension, len, df_get_proc_address_open_gl))  return DF_TRUE;
    return df_extension_supported_platform_open_gl(extension, len);
}

DF_Window* df_get_current_window_open_gl(void) {
	void* ctx = df_get_current_context_open_gl();
	void* surf = df_get_current_surface_open_gl();

	for (DF_Window* win = df_plat->root; win->next; win = win->next) {
		DF_GlContext* winGlCtx = df_window_get_context_open_gl(win);
		if (winGlCtx == NULL) continue;

		void* winCtx = DF_GL_CONTEXT_GET_SOURCE_CONTEXT(winGlCtx);
		if (ctx == winCtx && surf == df_window_get_surface_open_gl(win)) return win;
	}

	return NULL;
}
#endif /* OPENGL only */

/* EGL */
#ifdef DF_EGL
#include <EGL/egl.h>

PFNEGLINITIALIZEPROC df_egl_initialize;
PFNEGLGETCONFIGSPROC df_egl_get_configs;
PFNEGLCHOOSECONFIGPROC df_egl_choose_config;
PFNEGLCREATEWINDOWSURFACEPROC df_egl_create_window_surface;
PFNEGLCREATECONTEXTPROC df_egl_create_context;
PFNEGLMAKECURRENTPROC df_egl_make_current;
PFNEGLGETDISPLAYPROC df_egl_get_display;
PFNEGLSWAPBUFFERSPROC df_egl_swap_buffers;
PFNEGLSWAPINTERVALPROC df_egl_swap_interval;
PFNEGLBINDAPIPROC df_egl_bind_api;
PFNEGLDESTROYCONTEXTPROC df_egl_destroy_context;
PFNEGLTERMINATEPROC df_egl_terminate;
PFNEGLDESTROYSURFACEPROC df_egl_destroy_surface;
PFNEGLGETCURRENTCONTEXTPROC df_egl_get_current_context;
PFNEGLGETCURRENTSURFACEPROC df_egl_get_current_surface;
PFNEGLQUERYSTRINGPROC df_egl_query_string;
PFNEGLGETCONFIGATTRIBPROC df_egl_get_config_attrib;

#define EGL_SURFACE_MAJOR_VERSION_KHR 0x3098
#define EGL_SURFACE_MINOR_VERSION_KHR 0x30fb

#ifdef DF_WAYLAND
#include <wayland-egl.h>
#endif

void* df_get_display_egl(void) { return df_plat->EGL_display; }
void* df_egl_context_get_source_context(DF_EglContext* ctx) { return ctx->ctx; }
void* df_egl_context_get_surface(DF_EglContext* ctx) { return ctx->surface; }
struct wl_egl_window* df_egl_context_wl_egl_window(DF_EglContext* ctx) { return ctx->eglWindow; }

DF_Bool df_load_egl(void) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init) and/or set with df_set_info");
	if (df_plat->eglGetProcAddress != NULL) {
		return DF_TRUE;
	}

#ifndef DF_WASM
	#ifdef DF_WINDOWS
		const char* libNames[] = { "libEGL.dll", "EGL.dll" };
	#elif defined(DF_MACOS) || defined(DF_UNIX)
		/* unix (including macOS) */
		const char* libNames[] = {
			"libEGL.so.1",  /* most common */
			"libEGL.so",    /* fallback */
			"/System/Library/Frameworks/OpenGL.framework/OpenGL"  /* fallback for older macOS EGL-like systems */
		};
	#endif

	for (size_t i = 0; i < sizeof(libNames) / sizeof(libNames[0]); i++) {
		#ifdef DF_WINDOWS
			df_plat->EGL_handle = (void*)LoadLibraryA(libNames[i]);
			if (df_plat->EGL_handle) {
				df_plat->eglGetProcAddress = (PFNEGLGETPROCADDRESSPROC)(df_proc)GetProcAddress((HMODULE)df_plat->EGL_handle, "eglGetProcAddress");
				break;
			}
		#elif defined(DF_MACOS) || defined(DF_UNIX)
			df_plat->EGL_handle = dlopen(libNames[i], RTLD_LAZY | RTLD_GLOBAL);
			if (df_plat->EGL_handle) {
				void* lib = dlsym(df_plat->EGL_handle, "eglGetProcAddress");
				if (lib != NULL) DF_MEMCPY(&df_plat->eglGetProcAddress, &lib, sizeof(PFNEGLGETPROCADDRESSPROC));
				break;
			}
		#endif
	}

	if (!df_plat->EGL_handle || !df_plat->eglGetProcAddress) {
		return DF_FALSE;
	}

	df_egl_initialize = (PFNEGLINITIALIZEPROC) df_plat->eglGetProcAddress("eglInitialize");
	df_egl_get_configs = (PFNEGLGETCONFIGSPROC) df_plat->eglGetProcAddress("eglGetConfigs");
	df_egl_choose_config = (PFNEGLCHOOSECONFIGPROC) df_plat->eglGetProcAddress("eglChooseConfig");
	df_egl_create_window_surface = (PFNEGLCREATEWINDOWSURFACEPROC) df_plat->eglGetProcAddress("eglCreateWindowSurface");
	df_egl_create_context = (PFNEGLCREATECONTEXTPROC) df_plat->eglGetProcAddress("eglCreateContext");
	df_egl_make_current = (PFNEGLMAKECURRENTPROC) df_plat->eglGetProcAddress("eglMakeCurrent");
	df_egl_get_display = (PFNEGLGETDISPLAYPROC) df_plat->eglGetProcAddress("eglGetDisplay");
	df_egl_swap_buffers = (PFNEGLSWAPBUFFERSPROC) df_plat->eglGetProcAddress("eglSwapBuffers");
	df_egl_swap_interval = (PFNEGLSWAPINTERVALPROC) df_plat->eglGetProcAddress("eglSwapInterval");
	df_egl_bind_api = (PFNEGLBINDAPIPROC) df_plat->eglGetProcAddress("eglBindAPI");
	df_egl_destroy_context = (PFNEGLDESTROYCONTEXTPROC) df_plat->eglGetProcAddress("eglDestroyContext");
	df_egl_terminate = (PFNEGLTERMINATEPROC) df_plat->eglGetProcAddress("eglTerminate");
	df_egl_destroy_surface = (PFNEGLDESTROYSURFACEPROC) df_plat->eglGetProcAddress("eglDestroySurface");
	df_egl_query_string = (PFNEGLQUERYSTRINGPROC) df_plat->eglGetProcAddress("eglQueryString");
	df_egl_get_current_context = (PFNEGLGETCURRENTCONTEXTPROC) df_plat->eglGetProcAddress("eglGetCurrentContext");
	df_egl_get_current_surface = (PFNEGLGETCURRENTSURFACEPROC) df_plat->eglGetProcAddress("eglGetCurrentSurface");
	df_egl_get_config_attrib = (PFNEGLGETCONFIGATTRIBPROC) df_plat->eglGetProcAddress("eglGetConfigAttrib");

#else
	df_plat->eglGetProcAddress = eglGetProcAddress;
	df_egl_initialize = (PFNEGLINITIALIZEPROC) eglInitialize;
	df_egl_get_configs = (PFNEGLGETCONFIGSPROC) eglGetConfigs;
	df_egl_choose_config = (PFNEGLCHOOSECONFIGPROC) eglChooseConfig;
	df_egl_create_window_surface = (PFNEGLCREATEWINDOWSURFACEPROC) eglCreateWindowSurface;
	df_egl_create_context = (PFNEGLCREATECONTEXTPROC) eglCreateContext;
	df_egl_make_current = (PFNEGLMAKECURRENTPROC) eglMakeCurrent;
	df_egl_get_display = (PFNEGLGETDISPLAYPROC) eglGetDisplay;
	df_egl_swap_buffers = (PFNEGLSWAPBUFFERSPROC) eglSwapBuffers;
	df_egl_swap_interval = (PFNEGLSWAPINTERVALPROC) eglSwapInterval;
	df_egl_bind_api = (PFNEGLBINDAPIPROC) eglBindAPI;
	df_egl_destroy_context = (PFNEGLDESTROYCONTEXTPROC) eglDestroyContext;
	df_egl_terminate = (PFNEGLTERMINATEPROC) eglTerminate;
	df_egl_destroy_surface = (PFNEGLDESTROYSURFACEPROC) eglDestroySurface;
	df_egl_query_string = (PFNEGLQUERYSTRINGPROC) eglQueryString;
	df_egl_get_current_context = (PFNEGLGETCURRENTCONTEXTPROC) eglGetCurrentContext;
	df_egl_get_current_surface = (PFNEGLGETCURRENTSURFACEPROC) eglGetCurrentSurface;
	df_egl_get_config_attrib = (PFNEGLGETCONFIGATTRIBPROC)eglGetConfigAttrib;
#endif

	DF_Bool out = DF_BOOL(df_egl_initialize!= NULL &&
	            df_egl_get_configs!= NULL &&
	            df_egl_choose_config!= NULL &&
	            df_egl_create_window_surface!= NULL &&
	            df_egl_create_context!= NULL &&
	            df_egl_make_current!= NULL &&
	            df_egl_get_display!= NULL &&
	            df_egl_swap_buffers!= NULL &&
	            df_egl_swap_interval != NULL &&
	            df_egl_bind_api!= NULL &&
	            df_egl_destroy_context!= NULL &&
	            df_egl_terminate!= NULL &&
	            df_egl_destroy_surface!= NULL &&
				df_egl_query_string != NULL &&
				df_egl_get_current_context != NULL &&
				df_egl_get_current_surface != NULL &&
				df_egl_get_config_attrib != NULL);

	if (out) {
		#ifdef DF_WINDOWS
		HDC dc = GetDC(NULL);
		df_plat->EGL_display = df_egl_get_display((EGLNativeDisplayType) dc);
		ReleaseDC(NULL, dc);
		#elif defined(DF_WAYLAND)
		if (df_using_wayland() == DF_TRUE)
			df_plat->EGL_display = df_egl_get_display((EGLNativeDisplayType) df_plat->wl_display);
		else
		#endif
		#ifdef DF_X11
			df_plat->EGL_display = df_egl_get_display((EGLNativeDisplayType) df_plat->display);
		#else
		{}
		#endif
		#if !defined(DF_WAYLAND) && !defined(DF_WINDOWS) && !defined(DF_X11)
		df_plat->EGL_display = df_egl_get_display(EGL_DEFAULT_DISPLAY);
		#endif
	}

	df_egl_initialize(df_plat->EGL_display, NULL, NULL);
	return out;
}


void df_unload_egl(void) {
	if (!df_plat->EGL_handle) return;
	df_egl_terminate(df_plat->EGL_display);
	#ifdef DF_WINDOWS
	    FreeLibrary((HMODULE)df_plat->EGL_handle);
	#elif defined(DF_MACOS) || defined(DF_UNIX)
	    dlclose(df_plat->EGL_handle);
	#endif

    df_plat->EGL_handle = NULL;
    df_plat->eglGetProcAddress = NULL;
}

DF_Bool df_create_context_ptr_egl(DF_EglContext* ctx, DF_GlHints* hints) {
	#ifndef EGL_OPENGL_ES1_BIT
	#define EGL_OPENGL_ES1_BIT 0x1
	#endif

	EGLint egl_config[24];

	{
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, egl_config, 24);

		df_attrib_stack_push_attribs(&stack, EGL_SURFACE_TYPE, EGL_WINDOW_BIT);
		df_attrib_stack_push_attrib(&stack, EGL_RENDERABLE_TYPE);

		if (hints->profile == DF_GL_ES) {
			switch (hints->major) {
				case 1: df_attrib_stack_push_attrib(&stack, EGL_OPENGL_ES1_BIT); break;
				case 2: df_attrib_stack_push_attrib(&stack, EGL_OPENGL_ES2_BIT); break;
				case 3: df_attrib_stack_push_attrib(&stack, EGL_OPENGL_ES3_BIT); break;
				default: break;
			}
		} else {
			df_attrib_stack_push_attrib(&stack, EGL_OPENGL_BIT);
		}

		df_attrib_stack_push_attribs(&stack, EGL_RED_SIZE, hints->red);
		df_attrib_stack_push_attribs(&stack, EGL_GREEN_SIZE, hints->green);
		df_attrib_stack_push_attribs(&stack, EGL_BLUE_SIZE, hints->blue);
		df_attrib_stack_push_attribs(&stack, EGL_ALPHA_SIZE, hints->alpha);
		df_attrib_stack_push_attribs(&stack, EGL_DEPTH_SIZE, hints->depth);

		df_attrib_stack_push_attribs(&stack, EGL_STENCIL_SIZE, hints->stencil);
		if (hints->samples) {
			df_attrib_stack_push_attribs(&stack, EGL_SAMPLE_BUFFERS, 1);
			df_attrib_stack_push_attribs(&stack, EGL_SAMPLES, hints->samples);
		}

		df_attrib_stack_push_attribs(&stack, EGL_NONE, EGL_NONE);
	}

	EGLint numConfigs, best_config = -1, best_samples = 0;

	df_egl_choose_config(df_plat->EGL_display, egl_config, NULL, 0, &numConfigs);
	EGLConfig* configs = (EGLConfig*)DF_ALLOC(sizeof(EGLConfig) * (u32)numConfigs);

	df_egl_choose_config(df_plat->EGL_display, egl_config, configs, numConfigs, &numConfigs);

	if (hints->profile == DF_GL_ES)
		df_egl_bind_api(EGL_OPENGL_ES_API);
	else
		df_egl_bind_api(EGL_OPENGL_API);

#ifdef DF_X11
	DF_Bool transparent = (hints->depth == 32);
	EGLint best_depth = 0;
#endif

	for (EGLint i = 0; i < numConfigs; i++) {
		EGLint visual_id = 0;
		EGLint samples = 0;

		df_egl_get_config_attrib(df_plat->EGL_display, configs[i], EGL_NATIVE_VISUAL_ID, &visual_id);
		df_egl_get_config_attrib(df_plat->EGL_display, configs[i], EGL_SAMPLES, &samples);

		if (best_config  == -1) best_config = i;

#ifdef DF_X11
		if (df_using_wayland() == DF_FALSE) {
			XVisualInfo vinfo_template;
			vinfo_template.visualid = (VisualID)visual_id;

			int num_visuals = 0;
			XVisualInfo* vi = XGetVisualInfo(df_plat->display, VisualIDMask, &vinfo_template, &num_visuals);
			if (!vi) continue;
			if ((!transparent || vi->depth == 32) && best_depth == 0) {
				best_config = i;
				best_depth = vi->depth;
			}

			if ((!(transparent) || vi->depth == 32) && (samples <= hints->samples && samples > best_samples)) {
				best_depth = vi->depth;
				best_config = i;
				best_samples = samples;
				XFree(vi);
				continue;
			}
		}
#endif

		if (samples <= hints->samples && samples > best_samples) {
			best_config = i;
			best_samples = samples;
		}
	}

	EGLConfig config = configs[best_config];
	ctx->config = config;

	DF_FREE(configs);

	EGLint attribs[20];
	{
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, attribs, 20);

		if (hints->major || hints->minor) {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_MAJOR_VERSION, hints->major);
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_MINOR_VERSION, hints->minor);
		}

		if (hints->profile == DF_GL_CORE) {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT);
		} else if (hints->profile == DF_GL_COMPATIBILITY) {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT);
		} else if (hints->profile == DF_GL_FORWARD_COMPATIBILITY) {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE, EGL_TRUE);
		}


		df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_OPENGL_ROBUST_ACCESS, hints->robustness);
		df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_OPENGL_DEBUG, hints->debug);

		#ifndef EGL_CONTEXT_RELEASE_BEHAVIOR_KHR
			#define EGL_CONTEXT_RELEASE_BEHAVIOR_KHR 0x2097
		#endif

		#ifndef EGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_KHR
			#define EGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_KHR 0x2098
		#endif

		if (hints->releaseBehavior == DF_GL_RELEASE_FLUSH) {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_RELEASE_BEHAVIOR_KHR, EGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_KHR);
		} else {
			df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_RELEASE_BEHAVIOR_KHR, 0x0000);
		}

		df_attrib_stack_push_attribs(&stack, EGL_NONE, EGL_NONE);
	}

	ctx->ctx = df_egl_create_context(df_plat->EGL_display, config, hints->shareEGL, attribs);
	if (ctx->ctx == NULL) {
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, attribs, 20);
		df_attrib_stack_push_attribs(&stack, EGL_CONTEXT_CLIENT_VERSION, hints->major);
		df_attrib_stack_push_attribs(&stack, EGL_NONE, EGL_NONE);
		ctx->ctx = df_egl_create_context(df_plat->EGL_display, config, hints->shareEGL, attribs);
	}

	if (ctx->ctx == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EGL_CONTEXT,  "Failed to create an EGL context.");
		return DF_FALSE;
	}

	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "EGL context initalized.");
	return DF_TRUE;
}

DF_Bool df_window_set_context_egl(DF_Window* win, DF_EglContext* ctx) {
	DF_ASSERT(win);
	if (ctx == NULL && win->src.ctx.egl != NULL) {
		#ifdef DF_WAYLAND
			if (df_using_wayland() == DF_TRUE) {
				wl_egl_window_destroy(win->src.ctx.egl->eglWindow);
			}
		#endif

		win->src.ctx.egl = NULL;
		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "EGL window surface freed");
		return DF_TRUE;
	}

	win->src.ctx.egl = ctx;
	win->src.gfxType = df_gfx_egl;

#ifdef DF_WAYLAND
	if (df_using_wayland() == DF_TRUE)
        win->src.ctx.egl->eglWindow = wl_egl_window_create(win->src.surface, win->w, win->h);
#endif

	#ifndef EGL_OPENGL_ES1_BIT
	#define EGL_OPENGL_ES1_BIT 0x1
	#endif

#ifdef DF_X11
	if (df_using_wayland() == DF_FALSE) {
		/*  This is required so that way the user can create their own OpenGL context after df_window_create is used */
		XVisualInfo* result;
		XVisualInfo desired;
		EGLint visualID = 0, count = 0;

		df_egl_get_config_attrib(df_plat->EGL_display, ctx->config, EGL_NATIVE_VISUAL_ID, &visualID);
		if (visualID) {
			desired.visualid = (VisualID)visualID;
			result = XGetVisualInfo(df_plat->display, VisualIDMask, &desired, &count);
		} else  df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EGL_CONTEXT,  "Failed to fetch a valid EGL VisualID");

		if (result == NULL || count == 0) {
			if (win->src.window == 0) {
				/* try to create a EGL context anyway (this will work if you're not using a NVidia driver) */
				win->internal.flags &= ~(u32)DF_WINDOW_EGL;
				df_create_window_platform("", win->internal.flags, win);
			}
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EGL_CONTEXT,  "Failed to find a valid visual for the EGL config");
		} else {
			DF_Bool showWindow = DF_FALSE;
			char* name = NULL;
			if (win->src.window) {
				showWindow = (df_window_is_minimized(win) == DF_FALSE);
				name = DF_XGetWindowName(win->src.window);
				df_window_close_platform(win);
			}

			if (DF_XCreateWindow(*result, name ? name : "", win->internal.flags, win) == DF_FALSE) {
				return DF_FALSE;
			}

			if (name != NULL) XFree(name);

			if (showWindow) {
				df_window_show(win);
			}
			XFree(result);
		}
	}
#endif

	DF_GlHints* hints = df_get_global_hints_open_gl();

	EGLint surf_attribs[9];

	{
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, surf_attribs, 9);

		const char present_opaque_str[] = "EGL_EXT_present_opaque";
		DF_Bool opaque_extension_Found = df_extension_supported_platform_egl(present_opaque_str, sizeof(present_opaque_str));

		#ifndef EGL_PRESENT_OPAQUE_EXT
		#define EGL_PRESENT_OPAQUE_EXT 0x31df
		#endif

		#ifndef EGL_GL_COLORSPACE_KHR
		#define EGL_GL_COLORSPACE_KHR 0x309D
		#ifndef EGL_GL_COLORSPACE_SRGB_KHR
		#define EGL_GL_COLORSPACE_SRGB_KHR 0x3089
		#endif
		#endif

		const char gl_colorspace_str[] = "EGL_KHR_gl_colorspace";
		DF_Bool gl_colorspace_Found = df_extension_supported_platform_egl(gl_colorspace_str, sizeof(gl_colorspace_str));

		if (hints->sRGB && gl_colorspace_Found) {
			df_attrib_stack_push_attribs(&stack, EGL_GL_COLORSPACE_KHR, EGL_GL_COLORSPACE_SRGB_KHR);
		}

		if (!(win->internal.flags & DF_WINDOW_TRANSPARENT) && opaque_extension_Found)
			df_attrib_stack_push_attribs(&stack, EGL_PRESENT_OPAQUE_EXT, EGL_TRUE);

		if (hints->doubleBuffer == 0) {
			df_attrib_stack_push_attribs(&stack, EGL_RENDER_BUFFER, EGL_SINGLE_BUFFER);
		}

		df_attrib_stack_push_attribs(&stack, EGL_NONE, EGL_NONE);
	}
	#if defined(DF_MACOS)
		void* layer = df_get_layer_osx();

		df_window_set_layer_osx(win, layer);

		win->src.ctx.egl->surface = df_egl_create_window_surface(df_plat->EGL_display, (EGLConfig)ctx->config, (EGLNativeWindowType) layer, surf_attribs);
	#elif defined(DF_WINDOWS)
		win->src.ctx.egl->surface = df_egl_create_window_surface(df_plat->EGL_display, (EGLConfig)ctx->config, (EGLNativeWindowType) win->src.window, surf_attribs);
	#elif defined(DF_WAYLAND)
		if (df_using_wayland() == DF_TRUE)
			win->src.ctx.egl->surface = df_egl_create_window_surface(df_plat->EGL_display, (EGLConfig)ctx->config, (EGLNativeWindowType) win->src.ctx.egl->eglWindow, surf_attribs);
		else
    #endif
    #ifdef DF_X11
        win->src.ctx.egl->surface = df_egl_create_window_surface(df_plat->EGL_display, (EGLConfig)ctx->config, (EGLNativeWindowType) win->src.window, surf_attribs);
    #else
    {}
    #endif
	#ifdef DF_WASM
		win->src.ctx.egl->surface = eglCreateWindowSurface(df_plat->EGL_display, (EGLConfig)ctx->config, 0, 0);
	#endif

	if (win->src.ctx.egl->surface == EGL_NO_SURFACE) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_EGL_CONTEXT, "Failed to create an EGL surface.");
		return DF_FALSE;
	}

	df_egl_make_current(df_plat->EGL_display, win->src.ctx.egl->surface, win->src.ctx.egl->surface, win->src.ctx.egl->ctx);
	df_egl_swap_buffers(df_plat->EGL_display, win->src.ctx.egl->surface);

	df_window_swap_interval_egl(win, 0);

#ifdef DF_MACOS
	df_osx_init_view(win, win->src.view);
#endif

	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "EGL context initalized.");
	return DF_TRUE;
}

DF_EglContext* df_window_get_context_egl(DF_Window* win) {
	if (win->src.gfxType == DF_WINDOW_OPEN_GL) return NULL;
	return win->src.ctx.egl;
}

void* df_window_get_surface_egl(DF_Window* win) {
	if (win->src.gfxType == DF_WINDOW_OPEN_GL || win->src.ctx.egl == NULL) return NULL;
	return win->src.ctx.egl->surface;
}

void df_delete_context_ptr_egl(DF_EglContext* ctx) {
	if (df_plat->EGL_display == NULL) return;

	df_egl_destroy_surface(df_plat->EGL_display, ctx->surface);
	df_egl_destroy_context(df_plat->EGL_display, ctx->ctx);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "EGL context freed");
}

void df_window_make_current_context_egl(DF_Window* win) { if (win) DF_ASSERT(win->src.ctx.egl);
	if (win == NULL)
        df_egl_make_current(df_plat->EGL_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    else {
        df_egl_make_current(df_plat->EGL_display, win->src.ctx.egl->surface, win->src.ctx.egl->surface, win->src.ctx.egl->ctx);
    }
}

void df_window_swap_buffers_egl(DF_Window* win) {
	if (df_egl_swap_buffers)
		df_egl_swap_buffers(df_plat->EGL_display, win->src.ctx.egl->surface);
	#ifdef DF_OPENGL
	else df_window_swap_buffers_open_gl(win);
	#endif
}

void* df_get_current_context_egl(void) {
	return df_egl_get_current_context();
}

void* df_get_current_surface_egl(void) {
	return df_egl_get_current_surface(EGL_DRAW);
}

df_proc df_get_proc_address_egl(const char* procname) {
	#if defined(DF_WINDOWS)
	df_proc proc = (df_proc) GetProcAddress(df_plat->nativeGL_handle, procname);

		if (proc)
			return proc;
	#endif

	return (df_proc) df_plat->eglGetProcAddress(procname);
}

DF_Bool df_extension_supported_platform_egl(const char* extension, size_t len) {
	const char* extensions = df_egl_query_string(df_plat->EGL_display, EGL_EXTENSIONS);
	return extensions != NULL && df_extension_supported_str(extensions, extension, len);
}

void df_window_swap_interval_egl(DF_Window* win, i32 swapInterval) {
	DF_ASSERT(win != NULL);

	void* ctx = df_egl_get_current_context();
	void* surface = df_egl_get_current_surface(EGL_DRAW);
	if (ctx == win->src.ctx.egl->ctx && surface == win->src.ctx.egl->surface) {
		df_egl_swap_interval(df_plat->EGL_display, swapInterval);
		return;
	}

	df_egl_make_current(df_plat->EGL_display, win->src.ctx.egl->surface, win->src.ctx.egl->surface, win->src.ctx.egl->ctx);
	df_egl_swap_interval(df_plat->EGL_display, swapInterval);
    df_egl_make_current(df_plat->EGL_display, surface, surface, ctx);
}

DF_Bool df_extension_supported_egl(const char* extension, size_t len) {
	if (df_extension_supported_base(extension, len, df_get_proc_address_egl))  return DF_TRUE;
    return df_extension_supported_platform_egl(extension, len);
}

DF_Window* df_get_current_window_egl(void) {
	void* ctx = df_get_current_context_egl();
	void* surf = df_get_current_surface_egl();

	for (DF_Window* win = df_plat->root; win->next; win = win->next) {
		DF_EglContext* winGlCtx = df_window_get_context_egl(win);
		if (winGlCtx == NULL) continue;

		void* winCtx = df_egl_context_get_source_context(winGlCtx);
		if (ctx == winCtx && surf == df_window_get_surface_egl(win)) return win;
	}

	return NULL;
}

DF_EglContext* df_create_context_egl(DF_GlHints* hints) {
	DF_EglContext* ctx = (DF_EglContext*)DF_ALLOC(sizeof(DF_EglContext));
	if (df_create_context_ptr_egl(ctx, hints) == DF_FALSE) {
		DF_FREE(ctx);
		return NULL;
	}
	return ctx;
}

void df_delete_context_egl(DF_EglContext* ctx) {
	df_delete_context_ptr_egl(ctx);
	DF_FREE(ctx);
}

DF_EglContext* df_copy_context_egl(DF_EglContext* ctx) {
	DF_EglContext* newCtx = (DF_EglContext*)DF_ALLOC(sizeof(DF_EglContext));
	df_copy_context_ptr_egl(ctx, newCtx);
	return newCtx;
}

DF_Bool df_copy_context_ptr_egl(DF_EglContext* ctx, DF_EglContext* newCtx) {
	DF_ASSERT(ctx); DF_ASSERT(newCtx);
	DF_MEMCPY(newCtx, ctx, sizeof(DF_EglContext));
	return DF_TRUE;
}

#endif /* DF_EGL */

/*
	end of DF_EGL defines
*/

/* end of DF_GL (OpenGL, EGL, OSMesa )*/

/*
	DF_VULKAN defines
*/
#ifdef DF_VULKAN
#ifdef DF_MACOS
#include <objc/message.h>
#endif

DF_Bool df_load_vulkan(void) {
	if (df_plat->vulkan_handle) return DF_TRUE;
	const char* names[] = {
		#ifdef DF_WINDOWS
			"vulkan-1.dll",
		#endif
		#ifdef DF_MACOS
			"libvulkan.1.dylib",
		#endif
		#ifdef DF_UNIX
			"libvulkan.so.1",
			"libvulkan.so"
		#endif
	};

	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (df_plat->vulkan_handle) break;
		#ifdef DF_WINDOWS
		df_plat->vulkan_handle = LoadLibraryA(names[i]);
		#else
		df_plat->vulkan_handle = dlopen(names[i], RTLD_LAZY | RTLD_LOCAL);
		#endif
	}

	if (!df_plat->vulkan_handle) {
		return DF_FALSE;
	}

	#ifdef DF_WINDOWS
		df_plat->vkGetInstanceProcAddress = (df_proc(*)(void*, const char*))(df_proc)GetProcAddress((HMODULE)df_plat->vulkan_handle, "vkGetInstanceProcAddr");
	#else
		void* lib = dlsym(df_plat->vulkan_handle, "vkGetInstanceProcAddr");
		if (lib != NULL) DF_MEMCPY(&df_plat->vkGetInstanceProcAddress, &lib, sizeof(df_plat->vkGetInstanceProcAddress));
	#endif

	if (df_plat->vkGetInstanceProcAddress == NULL) {
		return DF_FALSE;
	}


	return DF_TRUE;
}

#define df_load_vk(member, type, sym) if (df_plat->member == NULL) df_plat->member = (type)df_get_instance_proc_address_vulkan(instance, sym); DF_ASSERT(df_plat->member);

void df_unload_vulkan(void) {
	if (!df_plat->vulkan_handle) return;
	#ifdef DF_WINDOWS
	    FreeLibrary((HMODULE)df_plat->vulkan_handle);
	#elif defined(DF_UNIX)
	    dlclose(df_plat->vulkan_handle);
	#endif /* OSX doesn't need it's handle freed */

    df_plat->vulkan_handle = NULL;
}

df_proc df_get_instance_proc_address_vulkan(VkInstance instance, const char* procname) {
	DF_ASSERT(df_plat->vkGetInstanceProcAddress);
	return df_plat->vkGetInstanceProcAddress(instance, procname);
}

const char** df_get_required_instance_extensions_vulkan(size_t* count) {
    static const char* arr[2] = {VK_KHR_SURFACE_EXTENSION_NAME};
    arr[1] = df_vk_surface;
    if (count != NULL) *count = 2;

    return (const char**)arr;
}

#ifndef DF_MACOS
VkResult df_window_create_surface_vulkan(DF_Window* win, VkInstance instance, VkSurfaceKHR* surface) {
    DF_ASSERT(win != NULL); DF_ASSERT(instance);
	DF_ASSERT(surface != NULL);
    *surface = VK_NULL_HANDLE;

#ifdef DF_X11
	df_load_vk(vkCreateXlibSurfaceKHR, df_vk_create_xlib_surface_khr_proc, "vkCreateXlibSurfaceKHR");
    VkXlibSurfaceCreateInfoKHR x11 = { VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, 0, 0, (Display*) df_plat->display, (Window) win->src.window };
    return df_plat->vkCreateXlibSurfaceKHR(instance, &x11, NULL, surface);
#endif
#if defined(DF_WAYLAND)
    df_load_vk(vkCreateWaylandSurfaceKHR, df_vk_create_wayland_surface_khr_proc, "vkCreateWaylandSurfaceKHR");
    VkWaylandSurfaceCreateInfoKHR wayland = { VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR, 0, 0, (struct wl_display*) df_plat->wl_display, (struct wl_surface*) win->src.surface };
    return df_plat->vkCreateWaylandSurfaceKHR(instance, &wayland, NULL, surface);
#elif defined(DF_WINDOWS)
    df_load_vk(vkCreateWin32SurfaceKHR, df_vk_create_win32_surface_khr_proc, "vkCreateWin32SurfaceKHR");
    VkWin32SurfaceCreateInfoKHR win32 = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, 0, 0, df_plat->instance, (HWND)win->src.window };
    return df_plat->vkCreateWin32SurfaceKHR(instance, &win32, NULL, surface);
#endif
}
#endif

DF_Bool df_get_physical_device_presentation_support_vulkan(VkInstance instance, VkPhysicalDevice physicalDevice, u32 queueFamilyIndex) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

#ifdef DF_X11
	df_load_vk(vkGetPhysicalDeviceXlibPresentationSupportKHR, df_vk_get_physical_device_xlib_presentation_support_khr_proc, "vkGetPhysicalDeviceXlibPresentationSupportKHR");
	Visual* visual = DefaultVisual(df_plat->display, DefaultScreen(df_plat->display));
    DF_Bool out = df_plat->vkGetPhysicalDeviceXlibPresentationSupportKHR(physicalDevice, queueFamilyIndex, df_plat->display, XVisualIDFromVisual(visual));
    return out;
#endif
#if defined(DF_WAYLAND)
    df_load_vk(vkGetPhysicalDeviceWaylandPresentationSupportKHR, df_vk_get_physical_device_wayland_presentation_support_khr_proc, "vkGetPhysicalDeviceWaylandPresentationSupportKHR");
    DF_Bool wlout = df_plat->vkGetPhysicalDeviceWaylandPresentationSupportKHR(physicalDevice, queueFamilyIndex, df_plat->wl_display);
    return wlout;
#elif defined(DF_WINDOWS)
	df_load_vk(vkGetPhysicalDeviceWin32PresentationSupportKHR, df_vk_get_physical_device_win32_presentation_support_khr_proc, "vkGetPhysicalDeviceWin32PresentationSupportKHR");
	DF_Bool out = df_plat->vkGetPhysicalDeviceWin32PresentationSupportKHR(physicalDevice, queueFamilyIndex);
	return out;
#elif defined(DF_MACOS) && !defined(DF_MACOS_X11)
	DF_UNUSED(physicalDevice);
	DF_UNUSED(queueFamilyIndex);
    return DF_FALSE; /* TODO */
#endif
}


#undef df_load_vk
#endif /* end of df_vulkan */

/*
This is where OS specific stuff starts
*/

/* start of unix (wayland or X11 (unix) ) defines */

#ifdef DF_UNIX

#define df_load_library(x, lib) if (x == NULL) x = dlopen(lib, RTLD_LAZY | RTLD_LOCAL)
#define df_free_library(x) if (x != NULL) dlclose(x); x = NULL;
#define df_proc_def(proc, name) if (name##SRC == NULL && proc != NULL) { \
	void* ptr = dlsym(proc, #name); \
	if (ptr != NULL) DF_MEMCPY(&name##SRC, &ptr, sizeof(PFN_##name)); \
}

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <time.h>

void df_stop_check_events(void) {

	df_plat->eventWait_forceStop[2] = 1;
	while (1) {
		const char byte = 0;
		const ssize_t result = write(df_plat->eventWait_forceStop[1], &byte, 1);
		if (result == 1 || result == -1)
			break;
	}
}

u64 df_unix_get_time_ns(void);
u64 df_unix_get_time_ns(void) {
	struct timespec ts;
	static i32 clock = -1;
	if (clock == -1) {
		#if defined(_POSIX_MONOTONIC_CLOCK)
		if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0)
			clock = CLOCK_MONOTONIC;
		else
		#endif
			clock = CLOCK_REALTIME;
	}

    const u64 scale_factor = 1000000000;
    clock_gettime(clock, &ts);
    return (u64)ts.tv_sec * scale_factor + (u64)ts.tv_nsec;
}

void df_wait_for_event(i32 waitMS) {
	if (waitMS == 0) return;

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


	if (df_using_wayland()) {
		#ifdef DF_WAYLAND
		fds[0].fd = wl_display_get_fd(df_plat->wl_display);

		/* empty the queue */
		while (wl_display_prepare_read(df_plat->wl_display) != 0) {
			/* error occured when dispatching the queue */
			if (wl_display_dispatch_pending(df_plat->wl_display) == -1) {
				return;
			}
		}

		/* send any pending requests to the compositor */
		while (wl_display_flush(df_plat->wl_display) == -1) {

			/* queue is full dispatch them */
			if (errno == EAGAIN) {
				if (wl_display_dispatch_pending(df_plat->wl_display) == -1) {
					return;
				}
			} else {
				return;
			}
		}
		#endif
	} else {
		#ifdef DF_X11
		fds[0].fd = ConnectionNumber(df_plat->display);
		#endif
	}


	u64 start = df_unix_get_time_ns();
	if (df_using_wayland()) {
		#ifdef DF_WAYLAND
		while (wl_display_dispatch_pending(df_plat->wl_display) == 0) {
			if (poll(fds, 1, waitMS) <= 0) {
				wl_display_cancel_read(df_plat->wl_display);
				break;
			} else {
				if (wl_display_read_events(df_plat->wl_display) == -1)
					return;
			}

			if (waitMS != DF_EVENT_WAIT_NEXT) {
				waitMS -= (i32)(df_unix_get_time_ns() - start) / (i32)1e+6;
			}
		}

		/* queue contains events from read, dispatch them */
		if (wl_display_dispatch_pending(df_plat->wl_display) == -1) {
			return;
		}
		#endif
	} else {
		#ifdef DF_X11
		while (XPending(df_plat->display) == 0) {
			if (poll(fds, 1, waitMS) <= 0)
				break;

			if (waitMS != DF_EVENT_WAIT_NEXT) {
				waitMS -= (i32)(df_unix_get_time_ns() - start) / (i32)1e+6;
			}
		}
		#endif
	}

	/* drain any data in the stop request */
	if (df_plat->eventWait_forceStop[2]) {
		char data[64];
        DF_MEMZERO(data, sizeof(data));
        (void)!read(df_plat->eventWait_forceStop[0], data, sizeof(data));

		df_plat->eventWait_forceStop[2] = 0;
	}
}

char* df_strtok(char* str, const char* delimStr);
char* df_strtok(char* str, const char* delimStr) {
    static char* static_str = NULL;

    if (str != NULL)
        static_str = str;

    if (static_str == NULL) {
        return NULL;
    }

    while (*static_str != '\0') {
        DF_Bool delim = 0;
        const char* d;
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

    char* token_start = static_str;
    while (*static_str != '\0') {
        int delim = 0;
        const char* d;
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

#ifdef DF_X11
i32 DF_INIT_PLATFORM_X11(const char* className, DF_InitFlags flags);
void df_deinit_platform_x11(void);
#endif
#ifdef DF_WAYLAND
i32 DF_INIT_PLATFORM_WAYLAND(const char* className, DF_InitFlags flags);
void df_deinit_platform_wayland(void);
#endif

void df_load_x11(void);
void df_load_wayland(void);

#if !defined(DF_X11) || !defined(DF_WAYLAND)
void df_load_x11(void) { }
void df_load_wayland(void) { }
#endif

/*
 * Sadly we have to use magic linux keycodes
 * We can't use X11 functions, because that breaks Wayland, but they use the same keycodes so there's no use redeffing them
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

i32 DF_INIT_PLATFORM(const char* className, DF_InitFlags flags) {
#ifdef DF_WAYLAND
	if (!(flags & DF_INIT_X11)) {
		df_plat->useWaylandBool = DF_TRUE;
		df_load_wayland();
		i32 ret = DF_INIT_PLATFORM_WAYLAND(className, flags);

		if (ret == 0) {
			return 0;
		} else {
			#ifdef DF_X11
				df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_WAYLAND,  "Falling back to X11");
				df_plat->useWaylandBool = DF_FALSE;
			#else
				return ret;
				#endif
		}
	} else {
		df_plat->useWaylandBool = DF_FALSE;
	}
#endif
#ifdef DF_X11
	df_load_x11();
	return DF_INIT_PLATFORM_X11(className, flags);
#else
	return 0;
#endif
}


void df_deinit_platform(void) {
    if (df_plat->eventWait_forceStop[0] || df_plat->eventWait_forceStop[1]){
        close(df_plat->eventWait_forceStop[0]);
        close(df_plat->eventWait_forceStop[1]);
    }
#ifdef DF_WAYLAND
	if (df_using_wayland()) {
		df_deinit_platform_wayland();
		return;
	}
#endif
#ifdef DF_X11
	df_deinit_platform_x11();
#endif
}

size_t df_unix_stringlen(const char* name);
size_t df_unix_stringlen(const char* name) {
	size_t i = 0;
    while (name[i]) { i++; }
	return i;
}

void df_unix_parse_uri(DF_Window* win, char* data);
void df_unix_parse_uri(DF_Window* win, char* data) {
	const char* prefix = (const char*)"file://";
	char* line;
	while ((line = (char*)df_strtok(data, "\r\n"))) {
		data = NULL;

		if (line[0] == '#')
			continue;

		char* l;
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
		char* path = (char*)DF_ALLOC(len + 1);

		size_t index = 0;
		while (*line) {
			if (line[0] == '%' && line[1] && line[2]) {
				char digits[3] = {0};
				digits[0] = line[1];
				digits[1] = line[2];
				digits[2] = '\0';
				path[index] = (char) DF_STRTOL(digits, NULL, 16);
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
		df_data_drop_callback(win, (const char*)path, len + 1, DF_DATA_FILE);
		DF_FREE(path);
	}
}

#if !defined(DF_X11) && defined(DF_OPENGL)
DF_Bool df_load_gl(void) { return DF_FALSE; }
#endif

#endif /* end of wayland or X11 defines */


/*


Start of *nix defines


*/

#ifdef DF_X11
#ifdef DF_WAYLAND
#define DF_FUNC(func) func##_X11
#else
#define DF_FUNC(func) func
#endif

#ifdef df_x11_debug
	#define df_x11_crash_on_error
#endif

#include <dlfcn.h>
#include <unistd.h>

#include <limits.h> /* for data limits (mainly used in drag and drop functions) */
#include <poll.h>

#if !defined(DF_NO_X11_CURSOR) && defined(DF_X11)
	#include <X11/Xcursor/Xcursor.h>
#endif

#include <X11/Xatom.h>
#include <X11/keysymdef.h>
#include <X11/extensions/sync.h>

#include <X11/XKBlib.h> /* for converting keycode to string */
#include <X11/cursorfont.h> /* for hiding */
#include <X11/extensions/shapeconst.h>
#include <X11/extensions/shape.h>
#include <X11/extensions/XInput2.h>

#ifdef DF_OPENGL
	#ifndef __gl_h_
		#define __gl_h_
		#define DF_GL_NDEF
		#define GLubyte     unsigned char
		#define GLenum      unsigned int
		#define GLint       int
		#define GLuint      unsigned int
		#define GLsizei     int
		#define GLfloat     float
		#define GLvoid      void
		#define GLbitfield  unsigned int
		#define GLintptr    ptrdiff_t
		#define GLsizeiptr  ptrdiff_t
		#define GLboolean   unsigned char
	#endif

	#include <GL/glx.h> /* GLX defs, xlib.h, gl.h */
	#ifndef GLX_MESA_swap_control
		#define  GLX_MESA_swap_control
	#endif

	#ifdef DF_GL_NDEF
		#undef __gl_h_
		#undef GLubyte
		#undef GLenum
		#undef GLint
		#undef GLuint
		#undef GLsizei
		#undef GLfloat
		#undef GLvoid
		#undef GLbitfield
		#undef GLintptr
		#undef GLsizeiptr
		#undef GLboolean
	#endif
	typedef GLXContext(*DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB_PROC)(Display*, GLXFBConfig, GLXContext, Bool, const int*);
	typedef const char* (*DF_GL_X_QUERY_EXTENSIONS_STRING_PROC)(Display* dpy, int screen);
	typedef XVisualInfo* (*DF_GL_X_CHOOSE_VISUAL_PROC)(Display*, int, int*);
	typedef GLXContext (*DF_GL_X_CREATE_CONTEXT_PROC)(Display*, XVisualInfo*, GLXContext, Bool);
	typedef Bool (*DF_GL_X_MAKE_CURRENT_PROC)(Display*, GLXDrawable, GLXContext);
	typedef GLXContext (*DF_GL_X_GET_CURRENT_CONTEXT_PROC)(void);
	typedef GLXContext (*DF_GL_X_GET_CURRENT_DRAWABLE_PROC)(void);
	typedef void (*DF_GL_X_SWAP_BUFFERS_PROC)(Display*, GLXDrawable);
	typedef PFNGLXSWAPINTERVALEXTPROC DF_GL_X_SWAP_INTERVAL_EXT_PROC;
	typedef __GLXextFuncPtr  (*DF_GL_X_GET_PROC_ADDRESS_PROC)(const u8*procname);
	typedef PFNGLXGETVISUALFROMFBCONFIGPROC DF_GL_X_GET_VISUAL_FROM_FB_CONFIG_PROC;
	typedef PFNGLXGETFBCONFIGATTRIBPROC DF_GL_X_GET_FB_CONFIG_ATTRIB_PROC;
	typedef __GLXextFuncPtr  (*DF_GL_X_GET_PROC_ADDRESS_ARB_PROC)(const u8*);
	typedef PFNGLXCHOOSEFBCONFIGPROC DF_GL_X_CHOOSE_FB_CONFIG_PROC;
	typedef void (*DF_GL_X_DESTROY_CONTEXT_PROC)(Display *dpy, GLXContext ctx);
	typedef GLXWindow (*DF_GL_X_CREATE_WINDOW_PROC)(Display*,GLXFBConfig,Window,const int*);
	typedef void (*DF_GL_X_DESTROY_WINDOW_PROC)(Display*,GLXWindow);
	typedef int (*df_glx_mesa_swap_control_proc) (int);
	typedef int (*df_glx_sgi_swap_control_proc) (int);

	DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB_PROC DF_GL_X_CREATE_CONTEXT_ATTRIBS_ARB;
	DF_GL_X_QUERY_EXTENSIONS_STRING_PROC DF_GL_X_QUERY_EXTENSIONS_STRING;
	DF_GL_X_CHOOSE_VISUAL_PROC DF_GL_X_CHOOSE_VISUAL;
	DF_GL_X_CREATE_CONTEXT_PROC DF_GL_X_CREATE_CONTEXT;
	DF_GL_X_MAKE_CURRENT_PROC DF_GL_X_MAKE_CURRENT;
	DF_GL_X_GET_CURRENT_CONTEXT_PROC DF_GL_X_GET_CURRENT_CONTEXT;
	DF_GL_X_GET_CURRENT_DRAWABLE_PROC DF_GL_X_GET_CURRENT_DRAWABLE;
	DF_GL_X_SWAP_BUFFERS_PROC  DF_GL_X_SWAP_BUFFERS;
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

	DF_Bool df_load_gl(void) {
		DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
		if (df_using_wayland()) return DF_FALSE;
		if (df_plat->nativeGL_handle && df_plat->glGetProcAddress != NULL) {
			return DF_TRUE;
		}

		const char* glxSonames[] = {
			#if defined(__CYGWIN__)
				"libGL-1.so",
			#elif defined(__OpenBSD__) || defined(__NetBSD__)
				"libGL.so",
			#else
				"libGLX.so.0",
				"libGL.so.1",
				"libGL.so",
			#endif
		};

		for (int i = 0; sizeof(glxSonames) / sizeof(char*);  i++) {
			df_plat->nativeGL_handle = dlopen(glxSonames[i], RTLD_LAZY | RTLD_LOCAL);
			if (df_plat->nativeGL_handle)
				break;
		}

		void* ptr = dlsym(df_plat->nativeGL_handle, "glXGetProcAddress");
		DF_ASSERT(ptr != NULL);
		DF_MEMCPY(&df_plat->glGetProcAddress, &ptr, sizeof(void*));
		#define DF_GL_PROC_DEF(var, type, sym) if (var == NULL) var = (type)df_plat->glGetProcAddress(sym);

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
				df_debug_callback(DF_DEBUG_WARNING, DF_INFO_OPEN_GL,  "Failed to load swap interval function");
			} else {
				df_debug_callback(DF_DEBUG_WARNING, DF_INFO_OPEN_GL,  "Failed to load swap interval function, fallingback to the native swapinterval function");
			}
		}
		#undef DF_GL_PROC_DEF

		return DF_TRUE;
	}
#endif

/* atoms needed for drag and drop */
#if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
		typedef XcursorImage* (*PFN_XcursorImageCreate)(int, int);
		typedef void (*PFN_XcursorImageDestroy)(XcursorImage*);
		typedef Cursor(*PFN_XcursorImageLoadCursor)(Display*, const XcursorImage*);
#endif

#if !defined(DF_NO_X11_XI_PRELOAD)
		typedef int (* PFN_XISelectEvents)(Display*,Window,XIEventMask*,int);
		PFN_XISelectEvents XISelectEventsSRC = NULL;
		#define XISelectEvents XISelectEventsSRC

		void* X11Xihandle = NULL;
#endif

#if !defined(DF_NO_X11_EXT_PRELOAD)
		typedef void (* PFN_XSyncIntToValue)(XSyncValue*, int);
		PFN_XSyncIntToValue XSyncIntToValueSRC = NULL;
		#define XSyncIntToValue XSyncIntToValueSRC

		typedef Status (* PFN_XSyncSetCounter)(Display*, XSyncCounter, XSyncValue);
		PFN_XSyncSetCounter XSyncSetCounterSRC = NULL;
		#define XSyncSetCounter XSyncSetCounterSRC

		typedef XSyncCounter (* PFN_XSyncCreateCounter)(Display*, XSyncValue);
		PFN_XSyncCreateCounter XSyncCreateCounterSRC = NULL;
		#define XSyncCreateCounter XSyncCreateCounterSRC

		typedef void (* PFN_XShapeCombineMask)(Display*,Window,int,int,int,Pixmap,int);
		PFN_XShapeCombineMask XShapeCombineMaskSRC;
		#define XShapeCombineMask XShapeCombineMaskSRC

		typedef void (* PFN_XShapeCombineRegion)(Display*,Window,int,int,int,Region,int);
		PFN_XShapeCombineRegion XShapeCombineRegionSRC;
		#define XShapeCombineRegion XShapeCombineRegionSRC
		void* X11XEXThandle = NULL;
#endif

#if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
		PFN_XcursorImageLoadCursor XcursorImageLoadCursorSRC = NULL;
		PFN_XcursorImageCreate XcursorImageCreateSRC = NULL;
		PFN_XcursorImageDestroy XcursorImageDestroySRC = NULL;

		#define XcursorImageLoadCursor XcursorImageLoadCursorSRC
		#define XcursorImageCreate XcursorImageCreateSRC
		#define XcursorImageDestroy XcursorImageDestroySRC

		void* X11Cursorhandle = NULL;
#endif

DF_Bool df_wait_for_show_event_x11(DF_Window* win);
DF_Bool df_wait_for_show_event_x11(DF_Window* win) {
    XEvent dummy;
    while (!XCheckTypedWindowEvent(df_plat->display, win->src.window, VisibilityNotify, &dummy)) {
		df_wait_for_event(100);
    }

	return DF_TRUE;
}

void df_x11_ic_callback(XIC ic, char* clientData, char* callData);
void df_x11_ic_callback(XIC ic, char* clientData, char* callData) {
	DF_UNUSED(ic); DF_UNUSED(callData);
    DF_Window* win = (DF_Window*)(void*)clientData;
    win->src.ic = NULL;
}

void df_x11_im_callback(XIM im, char* clientData, char* callData);
void df_x11_im_callback(XIM im, char* clientData, char* callData) {
	DF_UNUSED(im); DF_UNUSED(clientData); DF_UNUSED(callData);
	df_plat->im = NULL;
}

void df_x11_im_init_callback(Display* display, XPointer clientData, XPointer callData);
void df_x11_im_init_callback(Display* display, XPointer clientData, XPointer callData) {
	DF_UNUSED(display); DF_UNUSED(clientData); DF_UNUSED(callData);

	if (df_plat->im) {
		return;
	}

	df_plat->im = XOpenIM(df_plat->display, 0, NULL, NULL);
	if (df_plat->im == NULL) {
		return;
	}

    DF_Bool found = DF_FALSE;
    XIMStyles* styles = NULL;

    if (XGetIMValues(df_plat->im, XNQueryInputStyle, &styles, NULL) != NULL) {
        found = DF_FALSE;
	} else {
		for (unsigned int i = 0;  i < styles->count_styles;  i++) {
			if (styles->supported_styles[i] == (XIMPreeditNothing | XIMStatusNothing)) {
				found = DF_TRUE;
				break;
			}
		}

	    XFree(styles);
	}

	if (found == DF_FALSE) {
		XCloseIM(df_plat->im);
		df_plat->im = NULL;
	}

	XIMCallback callback;
	callback.callback = (XIMProc) df_x11_im_callback;
	callback.client_data = NULL;
	XSetIMValues(df_plat->im, XNDestroyCallback, &callback, NULL);
}

void* df_get_display_x11(void) { return df_plat->display; }
u64 df_window_get_window_x11(DF_Window* win) { return (u64)win->src.window; }

DF_Format df_x_image_get_format(XImage* image);
DF_Format df_x_image_get_format(XImage* image) {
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
                return DF_FORMAT_ARGB8;  /* ambiguous without alpha */
            break;
    }
	return DF_FORMAT_ARGB8;
}


DF_Bool df_window_create_surface_ptr(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	DF_ASSERT(surface != NULL);
	surface->data = data;
	surface->w = w;
	surface->h = h;
	surface->format = format;

	XWindowAttributes attrs;
	if (XGetWindowAttributes(df_plat->display, win->src.window, &attrs) == 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "Failed to get window attributes.");
		return DF_FALSE;
	}

	surface->native.bitmap = XCreateImage(df_plat->display,  attrs.visual,  (u32)attrs.depth,
										ZPixmap, 0, NULL, (u32)surface->w, (u32)surface->h, 32, 0);

	surface->native.buffer = (u8*)DF_ALLOC((size_t)(w * h * 4));
	surface->native.format = df_x_image_get_format(surface->native.bitmap);

	if (surface->native.bitmap == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER,  "Failed to create XImage.");
		return DF_FALSE;
	}

	surface->native.format = DF_FORMAT_BGRA8;
	return DF_TRUE;
}

DF_Format DF_FUNC(df_native_format)(void) { return DF_FORMAT_BGRA8; }

DF_Bool DF_FUNC(df_create_surface_ptr) (u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	return df_window_create_surface_ptr(df_plat->root, data, w, h, format, surface);
}

void DF_FUNC(df_window_blit_surface) (DF_Window* win, DF_Surface* surface) {
	DF_ASSERT(surface != NULL);
	surface->native.bitmap->data = (char*)surface->native.buffer;
	df_copy_image_data((u8*)surface->native.buffer, surface->w, DF_MIN(win->h, surface->h), surface->native.format, surface->data, surface->format, surface->convertFunc);

	XPutImage(df_plat->display, win->src.window, win->src.gc, surface->native.bitmap, 0, 0, 0, 0, (u32)DF_MIN(win->w, surface->w), (u32)DF_MIN(win->h, surface->h));
	surface->native.bitmap->data = NULL;
	return;
}

void DF_FUNC(df_surface_free_ptr) (DF_Surface* surface) {
	DF_ASSERT(surface != NULL);
	DF_FREE(surface->native.buffer);
	XDestroyImage(surface->native.bitmap);
	return;
}

void DF_FUNC(df_window_set_border) (DF_Window* win, DF_Bool border) {
	DF_ASSERT(win != NULL);
	if (border)
		win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
	else
		win->internal.chrome = (DF_Chrome)(win->internal.chrome & (u32)~DF_CHROME_DECOR);
	df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
	DF_FUNC(df_window_update_chrome)(win);
}

/* Motif window-manager hint bits (mwm.h): functions the WM may offer */
#define df_mwm_func_resize    (1L << 0)
#define df_mwm_func_move      (1L << 1)
#define df_mwm_func_minimize  (1L << 2)
#define df_mwm_func_maximize  (1L << 3)
#define df_mwm_func_close     (1L << 4)

void DF_FUNC(df_window_update_chrome) (DF_Window* win) {
	DF_ASSERT(win != NULL);
	if (win->src.window == 0) return; /* GL windows get their X window later */

	DF_Chrome chrome = win->internal.chrome;
	/* a resize-locked window offers no sizing frame or maximize */
	if (win->internal.flags & DF_WINDOW_NO_RESIZE)
		chrome = (DF_Chrome)(chrome & (u32)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));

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
	if (chrome & DF_CHROME_FRAME)     functions |= df_mwm_func_resize;
	functions |= df_mwm_func_move; /* moving is not a chrome element */
	if (chrome & DF_CHROME_MINIMIZE)  functions |= df_mwm_func_minimize;
	if (chrome & DF_CHROME_MAXIMIZE)  functions |= df_mwm_func_maximize;
	if (chrome & DF_CHROME_CLOSE)     functions |= df_mwm_func_close;
	hints.functions = functions;

	/* decorations: all-or-nothing — per-element decoration bits are
	   WM-defined and unreliable; functions carry the granularity */
	hints.decorations = (chrome & DF_CHROME_DECOR) ? 1 : 0;

	XChangeProperty(df_plat->display, win->src.window, df_plat->_MOTIF_WM_HINTS, df_plat->_MOTIF_WM_HINTS, 32, PropModeReplace, (u8*)&hints, (sizeof(hints) / sizeof(long)));
}

void DF_FUNC(df_window_set_raw_mouse_mode_platform) (DF_Window* win, DF_Bool state) {
	DF_UNUSED(win);
	unsigned char mask[XIMaskLen(XI_RawMotion)];
	DF_MEMZERO(mask, sizeof(mask));
	if (state) XISetMask(mask, XI_RawMotion);

	XIEventMask em;
	em.deviceid = XIAllMasterDevices;
	em.mask_len = sizeof(mask);
	em.mask = mask;

	XISelectEvents(df_plat->display, XDefaultRootWindow(df_plat->display), &em, 1);
}

void DF_FUNC(df_window_capture_mouse_platform) (DF_Window* win, DF_Bool state) {
	if (state) {
		unsigned int event_mask = ButtonPressMask | ButtonReleaseMask | PointerMotionMask;
		XGrabPointer(df_plat->display, win->src.window, True, event_mask, GrabModeAsync, GrabModeAsync, win->src.window, None, CurrentTime);
	} else {
		XUngrabPointer(df_plat->display, CurrentTime);
	}
}

void df_window_get_visual(XVisualInfo* visual, DF_Bool transparent);
void df_window_get_visual(XVisualInfo* visual, DF_Bool transparent) {
	visual->visual = DefaultVisual(df_plat->display, DefaultScreen(df_plat->display));
	visual->depth = DefaultDepth(df_plat->display, DefaultScreen(df_plat->display));
	if (transparent) {
		XMatchVisualInfo(df_plat->display, DefaultScreen(df_plat->display), 32, TrueColor, visual); /*!< for RGBA backgrounds */
		if (visual->depth != 32)
			df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "Failed to load a 32-bit depth.");
	}
}

int DF_XErrorHandler(Display* display, XErrorEvent* ev);
int DF_XErrorHandler(Display* display, XErrorEvent* ev) {
    char errorText[512];
    XGetErrorText(display, ev->error_code, errorText, sizeof(errorText));

    char buf[1024];
    DF_SNPRINTF(buf, sizeof(buf),  "[X Error] %s\n  Error code: %d\n  Request code: %d\n  Minor code: %d\n  Serial: %lu\n",
             errorText,
             ev->error_code, ev->request_code, ev->minor_code, ev->serial);

    df_debug_callback(DF_DEBUG_ERROR, DF_ERR_X11, buf);
    df_plat->x11Error = ev;

	#ifdef df_x11_crash_on_error
	DF_ASSERT(0);
	#endif

    return 0;
}

char* DF_XGetWindowName(Window window) {
	Atom actualType;
	int actualFormat;
	unsigned long nitems, bytesAfter;
	char* name = NULL;

	if (XGetWindowProperty(df_plat->display, window, df_plat->_NET_WM_NAME, 0, (~0L), False, df_plat->UTF8_STRING, &actualType, &actualFormat, &nitems, &bytesAfter, (u8**)&name) == Success && name) {
		return name;
	}

	if (XFetchName(df_plat->display, window, &name) != Success) return NULL;
	return name;
}

DF_Bool DF_XCreateWindow (XVisualInfo visual, const char* name, DF_WindowFlags flags, DF_Window* win) {
	i64 event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask | FocusChangeMask |
						LeaveWindowMask | EnterWindowMask | ExposureMask | VisibilityChangeMask | PropertyChangeMask;

	/* make X window attrubutes */
	XSetWindowAttributes swa;
    DF_MEMZERO(&swa, sizeof(swa));

	win->src.parent = DefaultRootWindow(df_plat->display);

	Colormap cmap;
	swa.colormap = cmap = XCreateColormap(df_plat->display,
		win->src.parent,
		visual.visual, AllocNone);
	swa.event_mask = event_mask;
    swa.background_pixmap = None;

	/* create the window */
	win->src.window = XCreateWindow(df_plat->display, win->src.parent, win->x, win->y, (u32)win->w, (u32)win->h,
		0, visual.depth, InputOutput, visual.visual,
		CWBorderPixel | CWColormap | CWEventMask, &swa);

	if (win->src.window == 0) return DF_FALSE;

	win->src.flashEnd = 0;

	XFreeColors(df_plat->display, cmap, NULL, 0, 0);

	XSaveContext(df_plat->display, win->src.window, df_plat->context, (XPointer)win);

	win->src.gc = XCreateGC(df_plat->display, win->src.window, 0, NULL);

	if (df_plat->im) {
		XIMCallback callback;
		callback.callback = (XIMProc) df_x11_ic_callback;
		callback.client_data = (XPointer) win;

		win->src.ic = XCreateIC(df_plat->im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, win->src.window, XNFocusWindow, win->src.window, XNDestroyCallback, &callback, NULL);
	}

	/* In your .desktop app, if you set the property
	    StartupWMClass=DF that will assoicate the launcher icon
	     with your application - robrohan */

	XClassHint hint;
	hint.res_name = (char*)(name ? name : "DF");
	hint.res_class = (char*)df_plat->className;
	XSetClassHint(df_plat->display, win->src.window, &hint);

	XWMHints hints;
	DF_MEMZERO(&hints, sizeof(hints));
	hints.flags = StateHint;
	hints.initial_state = NormalState;

	XSetWMHints(df_plat->display, win->src.window, &hints);

	XSelectInput(df_plat->display, (Drawable) win->src.window, event_mask); /*!< tell X11 what events we want */

	/* make it so the user can't close the window until the program does */
	XSetWMProtocols(df_plat->display, (Drawable) win->src.window, &df_plat->WM_DELETE_WINDOW, 1);
	/* set the background */
	df_window_set_name(win, name);

	if (!(flags & DF_WINDOW_NO_POSITION))
		XMoveWindow(df_plat->display, (Drawable) win->src.window, win->x, win->y); /*!< move the window to it's proper cords */

	if (flags & DF_WINDOW_ALLOW_DND) { /* init drag and drop atoms and turn on drag and drop for this window */
		win->internal.flags |= DF_WINDOW_ALLOW_DND;

		/* actions */
		const u8 version = 5;

		XChangeProperty(df_plat->display, win->src.window,
			df_plat->XdndAware, 4, 32,
			PropModeReplace, &version, 1); /*!< turns on drag and drop */
	}

#ifdef DF_ADVANCED_SMOOTH_RESIZE
    Atom protcols[2] = {df_plat->_NET_WM_SYNC_REQUEST, df_plat->WM_DELETE_WINDOW};
    XSetWMProtocols(df_plat->display, win->src.window, protcols, 2);

    XSyncValue initial_value;
    XSyncIntToValue(&initial_value, 0);
    win->src.counter = XSyncCreateCounter(df_plat->display, initial_value);

    XChangeProperty(df_plat->display, win->src.window, df_plat->_NET_WM_SYNC_REQUEST_COUNTER, XA_CARDINAL, 32, PropModeReplace, (u8*)&win->src.counter, 1);
#endif

	win->src.x = win->x;
	win->src.y = win->y;
	win->src.w = win->w;
	win->src.h = win->h;

	XSetWindowBackground(df_plat->display, win->src.window, None);
    XClearWindow(df_plat->display, win->src.window);

	/* stupid hack to make resizing the window less bad */
	XSetWindowBackgroundPixmap(df_plat->display, win->src.window, None);

	return DF_TRUE;
}

DF_Window* DF_FUNC(df_create_window_platform) (const char* name, DF_WindowFlags flags, DF_Window* win) {
	if ((flags & DF_WINDOW_OPEN_GL) || (flags & DF_WINDOW_EGL)) {
		win->src.window = 0;
		return win;
	}

	XVisualInfo visual;
	df_window_get_visual(&visual, DF_BOOL(win->internal.flags & DF_WINDOW_TRANSPARENT));
	if (DF_XCreateWindow(visual, name, flags, win) == DF_FALSE) return NULL;
	/* apply chrome hints (functions/decorations) for partial masks;
	   a no-op write for the default all-on mask */
	DF_FUNC(df_window_update_chrome)(win);
	return win; /*return newly created window */
}

DF_Bool DF_FUNC(df_get_global_mouse) (i32* fX, i32* fY) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	i32 x, y;
	u32 z;
	Window window1, window2;
	XQueryPointer(df_plat->display, XDefaultRootWindow(df_plat->display), &window1, &window2, fX, fY, &x, &y, &z);
	return DF_TRUE;
}

void DF_XHandleClipboardSelection(XEvent* event);
void DF_XHandleClipboardSelection(XEvent* event) { DF_UNUSED(event);
    const XSelectionRequestEvent* request = &event->xselectionrequest;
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

        XChangeProperty(df_plat->display, request->requestor, request->property,
                        XA_ATOM, 32, PropModeReplace, (u8*) targets, sizeof(targets) / sizeof(Atom));
    }  else if (request->target == df_plat->MULTIPLE) {
		Atom* targets = NULL;

		Atom actualType = 0;
		int actualFormat = 0;
		unsigned long count = 0, bytesAfter = 0;

		XGetWindowProperty(df_plat->display, request->requestor, request->property, 0, LONG_MAX,
							False, df_plat->ATOM_PAIR, &actualType, &actualFormat, &count, &bytesAfter, (u8**) &targets);

		unsigned long i;
		for (i = 0; i < (u32)count; i += 2) {
			if (targets[i] == df_plat->UTF8_STRING || targets[i] == XA_STRING)
				XChangeProperty(df_plat->display, request->requestor, targets[i + 1], targets[i],
					8, PropModeReplace, (const unsigned char *)df_plat->unixClipboard->data, (i32)df_plat->unixClipboard->length);
			else
				targets[i + 1] = None;
		}

		XChangeProperty(df_plat->display,
			request->requestor, request->property, df_plat->ATOM_PAIR, 32,
			PropModeReplace, (u8*) targets, (i32)count);

		XFlush(df_plat->display);
		XFree(targets);
	} else if (request->target == df_plat->SAVE_TARGETS)
        XChangeProperty(df_plat->display, request->requestor, request->property, 0, 32, PropModeReplace, NULL, 0);
    else {
        int i;
        for (i = 0;  i < formatCount;  i++) {
			if (request->target != formats[i])
				continue;
			XChangeProperty(df_plat->display, request->requestor, request->property, request->target,
								8, PropModeReplace, (u8*) df_plat->unixClipboard->data, (i32)df_plat->unixClipboard->length);
		}
	}

    XEvent reply = { SelectionNotify };
    reply.xselection.property = request->property;
    reply.xselection.display = request->display;
    reply.xselection.requestor = request->requestor;
    reply.xselection.selection = request->selection;
    reply.xselection.target = request->target;
    reply.xselection.time = request->time;

    XSendEvent(df_plat->display, request->requestor, False, 0, &reply);
	XFlush(df_plat->display);
}

i32 DF_XHandleClipboardSelectionHelper(void);

DF_Key DF_FUNC(df_physical_to_mapped_key) (DF_Key key) {
    KeyCode keycode = (KeyCode)df_key_to_native(key);
    KeySym sym = XkbKeycodeToKeysym(df_plat->display, keycode, 0, 0);

    switch (sym) {
        case XK_BackSpace: return DF_KEY_BACK_SPACE;
        case XK_Tab:       return DF_KEY_TAB;
        case XK_Return:    return DF_KEY_RETURN;
        case XK_Escape:    return DF_KEY_ESCAPE;
        case XK_Delete:    return DF_KEY_DELETE;
        case XK_F1:  return DF_KEY_F1;
        case XK_F2:  return DF_KEY_F2;
        case XK_F3:  return DF_KEY_F3;
        case XK_F4:  return DF_KEY_F4;
        case XK_F5:  return DF_KEY_F5;
        case XK_F6:  return DF_KEY_F6;
        case XK_F7:  return DF_KEY_F7;
        case XK_F8:  return DF_KEY_F8;
        case XK_F9:  return DF_KEY_F9;
        case XK_F10: return DF_KEY_F10;
        case XK_F11: return DF_KEY_F11;
        case XK_F12: return DF_KEY_F12;
        case XK_F13: return DF_KEY_F13;
        case XK_F14: return DF_KEY_F14;
        case XK_F15: return DF_KEY_F15;
        case XK_F16: return DF_KEY_F16;
        case XK_F17: return DF_KEY_F17;
        case XK_F18: return DF_KEY_F18;
        case XK_F19: return DF_KEY_F19;
        case XK_F20: return DF_KEY_F20;
        case XK_F21: return DF_KEY_F21;
        case XK_F22: return DF_KEY_F22;
        case XK_F23: return DF_KEY_F23;
        case XK_F24: return DF_KEY_F24;
        case XK_F25: return DF_KEY_F25;
        case XK_Shift_L:   return DF_KEY_SHIFT_L;
        case XK_Shift_R:   return DF_KEY_SHIFT_R;
        case XK_Control_L: return DF_KEY_CONTROL_L;
        case XK_Control_R: return DF_KEY_CONTROL_R;
        case XK_Alt_L:     return DF_KEY_ALT_L;
        case XK_Alt_R:     return DF_KEY_ALT_R;
        case XK_Super_L:   return DF_KEY_SUPER_L;
        case XK_Super_R:   return DF_KEY_SUPER_R;
        case XK_Caps_Lock: return DF_KEY_CAPS_LOCK;
        case XK_Num_Lock:  return DF_KEY_NUM_LOCK;
        case XK_Scroll_Lock:return DF_KEY_SCROLL_LOCK;
        case XK_Up:        return DF_KEY_UP;
        case XK_Down:      return DF_KEY_DOWN;
        case XK_Left:      return DF_KEY_LEFT;
        case XK_Right:     return DF_KEY_RIGHT;
        case XK_Home:      return DF_KEY_HOME;
        case XK_End:       return DF_KEY_END;
        case XK_Page_Up:   return DF_KEY_PAGE_UP;
        case XK_Page_Down: return DF_KEY_PAGE_DOWN;
        case XK_Insert:    return DF_KEY_INSERT;
        case XK_Menu:      return DF_KEY_MENU;
        case XK_KP_Add:      return DF_KEY_PAD_PLUS;
        case XK_KP_Subtract: return DF_KEY_PAD_MINUS;
        case XK_KP_Multiply: return DF_KEY_PAD_MULTIPLY;
        case XK_KP_Divide:   return DF_KEY_PAD_SLASH;
        case XK_KP_Equal:    return DF_KEY_PAD_EQUAL;
        case XK_KP_Enter:    return DF_KEY_PAD_RETURN;
        case XK_KP_Decimal:  return DF_KEY_PAD_PERIOD;
        case XK_KP_0: return DF_KEY_PAD0;
        case XK_KP_1: return DF_KEY_PAD1;
        case XK_KP_2: return DF_KEY_PAD2;
        case XK_KP_3: return DF_KEY_PAD3;
        case XK_KP_4: return DF_KEY_PAD4;
        case XK_KP_5: return DF_KEY_PAD5;
        case XK_KP_6: return DF_KEY_PAD6;
        case XK_KP_7: return DF_KEY_PAD7;
        case XK_KP_8: return DF_KEY_PAD8;
        case XK_KP_9: return DF_KEY_PAD9;
        case XK_Print: return DF_KEY_PRINT_SCREEN;
        case XK_Pause: return DF_KEY_PAUSE;
        default: break;
    }

	if ((key >= DF_KEY_F13 && key <= DF_KEY_F25) ||
		(key >= DF_KEY_PAD_SLASH && key <= DF_KEY_PAD_RETURN) ||
		(key >= DF_KEY_WORLD1 && key <= DF_KEY_WORLD2) || key == DF_KEY_PAUSE
	) return key;

    if (sym < 256) {
        return (DF_Key)sym;
    }

    return DF_KEY_NULL;
}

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
					XIRawEvent* raw = (XIRawEvent *)E.xcookie.data;
					if (raw->valuators.mask_len == 0) {
						XFreeEventData(df_plat->display, &E.xcookie);
						return;
					}

					i32 index = 0;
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
				default: break;
			}

			XFreeEventData(df_plat->display, &E.xcookie);
			return;
		}
	}

	DF_Window* win = NULL;
	if (XFindContext(df_plat->display, E.xany.window, df_plat->context, (XPointer*) &win) != 0) {
		return;
	}

	if (win->src.flashEnd) {
		if ((win->src.flashEnd <= df_unix_get_time_ns()) || df_window_is_in_focus(win)) {
			df_window_flash(win, DF_FLASH_CANCEL);
		}
	}


	/*
		Repeated key presses are sent as a release followed by another press at the same time.
		We want to convert that into a single key press event with the repeat flag set
	*/

	DF_Bool keyRepeat = DF_FALSE;

	if (E.type == KeyRelease && XEventsQueued(df_plat->display, QueuedAfterReading)) {
		XEvent NE;
		XPeekEvent(df_plat->display, &NE);
		if (NE.type == KeyPress && E.xkey.time == NE.xkey.time && E.xkey.keycode == NE.xkey.keycode) {
			/* Use the next KeyPress event */
			XNextEvent(df_plat->display, &E);
			keyRepeat = DF_TRUE;
		}
	}

	switch (E.type) {
		case KeyPress: {
			if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG)) return;
			DF_Key value = (u8)df_key_from_native(E.xkey.keycode);

			XkbStateRec state;
			XkbGetState(df_plat->display, XkbUseCoreKbd, &state);
			DF_KEY_UPDATE_KEY_MODS(win, (state.locked_mods & LockMask), (state.locked_mods & Mod2Mask), (state.locked_mods & Mod3Mask));

			if (win->src.ic && XFilterEvent(&E, None) == False) {
				char buffer[100];
				char* chars = buffer;

				Status status;
				size_t count = (size_t)Xutf8LookupString(win->src.ic, &E.xkey, buffer, sizeof(buffer) - 1, NULL, &status);

				if (status == XBufferOverflow) {
					chars = (char*)DF_ALLOC(count + 1);
					count = (size_t)Xutf8LookupString(win->src.ic, &E.xkey, chars, (int)count, NULL, &status);
				}

				if (status == XLookupChars || status == XLookupBoth) {
					chars[count] = '\0';
					for (size_t index = 0; index < count;
						DF_KEY_CHAR_CALLBACK(win, df_decode_utf8(&chars[index], &index))
					);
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
				if ((u8)sym != (u32)sym)
					sym = 0;

				DF_KEY_CHAR_CALLBACK(win, (u8)sym);
			}

			DF_KEY_CALLBACK(win, value, win->internal.mod, keyRepeat, DF_TRUE);
			break;
		}
		case KeyRelease: {
			if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG)) return;

			DF_Key value = (u8)df_key_from_native(E.xkey.keycode);

			XkbStateRec state;
			XkbGetState(df_plat->display, XkbUseCoreKbd, &state);
			DF_KEY_UPDATE_KEY_MODS(win, (state.locked_mods & LockMask), (state.locked_mods & Mod2Mask), (state.locked_mods & Mod3Mask));

			DF_KEY_CALLBACK(win, value, win->internal.mod, DF_FALSE, DF_FALSE);
			break;
		}
		case ButtonPress: {
			DF_Bool scroll = DF_FALSE;
			if (E.xbutton.button >= Button4 && E.xbutton.button <= 7) {
				scroll = DF_TRUE;
			}

			float scrollX = 0.0f;
			float scrollY = 0.0f;
			DF_MouseButton value = 0;

			switch (E.xbutton.button) {
				case Button1: value = DF_MOUSE_LEFT; break;
				case Button2: value = DF_MOUSE_MIDDLE; break;
				case Button3: value = DF_MOUSE_RIGHT; break;
				case Button4: scrollY = 1.0; break;
				case Button5: scrollY = -1.0; break;
				case 6: scrollX = 1.0f; break;
				case 7: scrollX = -1.0f; break;
				default:
					value = (u8)E.xbutton.button - Button1 - 4;
					break;
			}

			if (scroll) {
				DF_MOUSE_ICON_SCROLL_CALLBACK(win, scrollX, scrollY);
				break;
			}

			DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, DF_TRUE);
			break;
		}
		case ButtonRelease: {
			if (E.xbutton.button >= Button4 && E.xbutton.button <= 7) break;

			DF_MouseButton value = 0;
			switch(E.xbutton.button) {
				case Button1: value = DF_MOUSE_LEFT; break;
				case Button2: value = DF_MOUSE_MIDDLE; break;
				case Button3: value = DF_MOUSE_RIGHT; break;
				default:
					value = (u8)E.xbutton.button - Button1 - 4;
					break;
			}

			DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, DF_FALSE);
			break;
		}
		case MotionNotify:
			DF_MOUSE_ICON_MOTION_CALLBACK(win, E.xmotion.x, E.xmotion.y);
			break;

		case Expose: {
			DF_WINDOW_REFRESH_CALLBACK(win, E.xexpose.x, E.xexpose.y, E.xexpose.width, E.xexpose.height);

#ifdef DF_ADVANCED_SMOOTH_RESIZE
			XSyncValue value;
			XSyncIntToValue(&value, (i32)win->src.counter_value);
			XSyncSetCounter(df_plat->display, win->src.counter, value);
#endif
			break;
		}

		case PropertyNotify:
			if (E.xproperty.state != PropertyNewValue) break;

			if (E.xproperty.atom == df_plat->WM_STATE) {
				if (df_window_is_minimized(win) && !(win->internal.flags & DF_EVENT_WINDOW_MINIMIZED)) {
					DF_WINDOW_MINIMIZED_CALLBACK(win);
					break;
				}
			} else if (E.xproperty.atom == df_plat->_NET_WM_STATE) {
				if (df_window_is_maximized(win) && !(win->internal.flags & DF_WINDOW_MAXIMIZE)) {
					DF_WINDOW_MAXIMIZED_CALLBACK(win, win->x, win->y, win->w, win->h);
					break;
				}
			}

			df_window_check_mode(win);
			break;
		case MapNotify: case UnmapNotify: 		df_window_check_mode(win); break;
		case ClientMessage: {
			/* if the client closed the window */
			if (E.xclient.data.l[0] == (long)df_plat->WM_DELETE_WINDOW) {
				DF_WINDOW_CLOSE_CALLBACK(win);
				break;
			}
#ifdef DF_ADVANCED_SMOOTH_RESIZE
			if (E.xclient.message_type == df_plat->WM_PROTOCOLS && (Atom)E.xclient.data.l[0] == df_plat->_NET_WM_SYNC_REQUEST) {
				DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
				win->src.counter_value = 0;
				win->src.counter_value |= E.xclient.data.l[2];
				win->src.counter_value |= (E.xclient.data.l[3] << 32);

				XSyncValue value;
				XSyncIntToValue(&value, (i32)win->src.counter_value);
				XSyncSetCounter(df_plat->display, win->src.counter, value);
				break;
			}
#endif
			if ((win->internal.flags & DF_WINDOW_ALLOW_DND) == 0 || df_plat->x11Version > df_xdnd_version) {
				return;
			}

			i32 dragX = 0;
			i32 dragY = 0;

			if (E.xclient.message_type == df_plat->XdndEnter) {
				unsigned long count;
				Atom* formats;
				Atom real_formats[3];
				Bool list = E.xclient.data.l[1] & 1;

				df_plat->x11Source = (Window)E.xclient.data.l[0];
				df_plat->x11Version = E.xclient.data.l[1] >> 24;
				df_plat->x11Format = None;
				if (list) {
					Atom actualType;
					i32 actualFormat;
					unsigned long bytesAfter;

					XGetWindowProperty(
						df_plat->display, df_plat->x11Source, df_plat->XdndTypeList,
						0, LONG_MAX, False, 4,
						&actualType, &actualFormat, &count, &bytesAfter, (u8**)&formats
					);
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
					if (formats[i] == df_plat->XtextUriList)  df_plat->x11TransferType  = DF_DATA_FILE;
					else if (formats[i] == df_plat->XtextPlain) df_plat->x11TransferType  = DF_DATA_TEXT;
					else continue;

					df_plat->x11Format = (int)formats[i];
					break;
				}

				if (list && formats) {
					XFree(formats);
				}


				df_data_drag_callback(win, df_plat->x11TransferType , DF_DND_ACTION_ENTER, dragX, dragY);
			} else if (E.xclient.message_type == df_plat->XdndPosition) {
				const i32 xabs = (E.xclient.data.l[2] >> 16) & 0xffff;
				const i32 yabs = (E.xclient.data.l[2]) & 0xffff;
				Window dummy;
				i32 xpos, ypos;

				XTranslateCoordinates(
					df_plat->display, XDefaultRootWindow(df_plat->display), win->src.window,
					xabs, yabs, &xpos, &ypos, &dummy
				);

				dragX = xpos;
				dragY = ypos;

				DF_MOUSE_ICON_MOTION_CALLBACK(win, xpos, ypos);
                XEvent reply = { ClientMessage };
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
					Time time = (df_plat->x11Version >= 1)
						? (Time)E.xclient.data.l[2]
						: CurrentTime;
					XConvertSelection(
						df_plat->display, df_plat->XdndSelection, (Atom)df_plat->x11Format,
						df_plat->XdndSelection, win->src.window, time
					);
				} else if (df_plat->x11Version >= 2) {
                    XEvent reply = { ClientMessage };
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
			if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG) || E.xselection.property != df_plat->XdndSelection || !(win->internal.flags & DF_WINDOW_ALLOW_DND))
				return;
			char* data;
			unsigned long result;

			Atom actualType;
			i32 actualFormat;
			unsigned long bytesAfter;

			XGetWindowProperty(df_plat->display, E.xselection.requestor, E.xselection.property, 0, LONG_MAX, False, E.xselection.target, &actualType, &actualFormat, &result, &bytesAfter, (u8**) &data);

			if (result != 0) {
				df_unix_parse_uri(win, data);

				if (data)
					XFree(data);
			}

			if (df_plat->x11Version >= 2) {
				XEvent reply = { ClientMessage };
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
            if (win->src.ic) XSetICFocus(win->src.ic);
			DF_WINDOW_FOCUS_CALLBACK(win, 1);
			break;
		case FocusOut:
            if (win->src.ic) XUnsetICFocus(win->src.ic);
			DF_WINDOW_FOCUS_CALLBACK(win, 0);
			break;
		case EnterNotify: {
			DF_MOUSE_ICON_NOTIFY_CALLBACK(win, E.xcrossing.x, E.xcrossing.y, DF_TRUE);
			break;
		}

		case LeaveNotify: {
			DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, DF_FALSE);
			break;
		}
        case ReparentNotify:
            win->src.parent = E.xreparent.parent;
			break;
		case ConfigureNotify: {
			/* detect resize */
			if (E.xconfigure.width != win->src.w || E.xconfigure.height != win->src.h) {
				df_window_check_mode(win);
				win->src.w = E.xconfigure.width;
				win->src.h = E.xconfigure.height;
				DF_WINDOW_RESIZED_CALLBACK(win, E.xconfigure.width, E.xconfigure.height);
			}

			i32 x = E.xconfigure.x;
			i32 y = E.xconfigure.y;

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

DF_Bool DF_FUNC(df_window_fetch_size) (DF_Window* win, i32* w, i32* h) {
    XWindowAttributes attribs;
    XGetWindowAttributes(df_plat->display, win->src.window, &attribs);

    win->w = attribs.width;
    win->h = attribs.height;

	return df_window_get_size(win, w, h);
}

void DF_FUNC(df_poll_events) (void) {
	df_reset_prev_state();

	XPending(df_plat->display);
    /* if there is no unread queued events, get a new one */
	while (QLength(df_plat->display)) {
		DF_XHandleEvent();
	}
}

void DF_FUNC(df_window_move_platform) (DF_Window* win, i32 x, i32 y) {
	XMoveWindow(df_plat->display, win->src.window, x, y);
}


void DF_FUNC(df_window_resize_platform) (DF_Window* win, i32 w, i32 h) {
	if (df_window_is_hidden(win) == DF_FALSE) {
		XResizeWindow(df_plat->display, win->src.window, (u32)w, (u32)h);
	}
	if ((win->internal.flags & DF_WINDOW_NO_RESIZE)) {
		XSizeHints sh;
		sh.flags = (1L << 4) | (1L << 5);
		sh.min_width = sh.max_width = (i32)w;
		sh.min_height = sh.max_height = (i32)h;

		XSetWMSizeHints(df_plat->display, (Drawable) win->src.window, &sh, XA_WM_NORMAL_HINTS);
	}

	return;
}

void DF_FUNC(df_window_set_aspect_ratio) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);


	if (w == 0 && h == 0)
		return;
	XSizeHints hints;
	long flags;

	XGetWMNormalHints(df_plat->display, win->src.window, &hints, &flags);

	hints.flags |= PAspect;

	hints.min_aspect.x = hints.max_aspect.x = (i32)w;
	hints.min_aspect.y = hints.max_aspect.y = (i32)h;

	XSetWMNormalHints(df_plat->display, win->src.window, &hints);
    return;
}

void DF_FUNC(df_window_set_min_size) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);

    long flags;
	XSizeHints hints;
    DF_MEMZERO(&hints, sizeof(XSizeHints));

	XGetWMNormalHints(df_plat->display, win->src.window, &hints, &flags);

	hints.flags |= PMinSize;

	hints.min_width = (i32)w;
	hints.min_height = (i32)h;

	XSetWMNormalHints(df_plat->display, win->src.window, &hints);
    return;
}

void DF_FUNC(df_window_set_max_size) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);

    long flags;
	XSizeHints hints;
    DF_MEMZERO(&hints, sizeof(XSizeHints));

	XGetWMNormalHints(df_plat->display, win->src.window, &hints, &flags);

	hints.flags |= PMaxSize;

	hints.max_width = (i32)w;
	hints.max_height = (i32)h;

	XSetWMNormalHints(df_plat->display, win->src.window, &hints);
	return;
}

void df_toggle_x_maximized(DF_Window* win, DF_Bool maximized);
void df_toggle_x_maximized(DF_Window* win, DF_Bool maximized) {
	DF_ASSERT(win != NULL);

	XEvent xev = {0};
	xev.type = ClientMessage;
	xev.xclient.window = win->src.window;
	xev.xclient.message_type = df_plat->_NET_WM_STATE;
	xev.xclient.format = 32;
	xev.xclient.data.l[0] = maximized;
	xev.xclient.data.l[1] = (long int)df_plat->_NET_WM_STATE_MAXIMIZED_HORZ;
	xev.xclient.data.l[2] = (long int)df_plat->_NET_WM_STATE_MAXIMIZED_VERT;
	xev.xclient.data.l[3] = 0;
	xev.xclient.data.l[4] = 0;

	XSendEvent(df_plat->display, DefaultRootWindow(df_plat->display), False, SubstructureRedirectMask | SubstructureNotifyMask, &xev);
}

void DF_FUNC(df_window_maximize_platform) (DF_Window* win) {
    df_toggle_x_maximized(win, 1);
    return;
}

void DF_FUNC(df_window_focus) (DF_Window* win) {
	DF_ASSERT(win);

	XWindowAttributes attr;
	XGetWindowAttributes(df_plat->display, win->src.window, &attr);
	if (attr.map_state != IsViewable) return;

	XSetInputFocus(df_plat->display, win->src.window, RevertToPointerRoot, CurrentTime);
	XFlush(df_plat->display);
}

void DF_FUNC(df_window_raise) (DF_Window* win) {
	DF_ASSERT(win);
	XMapRaised(df_plat->display, win->src.window);
	df_window_set_fullscreen_platform(win, df_window_is_fullscreen(win));
}

void df_window_set_x_atom(DF_Window* win, Atom netAtom, DF_Bool fullscreen);
void df_window_set_x_atom(DF_Window* win, Atom netAtom, DF_Bool fullscreen) {
	DF_ASSERT(win != NULL);

	XEvent xev = {0};
	xev.xclient.type = ClientMessage;
	xev.xclient.serial = 0;
	xev.xclient.send_event = True;
	xev.xclient.message_type = df_plat->_NET_WM_STATE;
	xev.xclient.window = win->src.window;
	xev.xclient.format = 32;
	xev.xclient.data.l[0] = fullscreen;
	xev.xclient.data.l[1] = (long int)netAtom;
	xev.xclient.data.l[2] = 0;

	XSendEvent(df_plat->display, DefaultRootWindow(df_plat->display), False, SubstructureNotifyMask | SubstructureRedirectMask, &xev);
}

void DF_FUNC(df_window_set_fullscreen_platform)(DF_Window* win, DF_Bool fullscreen) {
	XRaiseWindow(df_plat->display, win->src.window);

	df_window_set_x_atom(win, df_plat->_NET_WM_STATE_FULLSCREEN, fullscreen);

	if (!(win->internal.flags & DF_WINDOW_TRANSPARENT)) {
		const unsigned char value = fullscreen;
		XChangeProperty(
			df_plat->display, win->src.window,
			df_plat->_NET_WM_BYPASS_COMPOSITOR, XA_CARDINAL, 32,
			PropModeReplace, &value, 1);
	}
}

void DF_FUNC(df_window_set_floating)(DF_Window* win, DF_Bool floating) {
    DF_ASSERT(win != NULL);
	df_window_set_x_atom(win, df_plat->_NET_WM_STATE_ABOVE, floating);
}

void DF_FUNC(df_window_set_opacity)(DF_Window* win, u8 opacity) {
	DF_ASSERT(win != NULL);
    const u32 value = (u32) (0xffffffffu * (double) opacity);
    XChangeProperty(df_plat->display, win->src.window,
					df_plat->NET_WM_WINDOW_OPACITY, XA_CARDINAL, 32, PropModeReplace, (unsigned char*) &value, 1);
}

void DF_FUNC(df_window_minimize_platform)(DF_Window* win) {
	DF_ASSERT(win != NULL);

	if (df_window_is_maximized(win)) return;

	win->internal.oldX = win->x;
	win->internal.oldY = win->y;
	win->internal.oldW = win->w;
	win->internal.oldH = win->h;
    XIconifyWindow(df_plat->display, win->src.window, DefaultScreen(df_plat->display));
	XFlush(df_plat->display);
}

void DF_FUNC(df_window_restore_platform)(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_toggle_x_maximized(win, DF_FALSE);
	XFlush(df_plat->display);
}

DF_Bool DF_FUNC(df_window_is_floating)(DF_Window* win) {
	Atom actual_type;
	int actual_format;
	unsigned long nitems, bytes_after;
	Atom* prop_return = NULL;

	int status = XGetWindowProperty(df_plat->display, win->src.window, df_plat->_NET_WM_STATE, 0, (~0L), False, XA_ATOM,
									&actual_type, &actual_format, &nitems, &bytes_after,
									(unsigned char **)&prop_return);

	if (status != Success || actual_type != XA_ATOM)
		return DF_FALSE;

    unsigned long i;
	for (i = 0; i < nitems; i++)
		if (prop_return[i] == df_plat->_NET_WM_STATE_ABOVE) return DF_TRUE;

	if (prop_return)
		XFree(prop_return);
	return DF_FALSE;
}

void DF_FUNC(df_window_set_name)(DF_Window* win, const char* name) {
	DF_ASSERT(win != NULL);
	if (name == NULL) name = "\0";

	Xutf8SetWMProperties(df_plat->display, win->src.window, name, name, NULL, 0, NULL, NULL, NULL);
	XStoreName(df_plat->display, win->src.window, name);

    XChangeProperty(
		df_plat->display, win->src.window, df_plat->_NET_WM_NAME, df_plat->UTF8_STRING,
		8, PropModeReplace, (u8*)name, (int)df_unix_stringlen(name)
	);
}

#ifndef DF_NO_PASSTHROUGH
void DF_FUNC(df_window_set_mouse_passthrough) (DF_Window* win, DF_Bool passthrough) {
	DF_ASSERT(win != NULL);
    if (passthrough) {
		Region region = XCreateRegion();
		XShapeCombineRegion(df_plat->display, win->src.window, ShapeInput, 0, 0, region, ShapeSet);
		XDestroyRegion(region);

		return;
	}

	XShapeCombineMask(df_plat->display, win->src.window, ShapeInput, 0, 0, None, ShapeSet);
}
#endif /* DF_NO_PASSTHROUGH */

DF_Bool DF_FUNC(df_window_set_icon_ex) (DF_Window* win, u8* data_src, i32 w, i32 h, DF_Format format, DF_Icon type) {
	DF_ASSERT(win != NULL);
	if (data_src == NULL) {
		DF_Bool res = (DF_Bool)XChangeProperty(
			df_plat->display, win->src.window, df_plat->_NET_WM_ICON, XA_CARDINAL, 32,
			PropModeReplace, (u8*)NULL, 0
		);
		return res;
	}

	i32 count = (i32)(2 + (w * h));

	unsigned long* data = (unsigned long*) DF_ALLOC((u32)count * sizeof(unsigned long));
    DF_ASSERT(data != NULL);

	DF_MEMZERO(data, (u32)count * sizeof(unsigned long));
    data[0] = (unsigned long)w;
	data[1] = (unsigned long)h;

	df_copy_image_data64((u8*)&data[2], w, h, DF_FORMAT_BGRA8, data_src, format, DF_TRUE, NULL);
	DF_Bool res = DF_TRUE;
	if (type & DF_ICON_TASKBAR) {
		res = (DF_Bool)XChangeProperty(
			df_plat->display, win->src.window, df_plat->_NET_WM_ICON, XA_CARDINAL, 32,
			PropModeReplace, (u8*)data, count
		);
	}

	df_copy_image_data64((u8*)&data[2], w, h, DF_FORMAT_BGRA8, data_src, format, DF_FALSE, NULL);

	if (type & DF_ICON_WINDOW) {
		XWMHints wm_hints;
		wm_hints.flags = IconPixmapHint;

		i32 depth = DefaultDepth(df_plat->display, DefaultScreen(df_plat->display));
		XImage *image = XCreateImage(df_plat->display, DefaultVisual(df_plat->display, DefaultScreen(df_plat->display)),
									(u32)depth, ZPixmap, 0, (char *)&data[2], (u32)w, (u32)h, 32, 0);

		wm_hints.icon_pixmap = XCreatePixmap(df_plat->display, win->src.window, (u32)w, (u32)h, (u32)depth);
		XPutImage(df_plat->display, wm_hints.icon_pixmap, DefaultGC(df_plat->display, DefaultScreen(df_plat->display)), image, 0, 0, 0, 0, (u32)w, (u32)h);
		image->data = NULL;
		XDestroyImage(image);

		XSetWMHints(df_plat->display, win->src.window, &wm_hints);
	}

	DF_FREE(data);
	XFlush(df_plat->display);
	return DF_BOOL(res);
}

df_mouse* DF_FUNC(df_create_mouse_standard) (DF_MouseIcon mouse) {
	u32 mouseIcon = 0;

    switch (mouse) {
        case DF_MOUSE_ICON_NORMAL: mouseIcon = XC_left_ptr; break;
        case DF_MOUSE_ICON_ARROW: mouseIcon = XC_left_ptr; break;
        case DF_MOUSE_ICON_IBEAM: mouseIcon = XC_xterm; break;
        case DF_MOUSE_ICON_WAIT: mouseIcon = XC_watch; break;
        case DF_MOUSE_ICON_CROSSHAIR: mouseIcon = XC_tcross; break;
        case DF_MOUSE_ICON_PROGRESS: mouseIcon = XC_watch; break;
        case DF_MOUSE_ICON_RESIZE_NWSE: mouseIcon = XC_top_left_corner; break;
        case DF_MOUSE_ICON_RESIZE_NESW: mouseIcon = XC_top_right_corner; break;
        case DF_MOUSE_ICON_RESIZE_EW: mouseIcon = XC_sb_h_double_arrow; break;
        case DF_MOUSE_ICON_RESIZE_NS: mouseIcon = XC_sb_v_double_arrow; break;
        case DF_MOUSE_ICON_RESIZE_NW: mouseIcon = XC_top_left_corner; break;
        case DF_MOUSE_ICON_RESIZE_N: mouseIcon = XC_top_side; break;
        case DF_MOUSE_ICON_RESIZE_NE: mouseIcon = XC_top_right_corner; break;
        case DF_MOUSE_ICON_RESIZE_E: mouseIcon = XC_right_side; break;
        case DF_MOUSE_ICON_RESIZE_SE: mouseIcon = XC_bottom_right_corner; break;
        case DF_MOUSE_ICON_RESIZE_S: mouseIcon = XC_bottom_side; break;
        case DF_MOUSE_ICON_RESIZE_SW: mouseIcon = XC_bottom_left_corner; break;
        case DF_MOUSE_ICON_RESIZE_W: mouseIcon = XC_left_side; break;
		case DF_MOUSE_ICON_RESIZE_ALL: mouseIcon = XC_fleur; break;
        case DF_MOUSE_ICON_NOT_ALLOWED: mouseIcon = XC_pirate; break;
        case DF_MOUSE_ICON_POINTING_HAND: mouseIcon = XC_hand2; break;
		default: return NULL;
	}

	Cursor cursor = XCreateFontCursor(df_plat->display, mouseIcon);
	return (df_mouse*)cursor;
}

df_mouse* DF_FUNC(df_create_mouse) (u8* data, i32 w, i32 h, DF_Format format) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	DF_ASSERT(data);
#ifndef DF_NO_X11_CURSOR
    XcursorImage* native = XcursorImageCreate((i32)w, (i32)h);
	native->xhot = 0;
	native->yhot = 0;
	DF_MEMZERO(native->pixels, (u32)(w * h * 4));
	df_copy_image_data((u8*)native->pixels, w, h, DF_FORMAT_BGRA8, data, format, NULL);

	Cursor cursor = XcursorImageLoadCursor(df_plat->display, native);
	XcursorImageDestroy(native);

	return (void*)cursor;
#else
	DF_UNUSED(data); DF_UNUSED(w); DF_UNUSED(h); DF_UNUSED(format);
	return NULL;
#endif
}

DF_Bool DF_FUNC(df_window_set_mouse_platform)(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win && mouse);
	XDefineCursor(df_plat->display, win->src.window, (Cursor)mouse);
	return DF_TRUE;
}

void DF_FUNC(df_free_mouse)(df_mouse* mouse) {
	DF_ASSERT(mouse);
	XFreeCursor(df_plat->display, (Cursor)mouse);
}

void DF_FUNC(df_window_move_mouse)(DF_Window* win, i32 x, i32 y) {
	DF_ASSERT(win != NULL);

	XEvent event;
	XQueryPointer(df_plat->display, DefaultRootWindow(df_plat->display),
		&event.xbutton.root, &event.xbutton.window,
		&event.xbutton.x_root, &event.xbutton.y_root,
		&event.xbutton.x, &event.xbutton.y,
		&event.xbutton.state);

	win->internal.lastMouseX = x - win->x;
	win->internal.lastMouseY = y - win->y;
	if (event.xbutton.x == x && event.xbutton.y == y)
		return;

	XWarpPointer(df_plat->display, None, win->src.window, 0, 0, 0, 0, (int) x - win->x, (int) y - win->y);
}

void DF_FUNC(df_window_hide)(DF_Window* win) {
	win->internal.flags |= (u32)DF_WINDOW_HIDE;
	XUnmapWindow(df_plat->display, win->src.window);

	XFlush(df_plat->display);
}

void DF_FUNC(df_window_show_platform) (DF_Window* win) {
	win->internal.flags &= ~(u32)DF_WINDOW_HIDE;

	if (df_window_is_hidden(win) == DF_FALSE) {
		return;
	}

	XMapWindow(df_plat->display, win->src.window);

	df_wait_for_show_event_x11(win);

	df_window_move(win, win->x, win->y);
	df_window_resize(win, win->w, win->h);
	df_window_set_fullscreen_platform(win, df_window_is_fullscreen(win));
	return;
}

void DF_FUNC(df_window_flash) (DF_Window* win, DF_FlashRequest request) {
	if (df_window_is_in_focus(win) && request) {
		return;
	}

	XWMHints* wmhints = XGetWMHints(df_plat->display, win->src.window);
	if (wmhints == NULL) return;

	if (request) {
		wmhints->flags |= XUrgencyHint;
		if (request == DF_FLASH_BRIEFLY)
			win->src.flashEnd = df_unix_get_time_ns() + (u64)1e+9;
		if (request == DF_FLASH_UNTIL_FOCUSED)
			win->src.flashEnd = (u64)-1;
	} else {
		win->src.flashEnd = 0;
		wmhints->flags &= ~XUrgencyHint;
	}

    XSetWMHints(df_plat->display, win->src.window, wmhints);
    XFree(wmhints);
}

DF_Bool DF_FUNC(df_read_clipboard_ptr) (DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* dataTransfer) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	DF_ASSERT(dataTransfer != NULL);

	if (requestedType != DF_DATA_TEXT) return DF_FALSE;
	dataTransfer->data = (char*)buffer;

	if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) == df_plat->helperWindow) {
		dataTransfer->length = df_plat->unixClipboard->length;
		if (buffer != NULL && df_plat->unixClipboard->data != NULL) {
			if (df_plat->unixClipboard->length > capacity) return DF_FALSE;

			DF_MEMCPY((char*)buffer, df_plat->unixClipboard->data, df_plat->unixClipboard->length);
		}

		dataTransfer->type = DF_DATA_TEXT;
		return DF_TRUE;
	}

	XEvent event;
	int format;
	unsigned long N, size;
	char* data;
	Atom target;

	XConvertSelection(df_plat->display, df_plat->CLIPBOARD, df_plat->UTF8_STRING, df_plat->XSEL_DATA, df_plat->helperWindow, CurrentTime);
	XSync(df_plat->display, 0);
	while (1) {
		XNextEvent(df_plat->display, &event);
		if (event.type != SelectionNotify) continue;

		if (event.xselection.selection != df_plat->CLIPBOARD || event.xselection.property == 0)
			return DF_FALSE;
		break;
	}

	XGetWindowProperty(event.xselection.display, event.xselection.requestor,
			event.xselection.property, 0L, (~0L), 0, AnyPropertyType, &target,
			&format, &size, &N, (u8**) &data);

	DF_Bool ret = DF_TRUE;

	size_t length = size;
	if (data[size - 1] != '\0') length += 1;

	if (size > capacity && buffer != NULL)
		ret = DF_FALSE;
	else if ((target == df_plat->UTF8_STRING || target == XA_STRING) && buffer != NULL) {
		DF_MEMCPY(buffer, data, size);
		buffer[length - 1] = '\0';

		XFree(data);
	} else if (buffer != NULL) ret = DF_FALSE;

	XDeleteProperty(event.xselection.display, event.xselection.requestor, event.xselection.property);

	dataTransfer->length = length;
	dataTransfer->type = DF_DATA_TEXT;
    return ret;
}

i32 DF_XHandleClipboardSelectionHelper(void) {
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
        default: break;
    }

    return 0;
}

DF_Bool DF_FUNC(df_write_clipboard)(const DF_DataTransfer* data) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

    /* request ownership of the clipboard section and request to convert it, this means its our job to convert it */
	XSetSelectionOwner(df_plat->display, df_plat->CLIPBOARD, df_plat->helperWindow, CurrentTime);
	if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) != df_plat->helperWindow) {
    	df_debug_callback(DF_DEBUG_ERROR, DF_ERR_CLIPBOARD,  "X11 failed to become owner of clipboard selection");
		return DF_FALSE;
	}

	if (df_plat->unixClipboard) {
		DF_FREE(df_plat->unixClipboard);
		df_plat->unixClipboard = NULL;
	}

	size_t length = data->length;
	if (data->data[data->length - 1] != '\0') {
		length += 1;
	}

	df_plat->unixClipboard = (DF_DataTransfer*)DF_ALLOC(sizeof(DF_DataTransfer) + data->length);
	DF_ASSERT(df_plat->unixClipboard != NULL);

	char* data_ptr = &((char*)(void*)df_plat->unixClipboard)[sizeof(DF_DataTransfer) - 1];
	DF_MEMCPY(data_ptr, data->data, data->length);
	data_ptr[length - 1] = '\0';

	df_plat->unixClipboard->data = (const char*)data_ptr;
	df_plat->unixClipboard->type = DF_DATA_TEXT;
	df_plat->unixClipboard->length = length;
	return DF_TRUE;
}

DF_Bool DF_FUNC(df_window_is_hidden)(DF_Window* win) {
	DF_ASSERT(win != NULL);
	XWindowAttributes windowAttributes;
	XGetWindowAttributes(df_plat->display, win->src.window, &windowAttributes);

	return (windowAttributes.map_state != IsViewable);
}

DF_Bool DF_FUNC(df_window_is_minimized)(DF_Window* win) {
	DF_ASSERT(win != NULL);

	Atom actual_type;
	i32 actual_format;
	unsigned long nitems, bytes_after;
	unsigned char* prop_data;

	i32 status = XGetWindowProperty(df_plat->display, win->src.window, df_plat->WM_STATE, 0, 2, False,
		AnyPropertyType, &actual_type, &actual_format,
		&nitems, &bytes_after, &prop_data);

	if (status == Success && nitems >= 1 && prop_data == (unsigned char*)IconicState) {
		XFree(prop_data);
		return DF_TRUE;
	}

	if (prop_data != NULL)
		XFree(prop_data);

	XWindowAttributes windowAttributes;
	XGetWindowAttributes(df_plat->display, win->src.window, &windowAttributes);
    return windowAttributes.map_state != IsViewable;
}

DF_Bool DF_FUNC(df_window_is_maximized)(DF_Window* win) {
	DF_ASSERT(win != NULL);

	Atom actual_type;
	i32 actual_format;
	unsigned long nitems, bytes_after;
	unsigned char* prop_data;

	i32 status = XGetWindowProperty(df_plat->display, win->src.window, df_plat->_NET_WM_STATE, 0, 1024, False,
		XA_ATOM, &actual_type, &actual_format,
		&nitems, &bytes_after, &prop_data);

	if (status != Success) {
		if (prop_data != NULL)
			XFree(prop_data);

		return DF_FALSE;
	}

	u64 i;
	for (i = 0; i < nitems; i++) {
		if (prop_data[i] == df_plat->_NET_WM_STATE_MAXIMIZED_VERT ||
			prop_data[i] == df_plat->_NET_WM_STATE_MAXIMIZED_HORZ) {
			XFree(prop_data);
			return DF_TRUE;
		}
	}

	if (prop_data != NULL)
		XFree(prop_data);

	return DF_FALSE;
}

void DF_XGetSystemContentDPI(float* dpi);
void DF_XGetSystemContentDPI(float* dpi) {
	if (dpi == NULL) return;
	float dpiOutput = 96.0f;

	char* rms = XResourceManagerString(df_plat->display);
	if (rms == NULL) return;

	XrmDatabase db = XrmGetStringDatabase(rms);
	if (db == NULL) return;

	XrmValue value;
	char* type = NULL;

	if (XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &value) && type && DF_STRNCMP(type, "String", 7) == 0)
		dpiOutput = (float)DF_ATOF(value.addr);
	XrmDestroyDatabase(db);

	if (dpi) *dpi = dpiOutput;
}

XRRModeInfo* DF_XGetMode(XRRCrtcInfo* ci, XRRScreenResources* res, RRMode mode, DF_MonitorMode* foundMode);
XRRModeInfo* DF_XGetMode(XRRCrtcInfo* ci, XRRScreenResources* res, RRMode mode, DF_MonitorMode* foundMode) {
	XRRModeInfo* mi = None;
	for (i32 j = 0; j < res->nmode; j++) {
		if (res->modes[j].id ==  mode)
			mi = &res->modes[j];
	}

	if (mi == None) return NULL;

	if ((mi->modeFlags & RR_Interlace) != 0) return NULL;

	foundMode->w = (i32)mi->width;
	foundMode->h = (i32)mi->height;
	if (ci->rotation == RR_Rotate_90 || ci->rotation == RR_Rotate_270) {
		foundMode->w = (i32)mi->height;
		foundMode->h = (i32)mi->width;
	} else {
		foundMode->w = (i32)mi->width;
		foundMode->h = (i32)mi->height;
	}

	df_split_bpp((u32)DefaultDepth(df_plat->display, DefaultScreen(df_plat->display)), foundMode);

	foundMode->src = (void*)mode;

	foundMode->refreshRate = 0;
	if (mi->hTotal == 0 || mi->vTotal == 0)
		return mi;

    u32 vTotal = mi->vTotal;

    if (mi->modeFlags & RR_DoubleScan) {
        vTotal *= 2;
    }

    if (mi->modeFlags & RR_Interlace) {
        vTotal /= 2;
    }

	i32 numerator = (i32)mi->dotClock;
	i32 denominator = (i32)(mi->hTotal * vTotal);
	float refreshRate = 0;

	if (denominator <= 0) {
		denominator = 1;
	}

	refreshRate = ((float)numerator / (float)denominator);

	foundMode->refreshRate = DF_ROUNDF((refreshRate * 100)) / 100.0f;
	return mi;
}

void DF_FUNC(df_poll_monitors) (void) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

	Window root = XDefaultRootWindow(df_plat->display);
	XRRScreenResources* res = XRRGetScreenResourcesCurrent(df_plat->display, root);
	if (res == 0) {
		return;
	}

	RROutput primary = XRRGetOutputPrimary(df_plat->display, root);

	for (DF_MonitorNode* node = df_plat->monitors.list.head; node; node = node->next) {
		node->disconnected = DF_TRUE;
	}

	for (i32 i = 0; i < res->noutput; i++) {
		DF_MonitorNode* node = NULL;
		for (node = df_plat->monitors.list.head; node; node = node->next) {
			if (node->rrOutput == res->outputs[i]) {
				break;
			}
		}

		DF_Monitor monitor;

		XRROutputInfo* info = XRRGetOutputInfo(df_plat->display, res, res->outputs[i]);
		if (info == NULL) continue;
		if (info->connection != RR_Connected || info->crtc == None) {
			XRRFreeOutputInfo(info);
			continue;
		}

		XRRCrtcInfo* ci = XRRGetCrtcInfo(df_plat->display, res, info->crtc);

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
			monitor.physW = (float) ((float)ci->width / 96.f);
			monitor.physH = (float) ((float)ci->height / 96.f);
		}

		monitor.x = ci->x;
		monitor.y = ci->y;

		float dpi = 96.0f;
		DF_XGetSystemContentDPI(&dpi);

		monitor.scaleX = dpi / 96.0f;
		monitor.scaleY = dpi / 96.0f;

		monitor.pixelRatio = dpi >= 192.0f ? 2.0f : 1.0f;

		XRRModeInfo* mi = DF_XGetMode(ci, res, ci->mode, &monitor.mode);

		if (mi == NULL) {
			break;
		}

		XRRFreeCrtcInfo(ci);

		RROutput rrOutput = res->outputs[i];
		RRCrtc crtc = info->crtc;

		XRRFreeOutputInfo(info);
		info = NULL;

		if (node) {
			node->disconnected = DF_FALSE;
			if (node->rrOutput == primary) {
				df_plat->monitors.primary = node;
			}

			continue;
		} else {
			node = df_monitors_add(&monitor);
			if (node == NULL) break;

			node->rrOutput = rrOutput;
			node->crtc = crtc;

			if (node->rrOutput == primary) {
				df_plat->monitors.primary = node;
			}

			df_monitor_callback(df_plat->root, &node->mon, DF_TRUE);
		}
	}

	XRRFreeScreenResources(res);

	df_monitors_refresh();
}

void DF_FUNC(df_monitor_node_free) (DF_MonitorNode* node) {
	DF_ASSERT(node);
}

DF_Bool DF_FUNC(df_monitor_get_workarea) (DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) {
	DF_ASSERT(monitor != NULL);
	Window root = DefaultRootWindow(df_plat->display);

	i32 areaX = monitor->x;
	i32 areaY = monitor->y;
	i32 areaW = monitor->mode.w;
	i32 areaH  = monitor->mode.h;

    if (df_plat->_NET_WORKAREA && df_plat->_NET_CURRENT_DESKTOP) {
        Atom* extents = NULL;
        Atom* desktop = NULL;

		Atom actualType = 0;
		int actualFormat = 0;
		unsigned long extentCount = 0, bytesAfter = 0;
		XGetWindowProperty(df_plat->display, root, df_plat->_NET_WORKAREA, 0, LONG_MAX, False, XA_CARDINAL, &actualType, &actualFormat, &extentCount, &bytesAfter, (u8**) &extents);

		unsigned long count;
		XGetWindowProperty(df_plat->display, root, df_plat->_NET_CURRENT_DESKTOP, 0, LONG_MAX, False, XA_CARDINAL, &actualType, &actualFormat, &count, &bytesAfter, (u8**) &desktop);

        if (count) {
			if (extentCount >= 4 && *desktop < extentCount / 4) {
                i32 globalX = (i32)extents[*desktop * 4 + 0];
                i32 globalY = (i32)extents[*desktop * 4 + 1];
                i32 globalW = (i32)extents[*desktop * 4 + 2];
                i32 globalH = (i32)extents[*desktop * 4 + 3];

                if (areaX < globalX) {
                    areaW -= globalX - areaX;
                    areaX = globalX;
                }

                if (areaY < globalY) {
                    areaH -= globalY - areaY;
                    areaY = globalY;
                }

                if (areaX + areaW > globalX + globalW)
                    areaW = globalX - areaX + globalW;
                if (areaY + areaH > globalY + globalH)
                    areaH = globalY - areaY + globalH;
            }
        }

        if (extents)
            XFree(extents);
        if (desktop)
            XFree(desktop);
    }

    if (x) *x = areaX;
    if (y) *y = areaY;
    if (width) *width = areaW;
    if (height) *height = areaH;

	return DF_TRUE;
}

size_t DF_FUNC(df_monitor_get_modes_ptr) (DF_Monitor* monitor, DF_MonitorMode** modes) {
	DF_ASSERT(monitor != NULL);
	size_t count = 0;

	XRRScreenResources* res = XRRGetScreenResourcesCurrent(df_plat->display, DefaultRootWindow(df_plat->display));
	if (res == NULL) return 0;

	XRRCrtcInfo* ci = XRRGetCrtcInfo(df_plat->display, res, monitor->node->crtc);
	XRROutputInfo* oi = XRRGetOutputInfo(df_plat->display, res, monitor->node->rrOutput);
	count = (size_t)oi->nmode;

	int i;
	for (i = 0; modes && i < oi->nmode; i++) {
		XRRModeInfo* mi = DF_XGetMode(ci, res, oi->modes[i], &((*modes)[i]));
		DF_UNUSED(mi);
	}

    XRRFreeOutputInfo(oi);
	XRRFreeCrtcInfo(ci);
    XRRFreeScreenResources(res);

	return count;
}

size_t DF_FUNC(df_monitor_get_gamma_ramp_ptr) (DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	DF_UNUSED(monitor); DF_UNUSED(ramp);
	size_t size = (size_t)XRRGetCrtcGammaSize(df_plat->display, monitor->node->crtc);
	XRRCrtcGamma* gamma = XRRGetCrtcGamma(df_plat->display, monitor->node->crtc);

	if (ramp) {
		DF_MEMCPY(ramp->red,   gamma->red,   size * sizeof(unsigned short));
		DF_MEMCPY(ramp->green, gamma->green, size * sizeof(unsigned short));
		DF_MEMCPY(ramp->blue,  gamma->blue,  size * sizeof(unsigned short));
	}

	XRRFreeGamma(gamma);
	return size;
}

DF_Bool DF_FUNC(df_monitor_set_gamma_ramp) (DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	DF_UNUSED(monitor); DF_UNUSED(ramp);

	size_t size = (size_t)XRRGetCrtcGammaSize(df_plat->display, monitor->node->crtc);
	if (size != ramp->count) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_X11, "X11: Gamma ramp size must match current ramp size");
		return DF_FALSE;
	}

	XRRCrtcGamma* gamma = XRRAllocGamma((int)ramp->count);

	memcpy(gamma->red,   ramp->red,   ramp->count * sizeof(unsigned short));
	memcpy(gamma->green, ramp->green, ramp->count * sizeof(unsigned short));
	memcpy(gamma->blue,  ramp->blue,  ramp->count * sizeof(unsigned short));

	XRRSetCrtcGamma(df_plat->display, monitor->node->crtc, gamma);
	XRRFreeGamma(gamma);

	return DF_TRUE;
}

DF_Bool DF_FUNC(df_monitor_set_mode)(DF_Monitor* mon, DF_MonitorMode* mode) {
	DF_ASSERT(mon != NULL);
	DF_Bool out = DF_FALSE;

	XRRScreenResources* res = XRRGetScreenResourcesCurrent(df_plat->display, DefaultRootWindow(df_plat->display));
	XRRCrtcInfo* ci = XRRGetCrtcInfo(df_plat->display, res, mon->node->crtc);

	if (XRRSetCrtcConfig(df_plat->display, res, mon->node->crtc, CurrentTime, ci->x, ci->y, (RRMode)mode->src, ci->rotation, ci->outputs, ci->noutput) == 0) {
		out = DF_TRUE;
		mon->mode = *mode;
	}

	XRRFreeCrtcInfo(ci);
    XRRFreeScreenResources(res);
	return out;
}

DF_Bool DF_FUNC(df_monitor_request_mode)(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) {
	DF_ASSERT(mon != NULL);
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");

	DF_Bool output = DF_FALSE;

	XRRScreenResources* res = XRRGetScreenResourcesCurrent(df_plat->display, DefaultRootWindow(df_plat->display));
	if (res == NULL) return DF_FALSE;

	XRRCrtcInfo* ci = XRRGetCrtcInfo(df_plat->display, res, mon->node->crtc);
	XRROutputInfo* oi = XRRGetOutputInfo(df_plat->display, res, mon->node->rrOutput);

	RRMode native = None;

    int i;
    for (i = 0; i < oi->nmode; i++) {
		DF_MonitorMode foundMode;
		XRRModeInfo* mi = DF_XGetMode(ci, res, oi->modes[i], &foundMode);
		if (mi == NULL) {
			continue;
		}

		if (df_monitor_mode_compare(mode, &foundMode, request)) {
			native = mi->id;
			output = DF_TRUE;
			mon->mode = foundMode;
			break;
		}
	}

	if (native) {
		XRRSetCrtcConfig(df_plat->display, res, mon->node->crtc, CurrentTime, ci->x, ci->y, native, ci->rotation, ci->outputs, ci->noutput);
	}

    XRRFreeOutputInfo(oi);
	XRRFreeCrtcInfo(ci);
    XRRFreeScreenResources(res);
	return output;
}

DF_Monitor* DF_FUNC(df_window_get_monitor) (DF_Window* win) {
    DF_ASSERT(win != NULL);

	XWindowAttributes attrs;
    if (!XGetWindowAttributes(df_plat->display, win->src.window, &attrs)) {
		return NULL;
	}

	for (DF_MonitorNode* node = df_plat->monitors.list.head; node; node = node->next) {
		if ((attrs.x < node->mon.x + node->mon.mode.w) && (attrs.x + attrs.width > node->mon.x) && (attrs.y < node->mon.y + node->mon.mode.h) && (attrs.y + attrs.height > node->mon.y))
			return &node->mon;
	}


	return &df_plat->monitors.list.head->mon;
}

#ifdef DF_OPENGL
DF_Bool DF_FUNC(df_create_context_ptr_open_gl) (DF_GlContext* context, DF_GlHints* hints) {
	DF_ASSERT(df_plat); DF_ASSERT(context); DF_ASSERT(hints);

	/* for checking extensions later */
	const char sRGBARBstr[] = "GLX_ARB_framebuffer_sRGB";
	const char sRGBEXTstr[] = "GLX_EXT_framebuffer_sRGB";
	const char noErorrStr[]  = "GLX_ARB_create_context_no_error";
	const char flushStr[] = "GLX_ARB_context_flush_control";
	const char robustStr[]	= "GLX_ARB_create_context_robustness";

	/*  This is required so that way the user can create their own OpenGL context after df_window_create is used */
	DF_Bool transparent = (hints->depth == 32);

	/* start by creating a GLX config / X11 Viusal */
	XVisualInfo visual;
	GLXFBConfig bestFbc;

	i32 visual_attribs[40];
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
	i32 fbcount;
	GLXFBConfig* fbc = DF_GL_X_CHOOSE_FB_CONFIG(df_plat->display, DefaultScreen(df_plat->display), visual_attribs, &fbcount);
	if (fbc == NULL) return DF_FALSE;

	i32 best_fbc = -1;
	i32 best_depth = 0;
	i32 best_samples = 0;

	if (fbcount == 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to find any valid GLX visual configs.");
		return 0;
	}

	/* search through all found configs to find the best match */
	i32 i;
	for (i = 0; i < fbcount; i++) {
		XVisualInfo* vi = DF_GL_X_GET_VISUAL_FROM_FB_CONFIG(df_plat->display, fbc[i]);
		if (vi == NULL)
			continue;

		i32 samp_buf, samples;
		DF_GL_X_GET_FB_CONFIG_ATTRIB(df_plat->display, fbc[i], GLX_SAMPLE_BUFFERS, &samp_buf);
		DF_GL_X_GET_FB_CONFIG_ATTRIB(df_plat->display, fbc[i], GLX_SAMPLES, &samples);

		if (best_fbc == -1) best_fbc = i;
		if ((!(transparent) || vi->depth == 32)  && best_depth == 0) {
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
		return 0;
	}

	/* we found a config */
	bestFbc = fbc[best_fbc];
	context->config = bestFbc;

	if (best_samples < hints->samples)
		df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_OPEN_GL, "Failed to load a matching sample count.");

	XFree(fbc);

	/* create the actual OpenGL context  */
	i32 context_attribs[40];
	df_attrib_stack_init(&stack, context_attribs, 40);

	i32 mask = 0;
	i32 flags = 0;

	switch (hints->profile) {
		case DF_GL_ES: mask |= GLX_CONTEXT_ES_PROFILE_BIT_EXT; break;
		case DF_GL_COMPATIBILITY: mask |= GLX_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB; break;
		case DF_GL_CORE: mask |= GLX_CONTEXT_CORE_PROFILE_BIT_ARB; break;
		default: mask |= GLX_CONTEXT_CORE_PROFILE_BIT_ARB; break;
	}

	df_attrib_stack_push_attribs(&stack, GLX_CONTEXT_PROFILE_MASK_ARB, mask);

	if (hints->profile == DF_GL_FORWARD_COMPATIBILITY) flags |= GLX_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;
	if (hints->debug) flags |= GLX_CONTEXT_DEBUG_BIT_ARB;
	if (hints->robustness && df_extension_supported_platform_open_gl(robustStr, sizeof(robustStr))) flags |= GLX_CONTEXT_ROBUST_ACCESS_BIT_ARB;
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
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to load proc address 'glXCreateContextAttribsARB', loading a generic OpenGL context.");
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
	return DF_TRUE;
}

void DF_FUNC(df_delete_context_ptr_open_gl) (DF_GlContext* ctx) {
	DF_GL_X_DESTROY_CONTEXT(df_plat->display, ctx->ctx);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

DF_Bool DF_FUNC(df_window_set_context_open_gl) (DF_Window* win, DF_GlContext* context) {
	DF_ASSERT(win);

	if (context == NULL && win->src.ctx.native != NULL) {
		#ifndef DF_NO_GLXWINDOW
		if (win->src.ctx.native->window != win->src.window) {
			DF_GL_X_DESTROY_WINDOW(df_plat->display, win->src.ctx.native->window);
		}
		#endif

		win->src.ctx.native = NULL;
		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
		return DF_TRUE;
	}

	/* basic DF int */
	win->src.ctx.native = context;
	win->src.gfxType = df_gfx_native_open_gl;

	/*  This is required so that way the user can create their own OpenGL context after df_window_create is used */
	DF_Bool showWindow = DF_FALSE;

	char* name = NULL;
	if (win->src.window) {
		showWindow = (df_window_is_minimized(win) == DF_FALSE);
		name = DF_XGetWindowName(win->src.window);
		df_window_close_platform(win);
	}

	XVisualInfo* vi = DF_GL_X_GET_VISUAL_FROM_FB_CONFIG(df_plat->display, (GLXFBConfig)context->config);

	/* use the visual to create a new window */
	if (DF_XCreateWindow(*vi, name ? name : "", win->internal.flags, win) == DF_FALSE) return DF_FALSE;
	if (name != NULL) XFree(name);

	if (showWindow) {
		df_window_show(win);
	}

	#ifndef DF_NO_GLXWINDOW
		win->src.ctx.native->window = DF_GL_X_CREATE_WINDOW(df_plat->display, (GLXFBConfig)context->config, win->src.window, NULL);
	#else
		win->src.ctx.native->window = win->src.window;
	#endif

	DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext)win->src.ctx.native->ctx);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");

	df_window_swap_interval_open_gl(win, 0);

	return DF_TRUE;
}

DF_Bool DF_FUNC(df_extension_supported_platform_open_gl)(const char * extension, size_t len) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	const char* extensions = DF_GL_X_QUERY_EXTENSIONS_STRING(df_plat->display, XDefaultScreen(df_plat->display));
	return (extensions != NULL) && df_extension_supported_str(extensions, extension, len);
}

void* DF_FUNC(df_window_get_surface_open_gl) (DF_Window* win) { return win->src.ctx.native == NULL ? NULL : (void*)win->src.ctx.native->window; }

df_proc DF_FUNC(df_get_proc_address_open_gl)(const char* procname) { return df_plat->glGetProcAddress((const char*) procname); }

void DF_FUNC(df_window_make_current_context_open_gl) (DF_Window* win) { if (win) DF_ASSERT(win->src.ctx.native);
	if (win == NULL)
		DF_GL_X_MAKE_CURRENT(NULL, (Drawable)NULL, (GLXContext) NULL);
	else
		DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext) win->src.ctx.native->ctx);
	return;
}
void* DF_FUNC(df_get_current_context_open_gl) (void) { return DF_GL_X_GET_CURRENT_CONTEXT(); }
void* DF_FUNC(df_get_current_surface_open_gl) (void) { return DF_GL_X_GET_CURRENT_DRAWABLE(); }
void DF_FUNC(df_window_swap_buffers_open_gl) (DF_Window* win) { DF_ASSERT(win->src.ctx.native); DF_GL_X_SWAP_BUFFERS(df_plat->display, win->src.ctx.native->window); }

void DF_FUNC(df_window_swap_interval_open_gl) (DF_Window* win, i32 swapInterval) {
	DF_ASSERT(win != NULL);
	if (DF_GL_X_SWAP_INTERVAL_EXT) {
		DF_GL_X_SWAP_INTERVAL_EXT(df_plat->display, win->src.ctx.native->window, swapInterval);
	} else if (df_glx_mesa_swap_control || df_glx_sgi_swap_control) {
		void* ctx = df_get_current_context_open_gl();
		void* surf = df_get_current_surface_open_gl();
		if (ctx != win->src.ctx.native->ctx || (Drawable)surf != win->src.ctx.native->window)
			DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)win->src.ctx.native->window, (GLXContext) win->src.ctx.native->ctx);

		if (df_glx_mesa_swap_control)
			df_glx_mesa_swap_control(swapInterval);
		else if (df_glx_sgi_swap_control) {
			if (swapInterval > 0) {
				df_glx_sgi_swap_control(swapInterval);
			} else {
				df_debug_callback(DF_DEBUG_WARNING, DF_ERR_OPEN_GL_CONTEXT,  "Failed to disable swap interval, not supported with GLX_SGI_swap_control");
			}
		}

		if (ctx != win->src.ctx.native->ctx || (Drawable)surf != win->src.ctx.native->window)
			DF_GL_X_MAKE_CURRENT(df_plat->display, (Drawable)surf, (GLXContext)ctx);
	} else {
		df_debug_callback(DF_DEBUG_WARNING, DF_ERR_OPEN_GL_CONTEXT,  "Failed to load swap interval function");
	}
}
#endif /* DF_OPENGL */

i32 DF_INIT_PLATFORM_X11(const char* className, DF_InitFlags flags) {
	df_plat->className = className;
	DF_UNUSED(flags);

    #ifdef DF_USE_XDL
		XDL_init();
	#endif

    XInitThreads(); /*!< init X11 threading */
    df_plat->display = XOpenDisplay(0);

#ifdef df_x11_debug
	XSynchronize(df_plat->display, True);
#endif

	if (df_plat->display == NULL) return -1;

	#define df_load_atom(name)  df_plat->name = XInternAtom(df_plat->display, #name, False)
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
	df_load_atom(XdndTypeList);
	df_load_atom(XdndSelection);
	df_load_atom(XdndAware);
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
	df_plat->XtextUriList = XInternAtom(df_plat->display, "text/uri-list", False);
	df_plat->XtextPlain = XInternAtom(df_plat->display, "text/plain", False);
	#undef df_load_atom

	df_plat->context = XUniqueContext();
	if (df_plat->context == 0) return -1;

	XSetWindowAttributes wa;
    DF_MEMZERO(&wa, sizeof(wa));
    wa.event_mask = PropertyChangeMask;
    df_plat->helperWindow = XCreateWindow(df_plat->display, XDefaultRootWindow(df_plat->display), 0, 0, 1, 1, 0, 0,
                                        InputOnly, DefaultVisual(df_plat->display, DefaultScreen(df_plat->display)), CWEventMask, &wa);

	if (df_plat->helperWindow == 0) return -1;

	#if !defined(DF_NO_X11_CURSOR) && !defined(DF_NO_X11_CURSOR_PRELOAD)
	#if defined(__CYGWIN__)
				df_load_library(X11Cursorhandle, "libXcursor-1.so");
	#elif defined(__OpenBSD__) || defined(__NetBSD__)
				df_load_library(X11Cursorhandle, "libXcursor.so");
	#else
				df_load_library(X11Cursorhandle, "libXcursor.so.1");
	#endif
		df_proc_def(X11Cursorhandle, XcursorImageCreate);
		df_proc_def(X11Cursorhandle, XcursorImageDestroy);
		df_proc_def(X11Cursorhandle, XcursorImageLoadCursor);
	#endif

	#if !defined(DF_NO_X11_XI_PRELOAD)
	#if defined(__CYGWIN__)
			df_load_library(X11Xihandle, "libXi-6.so");
	#elif defined(__OpenBSD__) || defined(__NetBSD__)
			df_load_library(X11Xihandle, "libXi.so");
	#else
			df_load_library(X11Xihandle, "libXi.so.6");
	#endif
			df_proc_def(X11Xihandle, XISelectEvents);
	#endif

	#if !defined(DF_NO_X11_EXT_PRELOAD)
	#if defined(__CYGWIN__)
			df_load_library(X11XEXThandle, "libXext-6.so");
	#elif defined(__OpenBSD__) || defined(__NetBSD__)
	        df_load_library(X11XEXThandle, "libXext.so");
	#else
			df_load_library(X11XEXThandle, "libXext.so.6");
	#endif
			df_proc_def(X11XEXThandle, XSyncCreateCounter);
			df_proc_def(X11XEXThandle, XSyncIntToValue);
			df_proc_def(X11XEXThandle, XSyncSetCounter);
    	    df_proc_def(X11XEXThandle, XShapeCombineRegion);
	        df_proc_def(X11XEXThandle, XShapeCombineMask);
    #endif

    u8 df_blk[] = { 0, 0, 0, 0 };
	df_plat->hiddenMouse = df_create_mouse(df_blk, 1, 1, DF_FORMAT_RGBA8);

	df_plat->unixClipboard = NULL;

    XkbComponentNamesRec rec;
    XkbDescPtr desc = XkbGetMap(df_plat->display, 0, XkbUseCoreKbd);
    XkbDescPtr evdesc;
    XSetErrorHandler(DF_XErrorHandler);
	XSync(df_plat->display, False);

	u8 old[256];

    XkbGetNames(df_plat->display, XkbKeyNamesMask, desc);

    DF_MEMZERO(&rec, sizeof(rec));
    char evdev[] = "evdev";
    rec.keycodes = evdev;
    evdesc = XkbGetKeyboardByName(df_plat->display, XkbUseCoreKbd, &rec, XkbGBN_KeyNamesMask, XkbGBN_KeyNamesMask, False);
    /* memo: DF_KEY_CODES[x11 keycode] = rgfw keycode */
    if(evdesc != NULL && desc != NULL) {
        int i, j;
        for(i = 0; i < (int)sizeof(old); i++){
    	    old[i] = df_plat->keycodes[i];
    	    df_plat->keycodes[i] = 0;
        }
        for(i = evdesc->min_key_code; i <= evdesc->max_key_code; i++){
    	    for(j = desc->min_key_code; j <= desc->max_key_code; j++){
                if(DF_STRNCMP(evdesc->names->keys[i].name, desc->names->keys[j].name, XkbKeyNameLength) == 0){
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

	i32 errorBase;
	if (XRRQueryExtension(df_plat->display, &df_plat->xrandrEventBase, &errorBase)) {
        XRRSelectInput(df_plat->display, RootWindow(df_plat->display, DefaultScreen(df_plat->display)), RROutputChangeNotifyMask);
	}

	return 0;
}

void df_deinit_platform_x11(void) {
	if (df_plat->display != NULL) {
		/* to save the clipboard on the x server after the window is closed */
		if (XGetSelectionOwner(df_plat->display, df_plat->CLIPBOARD) == df_plat->helperWindow) {
			XConvertSelection(df_plat->display, df_plat->CLIPBOARD_MANAGER, df_plat->SAVE_TARGETS, None, df_plat->helperWindow, CurrentTime);
			while (DF_XHandleClipboardSelectionHelper());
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

	if (df_plat->hiddenMouse) {
		df_free_mouse(df_plat->hiddenMouse);
		df_plat->hiddenMouse = NULL;
	}

	if (df_plat->helperWindow)
		XDestroyWindow(df_plat->display, (Drawable) df_plat->helperWindow); /*!< close the window */

	if (df_plat->display)
	    XCloseDisplay(df_plat->display); /*!< kill connection to the x server */
	df_plat->display = NULL;

    #if !defined(DF_NO_X11_CURSOR_PRELOAD) && !defined(DF_NO_X11_CURSOR)
        df_free_library(X11Cursorhandle);
    #endif
    #if !defined(DF_NO_X11_XI_PRELOAD)
        df_free_library(X11Xihandle);
    #endif

    #ifdef DF_USE_XDL
        XDL_close();
    #endif

    #if !defined(DF_NO_X11_EXT_PRELOAD)
        df_free_library(X11XEXThandle);
    #endif
}

void DF_FUNC(df_window_close_platform)(DF_Window* win) {
    if (win->src.ic) {
        XDestroyIC(win->src.ic);
        win->src.ic = NULL;
    }

	XFreeGC(df_plat->display, win->src.gc);
	XDeleteContext(df_plat->display, win->src.window, df_plat->context);
	XDestroyWindow(df_plat->display, (Drawable) win->src.window); /*!< close the window */
	return;
}

#ifdef DF_WEBGPU
WGPUSurface DF_FUNC(df_window_create_surface_web_gpu) (DF_Window* window, WGPUInstance instance) {
	WGPUSurfaceDescriptor surfaceDesc = {0};
	WGPUSurfaceSourceXlibWindow fromXlib = {0};
	fromXlib.chain.sType = WGPUSType_SurfaceSourceXlibWindow;
	fromXlib.display = df_plat->display;
	fromXlib.window = window->src.window;

	surfaceDesc.nextInChain = (WGPUChainedStruct*)&fromXlib.chain;
	return wgpuInstanceCreateSurface(instance, &surfaceDesc);
}
#endif

#endif
/*
	End of *nix
*/

/*

	Start of Wayland defines
*/

#ifdef DF_WAYLAND
#ifdef DF_X11
#undef DF_FUNC /* remove previous define */
#define DF_FUNC(func) func##_Wayland
#else
#define DF_FUNC(func) func
#endif

#include <errno.h>
#include <unistd.h>
#include <sys/mman.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <dirent.h>
#include <linux/kd.h>
#include <wayland-cursor.h>
#include <fcntl.h>

#ifndef DF_X11
DF_Bool df_using_wayland(void) { return DF_TRUE; }
#endif

struct wl_display* df_get_display_wayland(void) { return df_plat->wl_display; }
struct wl_surface* df_window_get_window_wayland(DF_Window* win) { return win->src.surface; }

/* wayland global garbage (wayland bad, X11 is fine (ish) (not really)) */
#include "xdg-shell.h"
#include "xdg-toplevel-icon-v1.h"
#include "xdg-decoration-unstable-v1.h"
#include "relative-pointer-unstable-v1.h"
#include "pointer-constraints-unstable-v1.h"
#include "xdg-output-unstable-v1.h"
#include "pointer-warp-v1.h"

void df_toggle_wayland_maximized(DF_Window* win, DF_Bool maximized);

static void df_wl_libdecor_configure(struct df_libdecor_frame* frame,
		struct df_libdecor_configuration* configuration, void* user_data) {
	DF_Window* win = (DF_Window*)user_data;
	if (win == NULL || frame == NULL || configuration == NULL) return;

	i32 width = 0, height = 0;
	if (df_plat->libdecor_configuration_get_content_size(configuration, frame, &width, &height) == false ||
		width <= 0 || height <= 0) {
		width = win->w;
		height = win->h;
	}

	enum df_libdecor_window_state window_state = 0;
	if (df_plat->libdecor_configuration_get_window_state(configuration, &window_state) == true) {
		win->src.pending_activated = (window_state & df_libdecor_window_state_active) != 0;
		win->src.pending_maximized = (window_state & df_libdecor_window_state_maximized) != 0;
	}

	struct df_libdecor_state* state = df_plat->libdecor_state_new(width, height);
	if (state != NULL) {
		df_plat->libdecor_frame_commit(frame, state, configuration);
		df_plat->libdecor_state_free(state);
	}


	win->src.activated = win->src.pending_activated;
	win->src.maximized = win->src.pending_maximized;
	win->src.configured = DF_TRUE;

	if (win->w != width || win->h != height) {
		win->w = win->src.w = width;
		win->h = win->src.h = height;

		DF_WINDOW_RESIZED_CALLBACK(win, width, height);
	}
}

static void df_wl_libdecor_close(struct df_libdecor_frame* frame, void* user_data) {
	DF_UNUSED(frame);

	DF_Window* win = (DF_Window*)user_data;
	if (win == NULL) return;

	if (!win->internal.shouldClose) {
		DF_WINDOW_CLOSE_CALLBACK(win);
	}
}

static void df_wl_libdecor_commit(struct df_libdecor_frame* frame, void* user_data) {
	DF_UNUSED(frame);

	DF_Window* win = (DF_Window*)user_data;
	if (win == NULL || win->src.surface == NULL) return;
	wl_surface_commit(win->src.surface);
}

static void df_wl_libdecor_dismiss_popup(struct df_libdecor_frame* frame,
		const char* seat_name, void* user_data) {
	DF_UNUSED(frame); DF_UNUSED(seat_name); DF_UNUSED(user_data);
}

static struct df_libdecor_frame_interface df_wl_libdecor_frame_interface = {
	.configure = df_wl_libdecor_configure,
	.close = df_wl_libdecor_close,
	.commit = df_wl_libdecor_commit,
	.dismiss_popup = df_wl_libdecor_dismiss_popup,
};

static void df_wl_set_opaque(DF_Window* win) {
	struct wl_region* wl_region = wl_compositor_create_region(df_plat->compositor);

	if (!wl_region) return; /* return if no region was created */

	wl_region_add(wl_region, 0, 0, win->w, win->h);
	wl_surface_set_opaque_region(win->src.surface, wl_region);
	wl_region_destroy(wl_region);

}

static void df_wl_xdg_wm_base_ping_handler(void* data, struct xdg_wm_base* wm_base,
		u32 serial) {
	DF_UNUSED(data);
    xdg_wm_base_pong(wm_base, serial);
}
static void df_wl_xdg_surface_configure_handler(void* data, struct xdg_surface* xdg_surface,
		u32 serial) {

    xdg_surface_ack_configure(xdg_surface, serial);

    DF_Window* win = (DF_Window*)data;

    if (win == NULL) {
		win = df_plat->kbOwner;
		if (win == NULL)
			return;
	}

	/* useful for libdecor */
	if (win->src.activated != win->src.pending_activated) {
		win->src.activated = win->src.pending_activated;
	}

	if (win->src.maximized != win->src.pending_maximized) {
		df_toggle_wayland_maximized(win, win->src.pending_maximized);

		df_window_check_mode(win);
	}


	if (win->src.resizing) {

		DF_WINDOW_RESIZED_CALLBACK(win, win->w, win->h);
		df_window_resize(win, win->w, win->h);
		if (!(win->internal.flags & DF_WINDOW_TRANSPARENT)) {
			df_wl_set_opaque(win);
		}
	}

	win->src.configured = DF_TRUE;
}

static void df_wl_xdg_toplevel_configure_handler(void* data, struct xdg_toplevel* toplevel,
		i32 width, i32 height, struct wl_array* states) {

    DF_UNUSED(toplevel);
    DF_Window* win = (DF_Window*)data;


    win->src.pending_activated = DF_FALSE;
    win->src.pending_maximized = DF_FALSE;
    win->src.resizing = DF_FALSE;


	enum xdg_toplevel_state* state;
	wl_array_for_each(state, states) {
		switch (*state) {
			case XDG_TOPLEVEL_STATE_ACTIVATED:
				 win->src.pending_activated = DF_TRUE;
				break;
			case XDG_TOPLEVEL_STATE_MAXIMIZED:
				win->src.pending_maximized = DF_TRUE;
				break;
			default:
				break;
		}

	}
	/* if width and height are not zero and are not the same as the window */
    /* the window is resizing so update the values */
	if ((width && height) && (win->w != width ||  win->h != height)) {
		win->src.resizing = DF_TRUE;
		win->src.w = win->w = width;
		win->src.h = win->h = height;
	}
}

static void df_wl_xdg_toplevel_close_handler(void* data, struct xdg_toplevel *toplevel) {
	DF_UNUSED(toplevel);
	DF_Window* win = (DF_Window*)data;

	if (!win->internal.shouldClose) {
		DF_WINDOW_CLOSE_CALLBACK(win);
	}
}

static void df_wl_xdg_decoration_configure_handler(void* data,
		struct zxdg_toplevel_decoration_v1* zxdg_toplevel_decoration_v1, u32 mode) {
	DF_Window* win = (DF_Window*)data; DF_UNUSED(zxdg_toplevel_decoration_v1);

	/* this is expected to run once */
    /* set the decoration mode set by earlier request */
	if (mode != win->src.decoration_mode) {
		win->src.decoration_mode = mode;
	}
}

static void df_wl_shm_format_handler(void* data, struct wl_shm *shm, u32 format) {
	DF_UNUSED(data); DF_UNUSED(shm); DF_UNUSED(format);
}

static void df_wl_relative_pointer_motion(void *data, struct zwp_relative_pointer_v1 *zwp_relative_pointer_v1,
	u32 time_hi, u32 time_lo, wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t dx_unaccel, wl_fixed_t dy_unaccel) {

	DF_UNUSED(zwp_relative_pointer_v1); DF_UNUSED(time_hi); DF_UNUSED(time_lo);
	DF_UNUSED(dx_unaccel); DF_UNUSED(dy_unaccel);

	DF_Info* plat = (DF_Info*)data;

	if (plat->mouseOwner == NULL) return;
	DF_Window* win = plat->mouseOwner;

	float vecX =  (float)wl_fixed_to_double(dx);
	float vecY = (float)wl_fixed_to_double(dy);
	df_raw_motion_callback(win, vecX, vecY);
}

static void df_wl_pointer_locked(void *data, struct zwp_locked_pointer_v1 *zwp_locked_pointer_v1) {
	DF_UNUSED(zwp_locked_pointer_v1);
	DF_Info* plat = (DF_Info*)data;
	wl_pointer_set_cursor(plat->wl_pointer, plat->mouse_enter_serial, NULL, 0, 0); /* draw no cursor */
}

static void df_wl_pointer_enter(void* data, struct wl_pointer* pointer, u32 serial,
		struct wl_surface *surface, wl_fixed_t surface_x, wl_fixed_t surface_y) {
	DF_Info* plat = (DF_Info*)data;
	DF_Window* win = (DF_Window*)wl_surface_get_user_data(surface);
	/* libdecor's decoration surfaces carry libdecor's own user data, a
	   destroyed surface carries none, so the window has to match the surface */
	if (win == NULL || win->src.surface != surface) return;

	/* save when the pointer is locked or using default cursor */
	plat->mouse_enter_serial = serial;
	win->internal.mouseInside = DF_TRUE;
	plat->windowState.mouseEnter = DF_TRUE;

	plat->mouseOwner = win;

	/* set the cursor */
	if (win->src.using_custom_cursor) {
		wl_pointer_set_cursor(pointer, serial, win->src.custom_cursor_surface, 0, 0);
	}
	else {
		df_window_set_mouse_default(win);
	}

	i32 x = (i32)wl_fixed_to_double(surface_x);
	i32 y = (i32)wl_fixed_to_double(surface_y);
	DF_MOUSE_ICON_NOTIFY_CALLBACK(win, x, y, DF_TRUE);
}

static void df_wl_pointer_leave(void* data, struct wl_pointer *pointer, u32 serial, struct wl_surface *surface) {
	DF_UNUSED(pointer); DF_UNUSED(serial);
	/* the surface may already be destroyed, a window closed while the pointer
	   was over it, and wayland-client passes a null surface in that case */
	DF_Window* win = (surface != NULL) ? (DF_Window*)wl_surface_get_user_data(surface) : NULL;
	DF_Info* plat = (DF_Info*)data;
	if (win == NULL || win->src.surface != surface) return;

	if (plat->mouseOwner == win)
		plat->mouseOwner = NULL;

	DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, DF_FALSE);
}

static void df_wl_pointer_motion(void* data, struct wl_pointer *pointer, u32 time, wl_fixed_t x, wl_fixed_t y) {
	DF_UNUSED(pointer); DF_UNUSED(time);
	DF_Info* plat = (DF_Info*)data;
	if (plat->mouseOwner == NULL) return;
	DF_Window* win = plat->mouseOwner;

	i32 convertedX = (i32)wl_fixed_to_double(x);
	i32 convertedY = (i32)wl_fixed_to_double(y);

	DF_MOUSE_ICON_MOTION_CALLBACK(win, convertedX, convertedY);
}

static void df_wl_pointer_button(void* data, struct wl_pointer *pointer, u32 serial, u32 time, u32 button, u32 state) {
	DF_UNUSED(pointer); DF_UNUSED(time); DF_UNUSED(serial);
	DF_Info* plat = (DF_Info*)data;

	if (plat->mouseOwner == NULL) return;
	DF_Window* win = plat->mouseOwner;

	u32 b = (button - 0x110);

	/* flip right and middle button codes */
	if (b == 1) b = 2;
	else if (b == 2) b = 1;

	DF_MOUSE_ICON_BUTTON_CALLBACK(win, (u8)b, DF_BOOL(state));
}

static void df_wl_pointer_axis(void* data, struct wl_pointer *pointer, u32 time, u32 axis, wl_fixed_t value) {
	DF_UNUSED(pointer); DF_UNUSED(time);  DF_UNUSED(axis);

	DF_Info* plat = (DF_Info*)data;
	if (plat->mouseOwner == NULL) return;
	DF_Window* win = plat->mouseOwner;

	float scrollX = 0.0;
	float scrollY = 0.0;

	if (!(win->internal.enabledEvents  & (DF_BIT(DF_EVENT_MOUSE_SCROLL)))) return;

	if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
		scrollX = (float)(-wl_fixed_to_double(value) / 10.0);
	else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
		scrollY = (float)(-wl_fixed_to_double(value) / 10.0);

	DF_MOUSE_ICON_SCROLL_CALLBACK(win, scrollX, scrollY);
}


static void df_do_nothing(void) { }

static void df_wl_keyboard_keymap(void* data, struct wl_keyboard *keyboard, u32 format, i32 fd, u32 size) {
	DF_UNUSED(keyboard); DF_UNUSED(format);
	DF_Info* plat = (DF_Info*)data;

	char *keymap_string = mmap (NULL, size, PROT_READ, MAP_SHARED, fd, 0);
	xkb_keymap_unref(plat->keymap);
	plat->keymap = xkb_keymap_new_from_string(plat->xkb_context, keymap_string, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);

	munmap(keymap_string, size);
	close(fd);
	xkb_state_unref(plat->xkb_state);
	plat->xkb_state = xkb_state_new(plat->keymap);

	const char* locale = getenv("LC_ALL");
	if (!locale)
		locale = getenv("LC_CTYPE");
	if (!locale)
		locale = getenv("LANG");
	if (!locale)
		locale = "C";

	struct xkb_compose_table* composeTable = xkb_compose_table_new_from_locale(plat->xkb_context, locale, XKB_COMPOSE_COMPILE_NO_FLAGS);
	if (composeTable) {
		plat->composeState = xkb_compose_state_new(composeTable, XKB_COMPOSE_STATE_NO_FLAGS);
		xkb_compose_table_unref(composeTable);
	}
}

static void df_wl_keyboard_enter(void* data, struct wl_keyboard *keyboard, u32 serial, struct wl_surface *surface, struct wl_array *keys) {
	DF_UNUSED(keyboard); DF_UNUSED(keys);

	DF_Info* plat = (DF_Info*)data;
	DF_Window* win = (DF_Window*)wl_surface_get_user_data(surface);
	if (win == NULL || win->src.surface != surface) return;

	plat->kbOwner = win;

	// this is to prevent race conditions
	if (plat->data_device != NULL && win->src.data_source != NULL) {
		wl_data_device_set_selection(plat->data_device, win->src.data_source, serial);
	}
	/* is set when df_window_minimize is called; if the minimize button is */
	/* pressed this flag is not set since there is no event to listen for */
	if (win->src.minimized == DF_TRUE) win->src.minimized = DF_FALSE;

	DF_WINDOW_FOCUS_CALLBACK(win, DF_TRUE);
}

static void df_wl_keyboard_leave(void* data, struct wl_keyboard *keyboard, u32 serial, struct wl_surface *surface) {
	DF_UNUSED(keyboard); DF_UNUSED(serial);

	DF_Info* plat = (DF_Info*)data;
	DF_Window* win = (surface != NULL) ? (DF_Window*)wl_surface_get_user_data(surface) : NULL;
	if (win == NULL || win->src.surface != surface) return;

	if (plat->kbOwner == win)
		plat->kbOwner = NULL;

	DF_WINDOW_FOCUS_CALLBACK(win, DF_FALSE);
}

static xkb_keysym_t df_wl_compose_symbol(DF_Info* plat, xkb_keysym_t sym) {
    if (sym == XKB_KEY_NoSymbol || !plat->composeState)
        return sym;
    if (xkb_compose_state_feed(plat->composeState, sym) != XKB_COMPOSE_FEED_ACCEPTED)
        return sym;
    switch (xkb_compose_state_get_status(plat->composeState)) {
        case XKB_COMPOSE_COMPOSED:
            return xkb_compose_state_get_one_sym(plat->composeState);
        case XKB_COMPOSE_COMPOSING:
        case XKB_COMPOSE_CANCELLED:
            return XKB_KEY_NoSymbol;
        case XKB_COMPOSE_NOTHING:
        default:
            return sym;
    }
}

static void df_wl_send_key_event(u32 key) {
	const xkb_keysym_t* keysyms;
	if (xkb_state_key_get_syms(df_plat->xkb_state, key + 8, &keysyms) == 1) {
		xkb_keysym_t keysym = df_wl_compose_symbol(df_plat, keysyms[0]);
		u32 codepoint = xkb_keysym_to_utf32(keysym);
		if (codepoint != 0) {
			DF_KEY_CHAR_CALLBACK(df_plat->kbOwner, codepoint);
		}
	}
}

static void df_wl_keyboard_key(void* data, struct wl_keyboard *keyboard, u32 serial, u32 time, u32 key, u32 state) {
	DF_UNUSED(keyboard); DF_UNUSED(serial);

	DF_Info* plat = (DF_Info*)data;
	if (plat->kbOwner == NULL) return;

	DF_Window *DF_KEY__WIN = plat->kbOwner;
	DF_Key df_key = df_key_from_native(key + 8);

	DF_KEY_UPDATE_KEY_MODS(DF_KEY__WIN, DF_BOOL(xkb_keymap_mod_get_index(plat->keymap, "Lock")), DF_BOOL(xkb_keymap_mod_get_index(plat->keymap, "Mod2")), DF_BOOL(xkb_keymap_mod_get_index(plat->keymap, "ScrollLock")));
	DF_KEY_CALLBACK(DF_KEY__WIN, (u8)df_key, DF_KEY__WIN->internal.mod, df_is_key_down((u8)df_key) && DF_BOOL(state), DF_BOOL(state));

	/* [comment by Kala Telo (@kala-telo) and edited by Riley Mabb (@ColleagueRiley)]
		we send the event at the moment we receive it, and
		repeated key presses will be handled by df_poll_events
		if the compositor doesn't support proxy (seat?) version
		of at least 4, it won't initialize wl_repeat_info_rate,
		and by spec, rate of 0 means disabled, thus repeating
		keys are disabled by being zero-initialized
	*/
	plat->last_key = state ? key : 0;
	plat->last_key_time = time + (u32)df_plat->wl_repeat_info_delay;
	if (state) {
		df_wl_send_key_event(df_plat->last_key);
	}
}

static void df_wl_keyboard_modifiers(void* data, struct wl_keyboard *keyboard, u32 serial, u32 mods_depressed, u32 mods_latched, u32 mods_locked, u32 group) {
	DF_UNUSED(keyboard); DF_UNUSED(serial); DF_UNUSED(time);
	DF_Info* plat = (DF_Info*)data;
	xkb_state_update_mask(plat->xkb_state, mods_depressed, mods_latched, mods_locked, 0, 0, group);
}

static void df_wl_keyboard_repeat_info(void* data, struct wl_keyboard *keyboard, i32 rate, i32 delay) {
	DF_UNUSED(data);
	DF_UNUSED(keyboard);
	df_plat->wl_repeat_info_rate = rate;
	df_plat->wl_repeat_info_delay = delay;
}

static void df_wl_seat_capabilities(void* data, struct wl_seat *seat, u32 capabilities) {
	DF_Info* plat = (DF_Info*)data;

    static struct wl_pointer_listener pointer_listener;
	DF_MEMZERO(&pointer_listener, sizeof(pointer_listener));
	pointer_listener.enter = &df_wl_pointer_enter;
	pointer_listener.leave = &df_wl_pointer_leave;
	pointer_listener.motion = &df_wl_pointer_motion;
	pointer_listener.button = &df_wl_pointer_button;
	pointer_listener.axis = &df_wl_pointer_axis;

	static struct wl_keyboard_listener keyboard_listener;
	DF_MEMZERO(&keyboard_listener, sizeof(keyboard_listener));
	keyboard_listener.keymap = &df_wl_keyboard_keymap;
	keyboard_listener.enter = &df_wl_keyboard_enter;
	keyboard_listener.leave = &df_wl_keyboard_leave;
	keyboard_listener.key = &df_wl_keyboard_key;
	keyboard_listener.modifiers = &df_wl_keyboard_modifiers;
	keyboard_listener.repeat_info = &df_wl_keyboard_repeat_info;

    if ((capabilities & WL_SEAT_CAPABILITY_POINTER) && !plat->wl_pointer) {
		plat->wl_pointer = wl_seat_get_pointer(seat);
		wl_pointer_add_listener(plat->wl_pointer, &pointer_listener, DF);
	}
	if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && !plat->wl_keyboard) {
		plat->wl_keyboard = wl_seat_get_keyboard(seat);
		wl_keyboard_add_listener(plat->wl_keyboard, &keyboard_listener, DF);
	}

    if (!(capabilities & WL_SEAT_CAPABILITY_POINTER) && plat->wl_pointer) {
		wl_pointer_destroy(plat->wl_pointer);
	}
	if (!(capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && plat->wl_keyboard) {
		wl_keyboard_destroy(plat->wl_keyboard);
	}
}

static void df_wl_output_set_geometry(void *data, struct wl_output *wl_output,
			 i32 x, i32 y, i32 physical_width, i32 physical_height,
			 i32 subpixel, const char *make, const char *model, i32 transform) {

	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;
	monitor->x = x;
	monitor->y = y;

	monitor->physW = (float)physical_width / 25.4f;
	monitor->physH = (float)physical_height / 25.4f;

	DF_UNUSED(wl_output);
	DF_UNUSED(subpixel);
	DF_UNUSED(make);
	DF_UNUSED(model);
	DF_UNUSED(transform);
}

static void df_wl_output_handle_mode(void *data, struct wl_output *wl_output, u32 flags,
		     i32 width, i32 height, i32 refresh) {

	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;

	DF_MonitorMode mode;
	mode.w = width;
	mode.h = height;
	mode.refreshRate = (float)refresh / 1000.0f;
	mode.src = wl_output;

	monitor->node->modeCount += 1;

	DF_MonitorMode* modes = (DF_MonitorMode*)DF_ALLOC(monitor->node->modeCount * sizeof(DF_MonitorMode));

	if (monitor->node->modeCount > 1) {
		df_monitor_get_modes_ptr(monitor, &modes);
		DF_FREE(monitor->node->modes);
	}

	modes[monitor->node->modeCount - 1] = mode;
	monitor->node->modes = modes;

	if (flags & WL_OUTPUT_MODE_CURRENT) {
		monitor->mode = mode;
	} else {
	}
}

static void df_wl_output_set_scale(void *data, struct wl_output *wl_output, i32 factor) {
	DF_UNUSED(wl_output);
	DF_Monitor* mon = &((DF_MonitorNode*)data)->mon;

	mon->scaleX = (float)factor;
	mon->scaleY = (float)factor;
}

static void df_wl_output_set_name(void *data, struct wl_output *wl_output, const char *name) {
	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;

	DF_STRNCPY(monitor->name, name, sizeof(monitor->name) - 1);
	monitor->name[sizeof(monitor->name) - 1] = '\0';

	DF_UNUSED(wl_output);

}

static void df_xdg_output_logical_pos(void *data, struct zxdg_output_v1 *zxdg_output_v1, i32 x, i32 y) {
	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;
	monitor->x = x;
	monitor->y = y;
	DF_UNUSED(zxdg_output_v1);
}

static void df_xdg_output_logical_size(void *data, struct zxdg_output_v1 *zxdg_output_v1, i32 width, i32 height) {
	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;

	float mon_float_width = (float) monitor->mode.w;
	float mon_float_height = (float) monitor->mode.h;

	float scaleX = (mon_float_width / (float) width);
	float scaleY = (mon_float_height / (float) height);
	DF_UNUSED(scaleY);

	float dpi = scaleX * 96.0f;

	monitor->pixelRatio = dpi >= 192.0f ? 2.0f : 1.0f;

	/* under xwayland the monitor changes w & h when compositor scales it */
	monitor->mode.w = width;
	monitor->mode.h = height;
	DF_UNUSED(zxdg_output_v1);
}


static void df_wl_output_handle_done(void* data, struct wl_output* output) {
	DF_UNUSED(output);

	DF_Monitor* monitor = &((DF_MonitorNode*)data)->mon;

    if (monitor->physW <= 0 || monitor->physH <= 0) {
		monitor->physW = (i32) ((float)monitor->mode.w / 96.0f);
		monitor->physH = (i32) ((float)monitor->mode.h / 96.0f);
    }

	if (((DF_MonitorNode*)data)->disconnected == DF_FALSE) {
		return;
	}

	((DF_MonitorNode*)data)->disconnected = DF_FALSE;

	df_monitor_callback(df_plat->root, monitor, DF_TRUE);
}

static void df_wl_create_outputs(struct wl_registry *const registry, u32 id, u32 version) {
	/* the seat is not necessarily bound yet, so use the version the registry
	   advertised for this output instead of the seat's */
	if (version > 3) version = 3;
	if (version < 1) version = 1;

	struct wl_output *output = wl_registry_bind(registry, id, &wl_output_interface, version);
	DF_MonitorNode* node;
	DF_Monitor mon;

	if (!output) return;

	char df_mon_default_name[10];

	DF_SNPRINTF(df_mon_default_name, sizeof(df_mon_default_name), "monitor-%zu", df_plat->monitors.count);
	DF_STRNCPY(mon.name, df_mon_default_name, sizeof(mon.name) - 1);
	mon.name[sizeof(mon.name) - 1] = '\0';

	/* set in case compositor does not send one */
    /* or no xdg_output support */
	mon.scaleY = mon.scaleX = mon.pixelRatio = 1.0f;

	node = df_monitors_add(&mon);
	if (node == NULL) return;

	node->modeCount = 0;
	node->disconnected = DF_TRUE;
	node->id = id;
	node->output = output;

	static const struct wl_output_listener wl_output_listener = {
			.geometry = df_wl_output_set_geometry,
			.mode = df_wl_output_handle_mode,
			.done = df_wl_output_handle_done,
			.scale = df_wl_output_set_scale,
			.name = df_wl_output_set_name,
			.description = (void (*)(void *, struct wl_output *, const char *))&df_do_nothing
	};

	/* the wl_output will have a reference to the node */
	wl_output_set_user_data(output, node);

	/* pass the monitor so we can access it in the callback functions */
	wl_output_add_listener(output, &wl_output_listener, node);

	if (!df_plat->xdg_output_manager)
		return; /* compositor does not support it */

	static const struct zxdg_output_v1_listener xdg_output_listener = {
		.name = (void (*)(void *,struct zxdg_output_v1 *, const char *))&df_do_nothing,
		.done = (void (*)(void *,struct zxdg_output_v1 *))&df_do_nothing,
		.description = (void (*)(void *,struct zxdg_output_v1 *, const char *))&df_do_nothing,
		.logical_position = df_xdg_output_logical_pos,
		.logical_size = df_xdg_output_logical_size
	};

	node->xdg_output = zxdg_output_manager_v1_get_xdg_output(df_plat->xdg_output_manager, node->output);
	zxdg_output_v1_add_listener(node->xdg_output, &xdg_output_listener, node);
}

static void df_wl_surface_enter(void *data, struct wl_surface *wl_surface, struct wl_output *output) {
	DF_UNUSED(wl_surface);

	DF_Window* win = (DF_Window*)data;
	DF_MonitorNode* node = wl_output_get_user_data(output);
	if (node == NULL) return;

	win->src.active_monitor = node;
}

static void df_wl_data_source_send(void *data, struct wl_data_source *wl_data_source, const char *mime_type, i32 fd) {
	DF_UNUSED(data); DF_UNUSED(wl_data_source);

	// a client can accept our clipboard
	if (DF_STRNCMP(mime_type, "text/plain;charset=utf-8", 25) == 0) {
		// do not write \0
		size_t length = df_plat->unixClipboard->length;
		if (df_plat->unixClipboard->data[0] == '\0') {
			length -= 1;
		}
		write(fd, df_plat->unixClipboard->data, length);
	}

	close(fd);
}

static void df_wl_data_source_cancelled(void *data, struct wl_data_source *wl_data_source) {

	DF_Info* plat = (DF_Info*)data;

	if (plat->kbOwner && plat->kbOwner->src.data_source == wl_data_source) {
		plat->kbOwner->src.data_source = NULL;
	}

	wl_data_source_destroy(wl_data_source);

}

static void df_wl_data_device_data_offer(void *data, struct wl_data_device *wl_data_device, struct wl_data_offer *wl_data_offer) {

	DF_UNUSED(data); DF_UNUSED(wl_data_device);
	static const struct wl_data_offer_listener wl_data_offer_listener = {
		.offer = (void (*)(void *data, struct wl_data_offer *wl_data_offer, const char *))df_do_nothing,
		.source_actions = (void (*)(void *data, struct wl_data_offer *wl_data_offer, u32 dnd_action))df_do_nothing,
		.action = (void (*)(void *data, struct wl_data_offer *wl_data_offer, u32 dnd_action))df_do_nothing
	};
	wl_data_offer_add_listener(wl_data_offer, &wl_data_offer_listener, NULL);
}

static void df_wl_data_device_selection(void *data, struct wl_data_device *wl_data_device, struct wl_data_offer *wl_data_offer) {
	DF_UNUSED(data); DF_UNUSED(wl_data_device);
	/* Clipboard is empty */
	if (wl_data_offer == NULL) {
		return;
	}

	int pfds[2];
	pipe(pfds);

	wl_data_offer_receive(wl_data_offer, "text/plain", pfds[1]);
	close(pfds[1]);

	wl_display_roundtrip(df_plat->wl_display);

	char buf[1024];

	ssize_t n = read(pfds[0], buf, sizeof(buf));
	if (n <= 0) {
		close(pfds[0]);
		wl_data_offer_destroy(wl_data_offer);
		return;
	}

	size_t length = (size_t)n;
	if (buf[n - 1] != '\0') length += 1;

  if (df_plat->unixClipboard != NULL) DF_FREE(df_plat->unixClipboard);

	df_plat->unixClipboard = (DF_DataTransfer*)DF_ALLOC(sizeof(DF_DataTransfer) + (size_t)n);
	DF_ASSERT(df_plat->unixClipboard != NULL);

	char* data_ptr = &((char*)(void*)df_plat->unixClipboard)[sizeof(DF_DataTransfer) - 1];
	DF_MEMCPY(data_ptr, buf, (size_t)n);
	data_ptr[length - 1] = '\0';

	df_plat->unixClipboard->data = data_ptr;
	df_plat->unixClipboard->type = DF_DATA_TEXT;
	df_plat->unixClipboard->length = length;

	close(pfds[0]);

	wl_data_offer_destroy(wl_data_offer);

}

static void df_wl_global_registry_handler(void* data, struct wl_registry *registry, u32 id, const char *interface, u32 version) {
    static struct wl_seat_listener seat_listener = {&df_wl_seat_capabilities, (void (*)(void *, struct wl_seat *, const char *))&df_do_nothing};
    static const struct wl_shm_listener shm_listener = { .format = df_wl_shm_format_handler };

    DF_Info* plat = (DF_Info*)data;
    DF_UNUSED(version);

    if (DF_STRNCMP(interface, "wl_compositor", 16) == 0) {
		plat->compositor = wl_registry_bind(registry, id, &wl_compositor_interface, 4);
	} else if (DF_STRNCMP(interface, "xdg_wm_base", 12) == 0) {
		plat->xdg_wm_base = wl_registry_bind(registry, id, &xdg_wm_base_interface, 1);
	} else if (DF_STRNCMP(interface, zxdg_decoration_manager_v1_interface.name, 255) == 0) {
		plat->decoration_manager = wl_registry_bind(registry, id, &zxdg_decoration_manager_v1_interface, 1);
    } else if (DF_STRNCMP(interface, zwp_pointer_constraints_v1_interface.name, 255) == 0) {
		plat->constraint_manager = wl_registry_bind(registry, id, &zwp_pointer_constraints_v1_interface, 1);
    } else if (DF_STRNCMP(interface, zwp_relative_pointer_manager_v1_interface.name, 255) == 0) {
		plat->relative_pointer_manager = wl_registry_bind(registry, id, &zwp_relative_pointer_manager_v1_interface, 1);
	} else if (DF_STRNCMP(interface, xdg_toplevel_icon_manager_v1_interface.name, 255) == 0) {
		plat->icon_manager = wl_registry_bind(registry, id, &xdg_toplevel_icon_manager_v1_interface, 1);
    } else if (DF_STRNCMP(interface, "wl_shm", 7) == 0) {
        plat->shm = wl_registry_bind(registry, id, &wl_shm_interface, 1);
        wl_shm_add_listener(plat->shm, &shm_listener, DF);
	} else if (DF_STRNCMP(interface,"wl_seat", 8) == 0) {
		plat->seat = wl_registry_bind(registry, id, &wl_seat_interface, version < 4 ? 3 : 4);
		wl_seat_add_listener(plat->seat, &seat_listener, DF);
	} else if (DF_STRNCMP(interface, zxdg_output_manager_v1_interface.name, 255) == 0) {
		plat->xdg_output_manager = wl_registry_bind(registry, id, &zxdg_output_manager_v1_interface, 1);
	} else if (DF_STRNCMP(interface,"wl_output", 10) == 0) {
		df_wl_create_outputs(registry, id, version);
	} else if (DF_STRNCMP(interface, wp_pointer_warp_v1_interface.name, 255) == 0) {
		plat->wp_pointer_warp = wl_registry_bind(registry, id, &wp_pointer_warp_v1_interface, 1);
	} else if (DF_STRNCMP(interface,"wl_data_device_manager", 23) == 0) {
		plat->data_device_manager = wl_registry_bind(registry, id, &wl_data_device_manager_interface, 1);
	}
}

static void df_wl_global_registry_remove(void* data, struct wl_registry *registry, u32 id) {
	DF_UNUSED(data); DF_UNUSED(registry);
	DF_Info* plat = (DF_Info*)data;
	DF_MonitorNode* prev = plat->monitors.list.head;
	DF_MonitorNode* node = NULL;
	if (prev == NULL) return;

	if (prev->id != id) {
		/* find the first node that has a matching id */
		while(prev->next != NULL && prev->next->id != id) {
			prev = prev->next;
		}

		if (prev->next == NULL) return;
		node = prev->next;
	} else {
		node = prev;
	}

	df_monitor_callback(df_plat->root, &node->mon, DF_FALSE);
	df_monitors_remove(node, prev);
}

static void df_wl_randname(char *buf) {
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	long r = ts.tv_nsec;

    int i;
    for (i = 0; i < 6; i++) {
		buf[i] = (char)('A'+(r&15)+(r&16)*2);
		r >>= 5;
	}
}

static int df_wl_anonymous_shm_open(void) {
	char name[] = "/DF-wayland-XXXXXX";
	int retries = 100;

	do {
		df_wl_randname(name + df_unix_stringlen(name) - 6);

		--retries;
		/* shm_open guarantees that O_CLOEXEC is set */
		int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
		if (fd >= 0) {
			shm_unlink(name);
			return fd;
		}
	} while (retries > 0 && errno == EEXIST);

	return -1;
}

static int df_wl_create_shm_file(off_t size) {
	int fd = df_wl_anonymous_shm_open();
	if (fd < 0) {
		return fd;
	}

	if (ftruncate(fd, size) < 0) {
		close(fd);
		return -1;
	}

	return fd;
}

void df_load_lib_decor(void);
void df_load_lib_decor(void) {
	df_load_library(df_plat->libdecorHandle, "libdecor-0.so.0");
	if (df_plat->libdecorHandle == NULL) return;

	#define df_libdecor_def(name) { \
		void* ptr = dlsym(df_plat->libdecorHandle, #name); \
		if (ptr != NULL) memcpy(&df_plat->name, &ptr, sizeof(PFN_DF_##name));\
	}

	df_libdecor_def(libdecor_new);
	df_libdecor_def(libdecor_unref);
	df_libdecor_def(libdecor_get_fd);
	df_libdecor_def(libdecor_dispatch);
	df_libdecor_def(libdecor_decorate);
	df_libdecor_def(libdecor_frame_unref);
	df_libdecor_def(libdecor_frame_set_app_id);
	df_libdecor_def(libdecor_frame_set_title);
	df_libdecor_def(libdecor_frame_set_minimized);
	df_libdecor_def(libdecor_frame_set_fullscreen);
	df_libdecor_def(libdecor_frame_unset_fullscreen);
	df_libdecor_def(libdecor_frame_map);
	df_libdecor_def(libdecor_frame_commit);
	df_libdecor_def(libdecor_frame_set_min_content_size);
	df_libdecor_def(libdecor_frame_set_max_content_size);
	df_libdecor_def(libdecor_frame_set_maximized);
	df_libdecor_def(libdecor_frame_unset_maximized);
	df_libdecor_def(libdecor_frame_set_capabilities);
	df_libdecor_def(libdecor_frame_unset_capabilities);
	df_libdecor_def(libdecor_frame_set_visibility);
	df_libdecor_def(libdecor_frame_is_visible);
	df_libdecor_def(libdecor_frame_get_xdg_toplevel);
	df_libdecor_def(libdecor_frame_get_xdg_surface);
	df_libdecor_def(libdecor_configuration_get_content_size);
	df_libdecor_def(libdecor_configuration_get_window_state);
	df_libdecor_def(libdecor_state_new);
	df_libdecor_def(libdecor_state_free);
	#undef df_libdecor_def

	if (df_plat->libdecor_new == NULL) return;

	static struct df_libdecor_interface interface = { .error = NULL };
	df_plat->decorContext = df_plat->libdecor_new(df_plat->wl_display, &interface);
}

i32 DF_INIT_PLATFORM_WAYLAND(const char* className, DF_InitFlags flags) {
	DF_UNUSED(className); DF_UNUSED(flags);
	df_plat->wl_display = wl_display_connect(NULL);
	if (df_plat->wl_display == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_WAYLAND,  "Failed to load Wayland display");
		return -1;
	}

	df_plat->compositor = NULL;
	static const struct wl_registry_listener registry_listener = {
		.global = df_wl_global_registry_handler,
		.global_remove = df_wl_global_registry_remove,
	};

	df_plat->registry = wl_display_get_registry(df_plat->wl_display);
	wl_registry_add_listener(df_plat->registry, &registry_listener, df_plat);

	wl_display_roundtrip(df_plat->wl_display); /* bind to globals */

	if (df_plat->compositor == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_WAYLAND, "Can't find compositor.");
		return -1;
	}

	if (df_plat->wl_cursor_theme == NULL) {
		df_plat->wl_cursor_theme = wl_cursor_theme_load(NULL, 24, df_plat->shm);
		df_plat->cursor_surface = wl_compositor_create_surface(df_plat->compositor);
	}

	 u8 df_blk[] = { 0, 0, 0, 0 };
	df_plat->hiddenMouse = df_create_mouse(df_blk, 1, 1, DF_FORMAT_RGBA8);

	static const struct xdg_wm_base_listener xdg_wm_base_listener = {
		.ping = df_wl_xdg_wm_base_ping_handler,
	};

	xdg_wm_base_add_listener(df_plat->xdg_wm_base, &xdg_wm_base_listener, NULL);

	df_plat->xkb_context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);

	static const struct wl_data_device_listener wl_data_device_listener = {
		.data_offer = df_wl_data_device_data_offer,
		.enter = (void (*)(void *, struct wl_data_device *, u32, struct wl_surface*, wl_fixed_t, wl_fixed_t, struct wl_data_offer *))&df_do_nothing,
		.leave = (void (*)(void *, struct wl_data_device *))&df_do_nothing,
		.motion = (void (*)(void *, struct wl_data_device *, u32, wl_fixed_t, wl_fixed_t))&df_do_nothing,
		.drop = (void (*)(void *, struct wl_data_device *))&df_do_nothing,
		.selection = df_wl_data_device_selection
	};

	if (df_plat->seat && df_plat->data_device_manager) {
		df_plat->data_device = wl_data_device_manager_get_data_device(df_plat->data_device_manager, df_plat->seat);
		wl_data_device_add_listener(df_plat->data_device, &wl_data_device_listener, NULL);
	}

	while (df_plat->keymap == NULL) {
		wl_display_dispatch(df_plat->wl_display);
	}

	if (flags & DF_INIT_LIB_DECOR) df_load_lib_decor();

	return 0;
}

void df_deinit_platform_wayland(void) {
	if (df_plat->unixClipboard) {
		DF_FREE(df_plat->unixClipboard);
		df_plat->unixClipboard = NULL;
	}

    if (df_plat->wl_pointer) {
		wl_pointer_destroy(df_plat->wl_pointer);
	}
	if (df_plat->wl_keyboard) {
		wl_keyboard_destroy(df_plat->wl_keyboard);
	}

	if (df_plat->registry) {
		wl_registry_destroy(df_plat->registry);
	}

	if (df_plat->decoration_manager != NULL)
		zxdg_decoration_manager_v1_destroy(df_plat->decoration_manager);
	if (df_plat->relative_pointer_manager != NULL) {
		zwp_relative_pointer_manager_v1_destroy(df_plat->relative_pointer_manager);
	}

	if (df_plat->relative_pointer) {
		zwp_relative_pointer_v1_destroy(df_plat->relative_pointer);
	}

	if (df_plat->constraint_manager != NULL) {
		zwp_pointer_constraints_v1_destroy(df_plat->constraint_manager);
	}

	if (df_plat->icon_manager != NULL) {
		xdg_toplevel_icon_manager_v1_destroy(df_plat->icon_manager);
	}

	if (df_plat->xdg_output_manager) {
		zxdg_output_manager_v1_destroy(df_plat->xdg_output_manager);
	}

	if (df_plat->decorContext && df_plat->libdecorHandle) {
		df_plat->libdecor_unref(df_plat->decorContext);
		df_plat->decorContext = NULL;
	}

    df_free_library(df_plat->libdecorHandle);

	if (df_plat->data_device_manager) {
		wl_data_device_manager_destroy(df_plat->data_device_manager);
	}

	if (df_plat->data_device) {
		wl_data_device_destroy(df_plat->data_device);
	}

	if (df_plat->wl_cursor_theme != NULL) {
		wl_cursor_theme_destroy(df_plat->wl_cursor_theme);
	}

	if (df_plat->wp_pointer_warp != NULL) {
		wp_pointer_warp_v1_destroy(df_plat->wp_pointer_warp);
	}

	if (df_plat->hiddenMouse) {
		df_free_mouse(df_plat->hiddenMouse);
	}

	if (df_plat->cursor_surface)
		wl_surface_destroy(df_plat->cursor_surface);

	if (df_plat->shm)
		wl_shm_destroy(df_plat->shm);

	if (df_plat->seat)
		wl_seat_release(df_plat->seat);

	if (df_plat->xdg_wm_base)
		xdg_wm_base_destroy(df_plat->xdg_wm_base);

	if (df_plat->compositor)
		wl_compositor_destroy(df_plat->compositor);

	if (df_plat->wl_display)
		wl_display_disconnect(df_plat->wl_display);
}

DF_Format DF_FUNC(df_native_format)(void) { return DF_FORMAT_BGRA8; }

DF_Bool DF_FUNC(df_create_surface_ptr) (u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	DF_ASSERT(surface != NULL);
	surface->data = data;
	surface->w = w;
	surface->h = h;
	surface->format = format;
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_BUFFER,  "Creating a 4 channel buffer");

	u32 size = (u32)(surface->w * surface->h * 4);
	int fd = df_wl_create_shm_file(size);
	if (fd < 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "Failed to create a buffer.");
		return DF_FALSE;
	}

	surface->native.pool = wl_shm_create_pool(df_plat->shm, fd, (i32)size);

	surface->native.buffer = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (surface->native.buffer == MAP_FAILED) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER, "mmap failed.");
		return DF_FALSE;
	}

	surface->native.fd = fd;
	surface->native.format = DF_FORMAT_BGRA8;
	return DF_TRUE;
}

void DF_FUNC(df_window_blit_surface) (DF_Window* win, DF_Surface* surface) {
	DF_ASSERT(surface != NULL);

	surface->native.wl_buffer = wl_shm_pool_create_buffer(surface->native.pool, 0, DF_MIN(win->w, surface->w), DF_MIN(win->h, surface->h), (i32)surface->w * 4, WL_SHM_FORMAT_ARGB8888);
	df_copy_image_data(surface->native.buffer, surface->w, DF_MIN(win->h, surface->h), surface->native.format, surface->data, surface->format, surface->convertFunc);

	wl_surface_attach(win->src.surface, surface->native.wl_buffer, 0, 0);
	wl_surface_damage(win->src.surface, 0, 0, DF_MIN(win->w, surface->w), DF_MIN(win->h, surface->h));
	wl_surface_commit(win->src.surface);

	wl_buffer_destroy(surface->native.wl_buffer);

	surface->native.wl_buffer = NULL;
}

void DF_FUNC(df_surface_free_ptr) (DF_Surface* surface) {
	DF_ASSERT(surface != NULL);

	if (surface->native.pool) wl_shm_pool_destroy(surface->native.pool);
	if (surface->native.fd) close(surface->native.fd);
	if (surface->native.buffer) munmap(surface->native.buffer, (size_t)(surface->w * surface->h * 4));
}

void DF_FUNC(df_window_set_border) (DF_Window* win, DF_Bool border) {
	DF_ASSERT(win != NULL);
	if (border)
		win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
	else
		win->internal.chrome = (DF_Chrome)(win->internal.chrome & (u32)~DF_CHROME_DECOR);
	df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
	DF_FUNC(df_window_update_chrome)(win);
}

void DF_FUNC(df_window_update_chrome) (DF_Window* win) {
	DF_ASSERT(win != NULL);
	/* Wayland has no granular decoration control: the compositor
	   only offers server-side (all) or client-side (none) decorations
	   via zxdg, or libdecor frame visibility on/off. Partial chrome
	   masks therefore fall back to fully decorated. */
	DF_Bool decorated = (win->internal.chrome & DF_CHROME_DECOR) != 0;

	if (win->src.decorFrame) {
		df_plat->libdecor_frame_set_visibility(win->src.decorFrame, decorated);
	} else if (df_plat->decoration_manager != NULL && win->src.decoration != NULL) {
		zxdg_toplevel_decoration_v1_set_mode(win->src.decoration, (decorated ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE : ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE));
	}
}

void DF_FUNC(df_window_set_raw_mouse_mode_platform) (DF_Window* win, DF_Bool state) {
	DF_ASSERT(win);
	if (df_plat->relative_pointer_manager == NULL) return;

	if (state == DF_FALSE) {
		if (df_plat->relative_pointer != NULL)
			zwp_relative_pointer_v1_destroy(df_plat->relative_pointer);
		df_plat->relative_pointer = NULL;
		return;
	}

	if (df_plat->relative_pointer != NULL) return;

	df_plat->relative_pointer = zwp_relative_pointer_manager_v1_get_relative_pointer(df_plat->relative_pointer_manager, df_plat->wl_pointer);

	static const struct zwp_relative_pointer_v1_listener relative_motion_listener = {
		.relative_motion = df_wl_relative_pointer_motion
	};

	zwp_relative_pointer_v1_add_listener(df_plat->relative_pointer, &relative_motion_listener, df_plat);
}

void DF_FUNC(df_window_capture_mouse_platform) (DF_Window* win, DF_Bool state) {
	DF_ASSERT(win);

	/* compositor has no support or window already is locked do nothing */
	if (df_plat->constraint_manager == NULL) return;

	if (state == DF_FALSE) {
		if (win->src.locked_pointer != NULL)
			zwp_locked_pointer_v1_destroy(win->src.locked_pointer);
		win->src.locked_pointer = NULL;
		return;
	}


	if (win->src.locked_pointer != NULL) return;
	win->src.locked_pointer = zwp_pointer_constraints_v1_lock_pointer(df_plat->constraint_manager, win->src.surface, df_plat->wl_pointer, NULL, ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);

	static const struct zwp_locked_pointer_v1_listener locked_listener = {
		.locked = df_wl_pointer_locked,
		.unlocked = (void (*)(void *, struct zwp_locked_pointer_v1 *))df_do_nothing
	};

	zwp_locked_pointer_v1_add_listener(win->src.locked_pointer, &locked_listener, df_plat);
}

DF_Window* DF_FUNC(df_create_window_platform) (const char* name, DF_WindowFlags flags, DF_Window* win) {
	df_debug_callback(DF_DEBUG_WARNING, DF_WARNING_WAYLAND, "DF Wayland support is experimental");

	static const struct wl_surface_listener wl_surface_listener = {
		.enter = df_wl_surface_enter,
		.leave = (void (*)(void *, struct wl_surface *, struct wl_output *))&df_do_nothing,
		.preferred_buffer_scale = (void (*)(void *, struct wl_surface *, i32))&df_do_nothing,
		.preferred_buffer_transform = (void (*)(void *, struct wl_surface *, u32))&df_do_nothing
	};

	win->src.surface = wl_compositor_create_surface(df_plat->compositor);
	wl_surface_add_listener(win->src.surface, &wl_surface_listener, win);

	/* create a surface for a custom cursor */
	win->src.custom_cursor_surface = wl_compositor_create_surface(df_plat->compositor);

	if (df_plat->decoration_manager == NULL) {
		df_load_lib_decor();
	}

	/* libdecor creates and owns the xdg_surface, so it has to run before
	   anything else requests one for this surface */
	if (df_plat->libdecorHandle && df_plat->decorContext) {
		const char* error = (df_plat->decoration_manager == NULL) ? "libdecor_decorate failed, using a borderless window" : "libdecor_decorate failed, falling back to xdg decoration";

		win->src.decorFrame = df_plat->libdecor_decorate(df_plat->decorContext, win->src.surface,
			&df_wl_libdecor_frame_interface, win);

		if (win->src.decorFrame == NULL) {
			df_debug_callback(DF_DEBUG_WARNING, DF_ERR_WAYLAND, error);
		} else {
			win->src.xdg_surface = df_plat->libdecor_frame_get_xdg_surface(win->src.decorFrame);
			win->src.xdg_toplevel = df_plat->libdecor_frame_get_xdg_toplevel(win->src.decorFrame);

			/* the no-plugin fallback hands out a frame without xdg objects */
			if (win->src.xdg_surface == NULL || win->src.xdg_toplevel == NULL) {
				df_debug_callback(DF_DEBUG_WARNING, DF_ERR_WAYLAND, error);
				df_plat->libdecor_frame_unref(win->src.decorFrame);
				win->src.decorFrame = NULL;
				win->src.xdg_surface = NULL;
				win->src.xdg_toplevel = NULL;
			} else {
				df_plat->libdecor_frame_set_app_id(win->src.decorFrame, name);
				df_plat->libdecor_frame_set_title(win->src.decorFrame, name);

				df_plat->libdecor_frame_map(win->src.decorFrame);
				if ((win->internal.chrome & DF_CHROME_DECOR) == 0) {
					df_plat->libdecor_frame_set_visibility(win->src.decorFrame, false);
				}
			}
		}
	}

	if (df_plat->libdecorHandle == NULL || df_plat->decorContext == NULL || win->src.decorFrame == NULL) {
		static const struct xdg_surface_listener xdg_surface_listener = {
			.configure = df_wl_xdg_surface_configure_handler,
		};

		win->src.xdg_surface = xdg_wm_base_get_xdg_surface(df_plat->xdg_wm_base, win->src.surface);
		xdg_surface_add_listener(win->src.xdg_surface, &xdg_surface_listener, win);

		xdg_wm_base_set_user_data(df_plat->xdg_wm_base, win);

		win->src.xdg_toplevel = xdg_surface_get_toplevel(win->src.xdg_surface);

		xdg_toplevel_set_app_id(win->src.xdg_toplevel, name);

		xdg_surface_set_window_geometry(win->src.xdg_surface, 0, 0, win->w, win->h);

		if (!(win->internal.flags & DF_WINDOW_TRANSPARENT)) { /* no transparency */
			df_wl_set_opaque(win);
		}

		static const struct xdg_toplevel_listener xdg_toplevel_listener = {
			.configure = df_wl_xdg_toplevel_configure_handler,
			.close = df_wl_xdg_toplevel_close_handler,
		};

		xdg_toplevel_add_listener(win->src.xdg_toplevel, &xdg_toplevel_listener, win);

		if (df_plat->decoration_manager) {
			u32 decoration_mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
			win->src.decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(
				df_plat->decoration_manager, win->src.xdg_toplevel);

			static const struct zxdg_toplevel_decoration_v1_listener xdg_decoration_listener = {
				.configure = df_wl_xdg_decoration_configure_handler
			};

			zxdg_toplevel_decoration_v1_add_listener(win->src.decoration, &xdg_decoration_listener, win);

			/* we want no decorations */
			if ((win->internal.chrome & DF_CHROME_DECOR) == 0) {
				decoration_mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE;
			}

			zxdg_toplevel_decoration_v1_set_mode(win->src.decoration, decoration_mode);
		}
	}

	if (df_plat->icon_manager != NULL) {
		/* set the default wayland icon */
		xdg_toplevel_icon_manager_v1_set_icon(df_plat->icon_manager, win->src.xdg_toplevel, NULL);
	}

	wl_surface_commit(win->src.surface);

	while (win->src.configured == DF_FALSE) {
		wl_display_dispatch(df_plat->wl_display);
	}

	DF_UNUSED(name);

	return win;
}

DF_Bool DF_FUNC(df_get_global_mouse) (i32* x, i32* y) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	if (x) *x = 0;
	if (y) *y = 0;
	return DF_FALSE;
}

DF_Key DF_FUNC(df_physical_to_mapped_key)(DF_Key key) {
    xkb_keycode_t keycode = (xkb_keycode_t)df_key_to_native(key);
	if (df_plat->xkb_state == NULL) return key;
    xkb_keysym_t sym = xkb_state_key_get_one_sym(df_plat->xkb_state, keycode);
    if (sym < 256) {
        return (DF_Key)sym;
    }

    switch (sym) {
        case XKB_KEY_BackSpace: return DF_KEY_BACK_SPACE;
        case XKB_KEY_Tab:       return DF_KEY_TAB;
        case XKB_KEY_Return:    return DF_KEY_RETURN;
        case XKB_KEY_Escape:    return DF_KEY_ESCAPE;
        case XKB_KEY_Delete:    return DF_KEY_DELETE;
        case XKB_KEY_F1:  return DF_KEY_F1;
        case XKB_KEY_F2:  return DF_KEY_F2;
        case XKB_KEY_F3:  return DF_KEY_F3;
        case XKB_KEY_F4:  return DF_KEY_F4;
        case XKB_KEY_F5:  return DF_KEY_F5;
        case XKB_KEY_F6:  return DF_KEY_F6;
        case XKB_KEY_F7:  return DF_KEY_F7;
        case XKB_KEY_F8:  return DF_KEY_F8;
        case XKB_KEY_F9:  return DF_KEY_F9;
        case XKB_KEY_F10: return DF_KEY_F10;
        case XKB_KEY_F11: return DF_KEY_F11;
        case XKB_KEY_F12: return DF_KEY_F12;
        case XKB_KEY_F13: return DF_KEY_F13;
        case XKB_KEY_F14: return DF_KEY_F14;
        case XKB_KEY_F15: return DF_KEY_F15;
        case XKB_KEY_F16: return DF_KEY_F16;
        case XKB_KEY_F17: return DF_KEY_F17;
        case XKB_KEY_F18: return DF_KEY_F18;
        case XKB_KEY_F19: return DF_KEY_F19;
        case XKB_KEY_F20: return DF_KEY_F20;
        case XKB_KEY_F21: return DF_KEY_F21;
        case XKB_KEY_F22: return DF_KEY_F22;
        case XKB_KEY_F23: return DF_KEY_F23;
        case XKB_KEY_F24: return DF_KEY_F24;
        case XKB_KEY_F25: return DF_KEY_F25;
        case XKB_KEY_Shift_L:   return DF_KEY_SHIFT_L;
        case XKB_KEY_Shift_R:   return DF_KEY_SHIFT_R;
        case XKB_KEY_Control_L: return DF_KEY_CONTROL_L;
        case XKB_KEY_Control_R: return DF_KEY_CONTROL_R;
        case XKB_KEY_Alt_L:     return DF_KEY_ALT_L;
        case XKB_KEY_Alt_R:     return DF_KEY_ALT_R;
        case XKB_KEY_Super_L:   return DF_KEY_SUPER_L;
        case XKB_KEY_Super_R:   return DF_KEY_SUPER_R;
        case XKB_KEY_Caps_Lock: return DF_KEY_CAPS_LOCK;
        case XKB_KEY_Num_Lock:  return DF_KEY_NUM_LOCK;
        case XKB_KEY_Scroll_Lock:return DF_KEY_SCROLL_LOCK;
        case XKB_KEY_Up:        return DF_KEY_UP;
        case XKB_KEY_Down:      return DF_KEY_DOWN;
        case XKB_KEY_Left:      return DF_KEY_LEFT;
        case XKB_KEY_Right:     return DF_KEY_RIGHT;
        case XKB_KEY_Home:      return DF_KEY_HOME;
        case XKB_KEY_End:       return DF_KEY_END;
        case XKB_KEY_Page_Up:   return DF_KEY_PAGE_UP;
        case XKB_KEY_Page_Down: return DF_KEY_PAGE_DOWN;
        case XKB_KEY_Insert:    return DF_KEY_INSERT;
        case XKB_KEY_Menu:      return DF_KEY_MENU;
        case XKB_KEY_KP_Add:      return DF_KEY_PAD_PLUS;
        case XKB_KEY_KP_Subtract: return DF_KEY_PAD_MINUS;
        case XKB_KEY_KP_Multiply: return DF_KEY_PAD_MULTIPLY;
        case XKB_KEY_KP_Divide:   return DF_KEY_PAD_SLASH;
        case XKB_KEY_KP_Equal:    return DF_KEY_PAD_EQUAL;
        case XKB_KEY_KP_Enter:    return DF_KEY_PAD_RETURN;
        case XKB_KEY_KP_Decimal:  return DF_KEY_PAD_PERIOD;
        case XKB_KEY_KP_0: return DF_KEY_PAD0;
        case XKB_KEY_KP_1: return DF_KEY_PAD1;
        case XKB_KEY_KP_2: return DF_KEY_PAD2;
        case XKB_KEY_KP_3: return DF_KEY_PAD3;
        case XKB_KEY_KP_4: return DF_KEY_PAD4;
        case XKB_KEY_KP_5: return DF_KEY_PAD5;
        case XKB_KEY_KP_6: return DF_KEY_PAD6;
        case XKB_KEY_KP_7: return DF_KEY_PAD7;
        case XKB_KEY_KP_8: return DF_KEY_PAD8;
        case XKB_KEY_KP_9: return DF_KEY_PAD9;
        case XKB_KEY_Print: return DF_KEY_PRINT_SCREEN;
        case XKB_KEY_Pause: return DF_KEY_PAUSE;
        default: break;
    }

	if ((key >= DF_KEY_F13 && key <= DF_KEY_F25) ||
		(key >= DF_KEY_PAD_SLASH && key <= DF_KEY_PAD_RETURN) ||
		(key >= DF_KEY_WORLD1 && key <= DF_KEY_WORLD2) || key == DF_KEY_PAUSE
	) return key;

    return DF_KEY_NULL;
}

DF_Bool DF_FUNC(df_window_fetch_size) (DF_Window* win, i32* w, i32* h) {
	return df_window_get_size(win, w, h);
}

void DF_FUNC(df_poll_events) (void) {
	df_reset_prev_state();

	if (df_plat->decorContext != NULL) {
		df_plat->libdecor_dispatch(df_plat->decorContext, 0);
	}

	/* send buffered requests to compositor */
	while (wl_display_flush(df_plat->wl_display) == -1) {
		/* compositor not responding to new requests */
		/* so let's dispatch some events so the compositor responds */
		if (errno == EAGAIN) {
			if (wl_display_dispatch_pending(df_plat->wl_display) == -1) {
				return;
			}
		} else {
			return;
		}
	}
	if (df_plat->wl_repeat_info_rate != 0 && df_plat->last_key) {
		u32 now = (u32)(df_unix_get_time_ns() / 1000000);
		if (now > df_plat->last_key_time) {
			df_wl_send_key_event(df_plat->last_key);
			df_plat->last_key_time = now + 1000 / (u32)df_plat->wl_repeat_info_rate;
		}
	}

	/* read the events; if empty this reads from the */
	/* wayland file descriptor */
	struct pollfd fds;
	memset(&fds, 0, sizeof(fds));
    fds.fd = wl_display_get_fd(df_plat->wl_display);
    fds.events = POLLIN;
    fds.revents = 0;

    while (1) {
        while (wl_display_prepare_read(df_plat->wl_display) != 0) {
            if (wl_display_dispatch_pending(df_plat->wl_display) > 0)
                return;
        }

        if (poll(&fds, 1, 0) == 0) {
            wl_display_cancel_read(df_plat->wl_display);
            return;
        }

        if (fds.revents & POLLIN) {
            wl_display_read_events(df_plat->wl_display);
            if (wl_display_dispatch_pending(df_plat->wl_display) > 0) {
				return;
			}
		} else {
            wl_display_cancel_read(df_plat->wl_display);
		}
	}
}

void DF_FUNC(df_window_move_platform) (DF_Window* win, i32 x, i32 y) {
	DF_UNUSED(win);  DF_UNUSED(x); DF_UNUSED(y);
}

void DF_FUNC(df_window_resize_platform) (DF_Window* win, i32 w, i32 h) {
	if (df_plat->compositor) {
		xdg_surface_set_window_geometry(win->src.xdg_surface, 0, 0, w, h);
		#ifdef DF_OPENGL
		if (win->src.ctx.egl)
			wl_egl_window_resize(win->src.ctx.egl->eglWindow, (i32)w, (i32)h, 0, 0);
		#endif
	}
}

void DF_FUNC(df_window_set_aspect_ratio) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);

	if (w == 0 && h == 0)
		return;
    xdg_toplevel_set_max_size(win->src.xdg_toplevel, (i32)w, (i32)h);
}

void DF_FUNC(df_window_set_min_size) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
    xdg_toplevel_set_min_size(win->src.xdg_toplevel, w, h);
}

void DF_FUNC(df_window_set_max_size) (DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
    xdg_toplevel_set_max_size(win->src.xdg_toplevel, w, h);
}

void df_toggle_wayland_maximized(DF_Window* win, DF_Bool maximized) {
    win->src.maximized = maximized;
    if (maximized) {
		xdg_toplevel_set_maximized(win->src.xdg_toplevel);
    } else {
		xdg_toplevel_unset_maximized(win->src.xdg_toplevel);
    }
}

void DF_FUNC(df_window_maximize_platform) (DF_Window* win) {
    df_toggle_wayland_maximized(win, 1);
    return;
}

void DF_FUNC(df_window_focus)(DF_Window* win) {
	DF_ASSERT(win);
}

void DF_FUNC(df_window_raise)(DF_Window* win) {
	DF_ASSERT(win);
}

void DF_FUNC(df_window_set_fullscreen_platform)(DF_Window* win, DF_Bool fullscreen) {
    if (fullscreen) {
		xdg_toplevel_set_fullscreen(win->src.xdg_toplevel, NULL); /* let the compositor decide */
	} else {
		xdg_toplevel_unset_fullscreen(win->src.xdg_toplevel);
	}
}

void DF_FUNC(df_window_set_floating) (DF_Window* win, DF_Bool floating) {
    DF_ASSERT(win != NULL);
	DF_UNUSED(floating);
}

void DF_FUNC(df_window_set_opacity) (DF_Window* win, u8 opacity) {
	DF_ASSERT(win != NULL);
	DF_UNUSED(opacity);
}

void DF_FUNC(df_window_minimize_platform)(DF_Window* win) {
	DF_ASSERT(win != NULL);
	if (df_window_is_maximized(win)) return;
	win->internal.oldX = win->x;
	win->internal.oldY = win->y;
	win->internal.oldW = win->w;
	win->internal.oldH = win->h;
	win->src.minimized = DF_TRUE;
	xdg_toplevel_set_minimized(win->src.xdg_toplevel);
}

void DF_FUNC(df_window_restore_platform)(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_toggle_wayland_maximized(win, DF_FALSE);
}

DF_Bool DF_FUNC(df_window_is_floating)(DF_Window* win) {
	return (!df_window_is_fullscreen(win) && !df_window_is_maximized(win));
}

void DF_FUNC(df_window_set_name) (DF_Window* win, const char* name) {
	DF_ASSERT(win != NULL);
	if (name == NULL) name = "\0";

	if (df_plat->compositor)
		xdg_toplevel_set_title(win->src.xdg_toplevel, name);
}

#ifndef DF_NO_PASSTHROUGH
void DF_FUNC(df_window_set_mouse_passthrough) (DF_Window* win, DF_Bool passthrough) {
	DF_ASSERT(win != NULL);
    DF_UNUSED(passthrough);
}
#endif /* DF_NO_PASSTHROUGH */

DF_Bool DF_FUNC(df_window_set_icon_ex) (DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Icon type) {
	DF_ASSERT(win != NULL);
	DF_UNUSED(type);

	if (df_plat->icon_manager == NULL || w != h) return DF_FALSE;

	if (win->src.icon) {
		xdg_toplevel_icon_v1_destroy(win->src.icon);
		win->src.icon= NULL;
	}

	DF_Surface* surface = df_create_surface(data, w, h, format);

	if (surface == NULL) return DF_FALSE;

	df_copy_image_data(surface->native.buffer, DF_MIN(w, surface->w), DF_MIN(h, surface->h), surface->native.format, surface->data, surface->format, NULL);

	win->src.icon = xdg_toplevel_icon_manager_v1_create_icon(df_plat->icon_manager);
	xdg_toplevel_icon_v1_add_buffer(win->src.icon, surface->native.wl_buffer, 1);
	xdg_toplevel_icon_manager_v1_set_icon(df_plat->icon_manager, win->src.xdg_toplevel, win->src.icon);

	df_surface_free(surface);
	return DF_TRUE;
}

df_mouse* DF_FUNC(df_create_mouse_standard) (DF_MouseIcon mouse) {
	char* cursorName = NULL;
	switch (mouse) {
		case DF_MOUSE_ICON_NORMAL:       cursorName = (char*)"left_ptr"; break;
		case DF_MOUSE_ICON_ARROW:       cursorName = (char*)"left_ptr"; break;
		case DF_MOUSE_ICON_IBEAM:       cursorName = (char*)"xterm"; break;
		case DF_MOUSE_ICON_CROSSHAIR:    cursorName = (char*)"crosshair"; break;
		case DF_MOUSE_ICON_POINTING_HAND: cursorName = (char*)"hand2"; break;
		case DF_MOUSE_ICON_RESIZE_EW:     cursorName = (char*)"sb_h_double_arrow"; break;
		case DF_MOUSE_ICON_RESIZE_NS:     cursorName = (char*)"sb_v_double_arrow"; break;
		case DF_MOUSE_ICON_RESIZE_NWSE:   cursorName = (char*)"top_left_corner"; break;   /* or fd_double_arrow */
		case DF_MOUSE_ICON_RESIZE_NESW:   cursorName = (char*)"top_right_corner"; break;  /* or bd_double_arrow */
		case DF_MOUSE_ICON_RESIZE_NW:     cursorName = (char*)"top_left_corner"; break;
		case DF_MOUSE_ICON_RESIZE_N:      cursorName = (char*)"top_side"; break;
		case DF_MOUSE_ICON_RESIZE_NE:     cursorName = (char*)"top_right_corner"; break;
		case DF_MOUSE_ICON_RESIZE_E:      cursorName = (char*)"right_side"; break;
		case DF_MOUSE_ICON_RESIZE_SE:     cursorName = (char*)"bottom_right_corner"; break;
		case DF_MOUSE_ICON_RESIZE_S:      cursorName = (char*)"bottom_side"; break;
		case DF_MOUSE_ICON_RESIZE_SW:     cursorName = (char*)"bottom_left_corner"; break;
		case DF_MOUSE_ICON_RESIZE_W:      cursorName = (char*)"left_side"; break;
		case DF_MOUSE_ICON_RESIZE_ALL:    cursorName = (char*)"fleur"; break;
		case DF_MOUSE_ICON_NOT_ALLOWED:   cursorName = (char*)"not-allowed"; break;
		case DF_MOUSE_ICON_WAIT:         cursorName = (char*)"watch"; break;
		case DF_MOUSE_ICON_PROGRESS:     cursorName = (char*)"watch"; break;
		default:                     return NULL;
	}

	struct wl_cursor* wlcursor = wl_cursor_theme_get_cursor(df_plat->wl_cursor_theme, cursorName);
	if (wlcursor == NULL)
		return NULL;
	struct wl_cursor_image* cursor_image = wlcursor->images[0];
	struct wl_buffer* cursor_buffer = wl_cursor_image_get_buffer(cursor_image);

	DF_Surface* surface = DF_ALLOC(sizeof(DF_Surface));
	DF_MEMZERO(surface, sizeof(DF_Surface));
	surface->w = (i32)cursor_image->width;
	surface->h = (i32)cursor_image->height;
	surface->native.wl_buffer = cursor_buffer;

	return (df_mouse*)surface;
}

df_mouse* DF_FUNC(df_create_mouse)(u8* data, i32 w, i32 h, DF_Format format) {
    DF_Surface* surface = df_create_surface(data, w, h, format);
	if (surface == NULL) return NULL;

	surface->native.wl_buffer = wl_shm_pool_create_buffer(surface->native.pool, 0, surface->w, surface->h, (i32)surface->w * 4, WL_SHM_FORMAT_ARGB8888);

	df_copy_image_data(surface->native.buffer, DF_MIN(w, surface->w), DF_MIN(h, surface->h), surface->native.format, surface->data, surface->format, NULL);

	return (df_mouse*)surface;
}

DF_Bool DF_FUNC(df_window_set_mouse_platform)(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win); DF_ASSERT(mouse);
	DF_Surface* surface = (DF_Surface*)mouse;

	win->src.using_custom_cursor = DF_TRUE;

	wl_surface_attach(win->src.custom_cursor_surface, surface->native.wl_buffer, 0, 0);
	wl_surface_damage(win->src.custom_cursor_surface, 0, 0, surface->w, surface->h);
	wl_surface_commit(win->src.custom_cursor_surface);

	return DF_TRUE;
}

void DF_FUNC(df_free_mouse)(df_mouse* mouse) {
	if (mouse != NULL) {
		DF_Surface* surface = (DF_Surface*)mouse;

		if (surface->native.buffer && surface->native.wl_buffer) {
			wl_buffer_destroy(surface->native.wl_buffer);
		}

		df_surface_free(surface);
	}
}

void DF_FUNC(df_window_move_mouse)(DF_Window* win, i32 x, i32 y) {
	if (df_plat->wp_pointer_warp != NULL) {
		wp_pointer_warp_v1_warp_pointer(df_plat->wp_pointer_warp, win->src.surface, df_plat->wl_pointer, wl_fixed_from_int(x), wl_fixed_from_int(y), df_plat->mouse_enter_serial);
	}
}

void DF_FUNC(df_window_hide) (DF_Window* win) {
	wl_surface_attach(win->src.surface, NULL, 0, 0);
	wl_surface_commit(win->src.surface);
	win->internal.flags |= DF_WINDOW_HIDE;
}

void DF_FUNC(df_window_show_platform) (DF_Window* win) {
	win->internal.flags &= ~(u32)DF_WINDOW_HIDE;
	/* wl_surface_attach(win->src.surface, win->x, win->y, win->w, win->h, 0, 0); */
	wl_surface_commit(win->src.surface);
}

void DF_FUNC(df_window_flash) (DF_Window* win, DF_FlashRequest request) {
	if (df_window_is_in_focus(win) && request) {
		return;
	}
}

DF_Bool DF_FUNC(df_read_clipboard_ptr) (DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);

	if (requestedType != DF_DATA_TEXT) return DF_FALSE;

	if (df_plat->unixClipboard == NULL || df_plat->unixClipboard->length == 0) {
		data->length = 0;
		data->type = DF_DATA_NONE;
		return DF_FALSE;
	}

	data->length = df_plat->unixClipboard->length;
	data->type = DF_DATA_TEXT;

	if (buffer == NULL) return DF_TRUE;

	if (df_plat->unixClipboard->length > capacity) return DF_FALSE;

	DF_MEMCPY(buffer, df_plat->unixClipboard->data, df_plat->unixClipboard->length);
	data->data = (const char*)buffer;

	return DF_TRUE;
}

DF_Bool DF_FUNC(df_write_clipboard) (const DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);

	/* compositor does not support wl_data_device_manager
		clients cannot read rgfw's clipboard
	*/
	if (df_plat->data_device_manager == NULL) return DF_FALSE;
	// clear the clipboard
	if (df_plat->unixClipboard) {
		DF_FREE(df_plat->unixClipboard);
		df_plat->unixClipboard = NULL;
	}

	// set the contents
	df_plat->unixClipboard = (DF_DataTransfer*)DF_ALLOC(sizeof(DF_DataTransfer) + data->length);
	DF_ASSERT(df_plat->unixClipboard!= NULL);

	size_t length = data->length;
	if (data->data[length - 1] != '\0') length += 1;

	char* data_ptr = &((char*)(void*)df_plat->unixClipboard)[sizeof(DF_DataTransfer) - 1];
	DF_MEMCPY(data_ptr, data->data, data->length);
	data_ptr[length - 1] = '\0';

	df_plat->unixClipboard->data = data_ptr;
	df_plat->unixClipboard->type = DF_DATA_TEXT;
	df_plat->unixClipboard->length = length;

	// means we already wrote to the clipboard
	// so destroy it to create a new one
	DF_Window* win = df_plat->kbOwner;

	if (win->src.data_source != NULL) {
		wl_data_source_destroy(win->src.data_source);
		win->src.data_source = NULL;
	}

	// advertise to other clients that we offer text
	win->src.data_source = wl_data_device_manager_create_data_source(df_plat->data_device_manager);

	// basic error checking
	if (win->src.data_source == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_CLIPBOARD, "Could not create clipboard data source");
		return DF_FALSE;
	}

	// needed df_do_nothing because wayland will call the functions
	// if not set they are random data that lead to a crash
	static const struct wl_data_source_listener data_source_listener = {
		.target = (void (*)(void *, struct wl_data_source *, const char *))&df_do_nothing,
		.action = (void (*)(void *, struct wl_data_source *, u32))&df_do_nothing,
		.dnd_drop_performed = (void (*)(void *, struct wl_data_source *))&df_do_nothing,
		.dnd_finished = (void (*)(void *, struct wl_data_source *))&df_do_nothing,
		.send = df_wl_data_source_send,
		.cancelled = df_wl_data_source_cancelled
	};

	wl_data_source_add_listener(win->src.data_source, &data_source_listener, df_plat);
	wl_data_source_offer(win->src.data_source , "text/plain;charset=utf-8");

	return DF_TRUE;
}

DF_Bool DF_FUNC(df_window_is_hidden) (DF_Window* win) {
	DF_ASSERT(win != NULL);
    return DF_FALSE;
}

DF_Bool DF_FUNC(df_window_is_minimized) (DF_Window* win) {
	DF_ASSERT(win != NULL);
    return win->src.minimized;
}

DF_Bool DF_FUNC(df_window_is_maximized) (DF_Window* win) {
	DF_ASSERT(win != NULL);
	return win->src.maximized;
}

void DF_FUNC(df_poll_monitors) (void) {
	df_plat->monitors.primary = df_plat->monitors.list.head;
}

void DF_FUNC(df_monitor_node_free) (DF_MonitorNode* node) {
	DF_ASSERT(node);

	if (node->output) {
		wl_output_destroy(node->output);
	}

	if (node->xdg_output) {
		zxdg_output_v1_destroy(node->xdg_output);
	}

	if (node->modes) {
		DF_FREE(node->modes);
		node->modeCount = 0;
	}
}

DF_Bool DF_FUNC(df_monitor_get_workarea) (DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) {
	DF_ASSERT(monitor != NULL);
	/* NOTE: Wayland has no way to get the actual workarea as far as I'm aware :( */
	if (x) *x = monitor->x;
	if (y) *y = monitor->y;
	if (width) *width = monitor->mode.w;
	if (height) *height = monitor->mode.h;
	return DF_TRUE;
}

size_t DF_FUNC(df_monitor_get_modes_ptr) (DF_Monitor* monitor, DF_MonitorMode** modes) {
	DF_ASSERT(monitor != NULL);
	if (modes) {
		DF_MEMCPY((*modes), monitor->node->modes, monitor->node->modeCount * sizeof(DF_MonitorMode));
	}

	return monitor->node->modeCount;
}

size_t DF_FUNC(df_monitor_get_gamma_ramp_ptr) (DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	DF_UNUSED(monitor); DF_UNUSED(ramp);
	return 0;
}

DF_Bool DF_FUNC(df_monitor_set_gamma_ramp) (DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	DF_UNUSED(monitor); DF_UNUSED(ramp);
	return DF_FALSE;
}

DF_Bool DF_FUNC(df_monitor_request_mode) (DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) {
	DF_ASSERT(mon != NULL);
	for (size_t i = 0; i < mon->node->modeCount; i++) {
		if (df_monitor_mode_compare(mode, &mon->node->modes[i], request) == DF_FALSE) {
			continue;
		}

		df_monitor_set_mode(mon, &mon->node->modes[i]);
		return DF_TRUE;
	}

	return DF_FALSE;
}

DF_Bool DF_FUNC(df_monitor_set_mode) (DF_Monitor* mon, DF_MonitorMode* mode) {
	DF_ASSERT(mon != NULL);
	mon->mode = *mode;
	return DF_FALSE;
}

DF_Monitor* DF_FUNC(df_window_get_monitor) (DF_Window* win) {
	DF_ASSERT(win);
	if (win->src.active_monitor == NULL) {
		/* TODO: fix race condition [probably a problem with wayland] */
		return df_get_primary_monitor();
	}

	return &win->src.active_monitor->mon;
}

#ifdef DF_OPENGL
DF_Bool DF_FUNC(df_extension_supported_platform_open_gl) (const char * extension, size_t len) { return df_extension_supported_platform_egl(extension, len); }
df_proc DF_FUNC(df_get_proc_address_open_gl) (const char* procname) { return df_get_proc_address_egl(procname); }


DF_Bool DF_FUNC(df_create_context_ptr_open_gl)(DF_GlContext* ctx, DF_GlHints* hints) {
	DF_Bool out = df_create_context_ptr_egl(&ctx->egl, hints);
	return out;
}
void DF_FUNC(df_delete_context_ptr_open_gl) (DF_GlContext* ctx) { df_delete_context_ptr_egl(&ctx->egl); }
DF_Bool DF_FUNC(df_window_set_context_open_gl) (DF_Window* win, DF_GlContext* context) {
	DF_ASSERT(win);
	if (context == NULL && win->src.ctx.native != NULL) {
		df_window_set_context_egl(win, 0);
		win->src.ctx.native = NULL;
		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL window surface freed");
		return DF_TRUE;
	}

	win->src.ctx.native = context;
	win->src.gfxType = df_gfx_native_open_gl;
	if (df_window_set_context_egl(win, &context->egl) == DF_FALSE) return DF_FALSE;

	df_window_swap_interval_open_gl(win, 0);
	return DF_TRUE;
}

void* DF_FUNC(df_window_get_surface_open_gl) (DF_Window* win) { return df_window_get_surface_egl(win); }
void DF_FUNC(df_window_make_current_context_open_gl) (DF_Window* win) { df_window_make_current_context_egl(win); }
void* DF_FUNC(df_get_current_context_open_gl) (void) { return df_get_current_context_egl(); }
void* DF_FUNC(df_get_current_surface_open_gl) (void) { return df_get_current_surface_egl(); }
void DF_FUNC(df_window_swap_buffers_open_gl) (DF_Window* win) { df_window_swap_buffers_egl(win); }
void DF_FUNC(df_window_swap_interval_open_gl) (DF_Window* win, i32 swapInterval) { df_window_swap_interval_egl(win, swapInterval); }
#endif /* DF_OPENGL */

void DF_FUNC(df_window_close_platform)(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_WINDOW, "a window was freed");

	/* drop stale owners so a later pointer or keyboard event does not
	   dereference a freed window */
	if (df_plat->mouseOwner == win) df_plat->mouseOwner = NULL;
	if (df_plat->kbOwner == win) df_plat->kbOwner = NULL;

	if (win->src.decorFrame != NULL) {
		/* libdecor owns the xdg_surface and xdg_toplevel of the frame */
		df_plat->libdecor_frame_unref(win->src.decorFrame);
		win->src.decorFrame = NULL;
		win->src.xdg_surface = NULL;
		win->src.xdg_toplevel = NULL;
	}

	if (win->src.decoration) {
		zxdg_toplevel_decoration_v1_destroy(win->src.decoration);
	}

	if (win->src.xdg_toplevel) {
		xdg_toplevel_destroy(win->src.xdg_toplevel);
	}

	wl_surface_destroy(win->src.custom_cursor_surface);

	if (win->src.locked_pointer) {
		zwp_locked_pointer_v1_destroy(win->src.locked_pointer);
	}

	if (win->src.icon) {
		xdg_toplevel_icon_v1_destroy(win->src.icon);
	}

	if (win->src.xdg_surface) {
		xdg_surface_destroy(win->src.xdg_surface);
	}

	wl_surface_destroy(win->src.surface);
}

#ifdef DF_WEBGPU
WGPUSurface DF_FUNC(df_window_create_surface_web_gpu) (DF_Window* window, WGPUInstance instance) {
	WGPUSurfaceDescriptor surfaceDesc = {0};
	WGPUSurfaceSourceWaylandSurface fromWl = {0};
	fromWl.chain.sType = WGPUSType_SurfaceSourceWaylandSurface;
	fromWl.display = df_plat->wl_display;
	fromWl.surface = window->src.surface;

	surfaceDesc.nextInChain = (WGPUChainedStruct*)&fromWl.chain;
	return wgpuInstanceCreateSurface(instance, &surfaceDesc);
}
#endif



#endif /* DF_WAYLAND */
/*
	End of Wayland defines
*/

/*

	Start of Windows defines


*/

#ifdef DF_WINDOWS
#ifndef OCR_NORMAL
#define OCR_NORMAL 32512
#define OCR_IBEAM 32513
#define OCR_WAIT 32514
#define OCR_CROSS 32515
#define OCR_UP 32516
#define OCR_SIZENWSE 32642
#define OCR_SIZENESW 32643
#define OCR_SIZEWE 32644
#define OCR_SIZENS 32645
#define OCR_SIZEALL 32646
#define OCR_NO 32648
#define OCR_HAND 32649
#define OCR_APPSTARTING 32650
#endif

#include <windowsx.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <wchar.h>
#include <locale.h>
#include <winuser.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED       0x02E0
#endif

#define df_load_library(x, lib) if (x == NULL) { x = LoadLibraryA(lib); DF_ASSERT(x != NULL); }
#define df_proc_def(proc, name) if (name##SRC == NULL && proc != NULL) { \
                                        name##SRC = (PFN_##name)(df_proc)GetProcAddress((proc), (#name)); \
                                        DF_ASSERT(name##SRC != NULL); \
                                    }

HMODULE df_shcore_dll = NULL;
typedef HRESULT (WINAPI *PFN_GetDpiForMonitor)(HMONITOR,MONITOR_DPI_TYPE,UINT*,UINT*);
PFN_GetDpiForMonitor GetDpiForMonitorSRC = NULL;
#define GetDpiForMonitor GetDpiForMonitorSRC

HMODULE df_winmm_dll = NULL;
typedef u32 (WINAPI * PFN_timeBeginPeriod)(u32);
typedef PFN_timeBeginPeriod PFN_timeEndPeriod;
PFN_timeBeginPeriod timeBeginPeriodSRC, timeEndPeriodSRC;
#define timeBeginPeriod timeBeginPeriodSRC
#define timeEndPeriod timeEndPeriodSRC

HMODULE df_dwm_dll = NULL;
typedef struct { DWORD dwFlags; int fEnable; HRGN hRgnBlur; int fTransitionOnMaximized;} df_dwm_blurbehind;
typedef HRESULT (WINAPI * PFN_DwmEnableBlurBehindWindow)(HWND, const df_dwm_blurbehind*);
PFN_DwmEnableBlurBehindWindow DwmEnableBlurBehindWindowSRC = NULL;

typedef HRESULT (WINAPI * PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
PFN_DwmSetWindowAttribute DwmSetWindowAttributeSRC = NULL;



/* effective chrome mask: the stored mask minus the elements a
   resize-locked window must not offer (sizing frame, maximize) */
DF_Chrome df_winapi_effective_chrome(DF_Window* win, DF_WindowFlags flags);
DF_Chrome df_winapi_effective_chrome(DF_Window* win, DF_WindowFlags flags) {
	DF_Chrome chrome = win->internal.chrome;
	if (flags & DF_WINDOW_NO_RESIZE)
		chrome = (DF_Chrome)(chrome & (u32)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));
	return chrome;
}

DWORD df_winapi_window_get_style(DF_Window* win, DF_WindowFlags flags);
DWORD df_winapi_window_get_style(DF_Window* win, DF_WindowFlags flags) {
    DWORD style = WS_CLIPSIBLINGS | WS_CLIPCHILDREN;

    if ((flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE)) {
        style |= WS_POPUP;
    } else {
        DF_Chrome chrome = df_winapi_effective_chrome(win, flags);
        if ((chrome & DF_CHROME_DECOR) == 0) {
            /* fully chromeless */
            style |= WS_POPUP;
        } else {
            if (chrome & DF_CHROME_CAPTION)   style |= WS_CAPTION;
            if (chrome & DF_CHROME_FRAME)     style |= WS_THICKFRAME;
            if (chrome & DF_CHROME_MINIMIZE)  style |= WS_MINIMIZEBOX;
            if (chrome & DF_CHROME_MAXIMIZE)  style |= WS_MAXIMIZEBOX;
            if (chrome & DF_CHROME_CLOSE)     style |= WS_SYSMENU;
        }
    }

    return style;
}

DWORD df_winapi_window_get_ex_style(DF_Window* win, DF_WindowFlags flags);
DWORD df_winapi_window_get_ex_style(DF_Window* win, DF_WindowFlags flags) {
    DWORD style = 0;
    DF_Chrome chrome = df_winapi_effective_chrome(win, flags);

    /* a window without the taskbar chrome bit becomes a tool window:
       no taskbar button and no alt-tab entry */
    if (chrome & DF_CHROME_TASKBAR)
        style |= WS_EX_APPWINDOW;
    else
        style |= WS_EX_TOOLWINDOW;

    if (flags & DF_WINDOW_FULLSCREEN_EXCLUSIVE || (flags & DF_WINDOW_FLOATING || df_window_is_floating(win))) {
        style |= WS_EX_TOPMOST;
	}

    return style;
}

i32 df_create_utf8_from_wide_string_win32(const WCHAR* source, char* out, size_t max);
i32 df_create_utf8_from_wide_string_win32(const WCHAR* source, char* output, size_t max) {
	DF_ASSERT(source != NULL);

	i32 size = WideCharToMultiByte(CP_UTF8, 0, source, -1, NULL, 0, NULL, NULL);
	if (!size) {
		return DF_FALSE;
	}

    if (output == NULL || max == 0) {
        return size;
	}

	if ((size_t)size > max)
		size = (i32)max;

	if (!WideCharToMultiByte(CP_UTF8, 0, source, -1, output, size, NULL, NULL)) {
		return DF_FALSE;
	}

	return size;
}

#ifdef DF_OPENGL
#define WGL_ACCELERATION_ARB             0x2003
#define WGL_FULL_ACCELERATION_ARB        0x2027
#define WGL_DRAW_TO_WINDOW_ARB           0x2001
#define WGL_PIXEL_TYPE_ARB               0x2013
#define WGL_TYPE_RGBA_ARB                0x202b
#define WGL_SUPPORT_OPENGL_ARB           0x2010
#define WGL_COLOR_BITS_ARB               0x2014
#define WGL_DOUBLE_BUFFER_ARB            0x2011
#define WGL_ALPHA_BITS_ARB               0x201b
#define WGL_DEPTH_BITS_ARB               0x2022
#define WGL_STENCIL_BITS_ARB             0x2023
#define WGL_STEREO_ARB                  0x2012
#define WGL_AUX_BUFFERS_ARB              0x2024
#define WGL_RED_BITS_ARB                 0x2015
#define WGL_GREEN_BITS_ARB               0x2017
#define WGL_BLUE_BITS_ARB                0x2019
#define WGL_ACCUM_RED_BITS_ARB           0x201e
#define WGL_ACCUM_GREEN_BITS_ARB         0x201f
#define WGL_ACCUM_BLUE_BITS_ARB          0x2020
#define WGL_ACCUM_ALPHA_BITS_ARB         0x2021
#define WGL_COLORSPACE_SRGB_EXT          0x3089
#define WGL_SAMPLE_BUFFERS_ARB           0x2041
#define WGL_SAMPLES_ARB                  0x2042
#define WGL_CONTEXT_OPENGL_NO_ERROR_ARB  0x31b3
#define WGL_CONTEXT_RELEASE_BEHAVIOR_ARB         0x2097
#define WGL_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB    0x0000
#define WGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB   0x2098
#define WGL_CONTEXT_FLAGS_ARB            0x2094
#define WGL_ACCESS_READ_WRITE_NV         0x00000001
#define WGL_CONTEXT_ES_PROFILE_BIT_EXT   0x00000004
#define WGL_CONTEXT_PROFILE_MASK_ARB               0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB            0x00000001
#define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB   0x00000002
#define WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 0x00000002
#define WGL_CONTEXT_MAJOR_VERSION_ARB               0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB               0x2092
#define WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB             0x20A9
#define WGL_CONTEXT_RELEASE_BEHAVIOR_ARB 0x2097
#define WGL_CONTEXT_DEBUG_BIT_ARB 0x00000001
#define WGL_CONTEXT_ROBUST_ACCESS_BIT_ARB 0x00000004

typedef int (*df_wgl_get_swap_interval_ext_proc)(void);
typedef HGLRC (WINAPI *df_wgl_create_context_attribs_arb_proc)(HDC hdc, HGLRC hglrc, const int *attribList);
typedef HGLRC(WINAPI* df_wgl_create_context_proc)(HDC);
typedef BOOL(WINAPI* df_wgl_delete_context_proc)(HGLRC);
typedef PROC(WINAPI* df_wgl_get_proc_address_proc)(LPCSTR);
typedef BOOL(WINAPI* df_wgl_make_current_proc)(HDC, HGLRC);
typedef HGLRC(WINAPI* df_wgl_get_current_context_proc)(void);
typedef HDC(WINAPI* df_wgl_get_current_dc_proc)(void);
typedef BOOL(WINAPI* df_wgl_share_lists_proc)(HGLRC, HGLRC);
typedef HRESULT (APIENTRY* df_wgl_choose_pixel_format_arb_proc)(HDC hdc, const int* piAttribIList, const FLOAT* pfAttribFList, UINT nMaxFormats, int* piFormats, UINT* nNumFormats);
typedef BOOL(APIENTRY* df_wgl_swap_interval_ext_proc)(int interval);

df_wgl_create_context_proc df_wgl_create_context;
df_wgl_delete_context_proc  df_wgl_delete_context;
df_wgl_make_current_proc  df_wgl_make_current;
df_wgl_get_current_dc_proc  df_wgl_get_current_dc;
df_wgl_get_current_context_proc  df_wgl_get_current_context;
df_wgl_share_lists_proc df_wgl_share_lists;
df_wgl_create_context_attribs_arb_proc df_wgl_create_context_attribs_arb;
df_wgl_get_swap_interval_ext_proc df_wgl_get_swap_interval_ext;
df_wgl_choose_pixel_format_arb_proc df_wgl_choose_pixel_format_arb;
df_wgl_swap_interval_ext_proc df_wgl_swap_interval_ext;

DF_Bool df_load_gl(void) {
	DF_ASSERT(df_plat && "A DF context must be initialized using df_init and/or set with df_set_info");
	if (df_plat->nativeGL_handle && df_plat->glGetProcAddress != NULL) {
		return DF_TRUE;
	}

	df_load_library(df_plat->nativeGL_handle, "opengl32.dll");
	df_plat->glGetProcAddress = (df_proc(*)(const char*))(df_proc)GetProcAddress((HMODULE)df_plat->nativeGL_handle, "wglGetProcAddress");
	DF_ASSERT(df_plat->glGetProcAddress);

	#define df_wgl_proc(var, type, sym) if (var == NULL) var = (type)df_get_proc_address_open_gl(sym);

	df_wgl_proc(df_wgl_create_context, df_wgl_create_context_proc, "wglCreateContext");
	df_wgl_proc(df_wgl_delete_context, df_wgl_delete_context_proc, "wglDeleteContext");
	df_wgl_proc(df_wgl_make_current, df_wgl_make_current_proc, "wglMakeCurrent");
	df_wgl_proc(df_wgl_get_current_dc, df_wgl_get_current_dc_proc, "wglGetCurrentDC");
	df_wgl_proc(df_wgl_get_current_context, df_wgl_get_current_context_proc, "wglGetCurrentContext");
	df_wgl_proc(df_wgl_share_lists, df_wgl_share_lists_proc, "wglShareLists");

	HWND dummyWin = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t*)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);
	HDC dummy_dc = GetDC(dummyWin);
	u32 pfd_flags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;

	PIXELFORMATDESCRIPTOR pfd = {sizeof(pfd), 1, pfd_flags, PFD_TYPE_RGBA, 32, 8, PFD_MAIN_PLANE, 32, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0, 32, 8, 0, PFD_MAIN_PLANE, 0, 0, 0, 0};

	int dummy_pixel_format = ChoosePixelFormat(dummy_dc, &pfd);
	SetPixelFormat(dummy_dc, dummy_pixel_format, &pfd);

	HGLRC dummy_context = df_wgl_create_context(dummy_dc);

	HGLRC cur = df_wgl_get_current_context();
	df_wgl_make_current(dummy_dc, dummy_context);

	df_wgl_proc(df_wgl_create_context_attribs_arb, df_wgl_create_context_attribs_arb_proc, "wglCreateContextAttribsARB");
	df_wgl_proc(df_wgl_choose_pixel_format_arb, df_wgl_choose_pixel_format_arb_proc, "wglChoosePixelFormatARB");
	df_wgl_proc(df_wgl_swap_interval_ext, df_wgl_swap_interval_ext_proc, "wglSwapIntervalEXT");

	#undef df_wgl_proc

    if (df_wgl_swap_interval_ext == NULL) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT,  "Failed to load swap interval function");
    }

	df_wgl_make_current(dummy_dc, cur);
	df_wgl_delete_context(dummy_context);
	ReleaseDC(dummyWin, dummy_dc);
	DestroyWindow(dummyWin);

	return DF_TRUE;
}

#endif
void* df_window_get_hwnd(DF_Window* win) { return win->src.window; }
void* df_window_get_hdc(DF_Window* win) { return win->src.hdc; }

void df_win32_make_window_transparent(DF_Window* win);
void df_win32_make_window_transparent(DF_Window* win) {
	if (!(win->internal.flags & DF_WINDOW_TRANSPARENT)) return;

	if (df_dwm_dll && DwmEnableBlurBehindWindowSRC != NULL) {
			df_dwm_blurbehind bb = {0, 0, 0, 0};
			bb.dwFlags = 0x1;
			bb.fEnable = true;
			bb.hRgnBlur = NULL;
			DwmEnableBlurBehindWindowSRC(win->src.window, &bb);

	} else {
		SetWindowLong(win->src.window, GWL_EXSTYLE, WS_EX_LAYERED);
		SetLayeredWindowAttributes(win->src.window, 0, 128,  LWA_ALPHA);
	}
}

DF_Bool df_win32_get_dark_mode_state(void);
DF_Bool df_win32_get_dark_mode_state(void) {
	u32 lightMode = 1;
#if (_WIN32_WINNT >= 0x0600)
	DWORD len = sizeof(lightMode);

	RegGetValueW(
		HKEY_CURRENT_USER,
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &lightMode, &len
	);
#endif

	return (lightMode == 0);
}

void df_win32_make_window_dark_mode(DF_Window* win, DF_Bool state);
void df_win32_make_window_dark_mode(DF_Window* win, DF_Bool state) {
	BOOL value = (state == DF_TRUE) ? true : false;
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
		default: break;
	}

	if (hWnd == df_plat->helperWindow) return DefWindowProcW(hWnd, message, wParam, lParam);

    DF_Window* win = (DF_Window*)GetPropW(hWnd, L"DF");
	if (win == NULL) return DefWindowProcW(hWnd, message, wParam, lParam);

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
			DF_Bool inFocus = DF_BOOL(LOWORD(wParam) != WA_INACTIVE);
			DF_WINDOW_FOCUS_CALLBACK(win, inFocus);

			return DefWindowProcW(hWnd, message, wParam, lParam);
		}
		case WM_MOVE:
			if (win->internal.captureMouse) {
				df_window_capture_mouse_platform(win, DF_TRUE);
			}

			DF_WINDOW_MOVED_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
			return 0;
		case WM_SIZE: {
			if (win->internal.captureMouse) {
				df_window_capture_mouse_platform(win, DF_TRUE);
			}

			DF_WINDOW_RESIZED_CALLBACK(win, LOWORD(lParam), HIWORD(lParam));
			df_window_check_mode(win);
			return 0;
		}
        case WM_MOUSEACTIVATE:         {
            if (HIWORD(lParam) == WM_LBUTTONDOWN) {
                if (LOWORD(lParam) != HTCLIENT)
                    win->src.actionFrame = DF_TRUE;
            }

            break;
        }
		case WM_CAPTURECHANGED:         {
            if (lParam == 0 && win->src.actionFrame) {
				df_window_capture_mouse_platform(win, win->internal.captureMouse);
                win->src.actionFrame = DF_FALSE;
            }

            break;
        }
		case WM_DPICHANGED: {
			const float scaleX = HIWORD(wParam) / (float) 96;
            const float scaleY = LOWORD(wParam) / (float) 96;

			df_scale_updated_callback(win, scaleX, scaleY);
			return DefWindowProcW(hWnd, message, wParam, lParam);
		}
		case WM_SIZING: {
			if (win->src.aspectRatioW == 0 && win->src.aspectRatioH == 0) {
				break;
			}

			RECT* area = (RECT*)lParam;
			i32 edge = (i32)wParam;

			double ratio = (double)win->src.aspectRatioW / (double) win->src.aspectRatioH;

			if (edge == WMSZ_LEFT  || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_RIGHT || edge == WMSZ_BOTTOMRIGHT) {
				area->bottom = area->top + (frame.bottom - frame.top) + (i32) (((area->right - area->left) - (frame.right - frame.left)) / ratio);
			} else if (edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) {
				area->top = area->bottom - (frame.bottom - frame.top) - (i32) (((area->right - area->left) - (frame.right - frame.left)) / ratio);
			} else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM) {
				area->right = area->left + (frame.right - frame.left) + (i32) (((area->bottom - area->top) - (frame.bottom - frame.top)) * ratio);
			}

			return true;
		}
		case WM_GETMINMAXINFO: {
			MINMAXINFO* mmi = (MINMAXINFO*) lParam;
			/* 0 means "unlimited" on both axes, so min==max==0 must not
			   count as a resize lock */
			DF_Bool resize = (win->src.minSizeW != 0 || win->src.minSizeH != 0) &&
				(win->src.minSizeW == win->src.maxSizeW) && (win->src.minSizeH == win->src.maxSizeH);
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
		#if(_WIN32_WINNT >= 0x0600)
		case WM_DWMCOMPOSITIONCHANGED:
		case WM_DWMCOLORIZATIONCOLORCHANGED:
			df_win32_make_window_transparent(win);
			break;
		#endif

		case WM_ENTERSIZEMOVE: {
			if (win->src.actionFrame)
				df_window_capture_mouse_platform(win, win->internal.captureMouse);

			#ifdef DF_ADVANCED_SMOOTH_RESIZE
				SetTimer(win->src.window, 1, USER_TIMER_MINIMUM, NULL); break;
			#endif
			break;
		}
        case WM_EXITSIZEMOVE: {
			if (win->src.actionFrame)
				df_window_capture_mouse_platform(win, win->internal.captureMouse);

			#ifdef DF_ADVANCED_SMOOTH_RESIZE
				KillTimer(win->src.window, 1); break;
			#endif
			break;
		}
        case WM_TIMER:
			DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
			break;

		case WM_NCLBUTTONDOWN: {
            /* workaround for half-second pause when starting to move window
                see: https://gamedev.net/forums/topic/672094-keeping-things-moving-during-win32-moveresize-events/5254386/
            */
            POINT point = { 0, 0 };
            if (SendMessage(win->src.window, WM_NCHITTEST, wParam, lParam) != HTCAPTION || GetCursorPos(&point) == false)
                break;

            ScreenToClient(win->src.window, &point);
            PostMessage(win->src.window, WM_MOUSEMOVE, 0, (u32)(point.x)|((u32)(point.y) << 16));
            break;
        }
		case WM_MOUSELEAVE:
			DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, DF_FALSE);
			break;

        case WM_CHAR:
        case WM_SYSCHAR: {
            if (wParam >= 0xd800 && wParam <= 0xdbff)
                win->src.highSurrogate = (WCHAR) wParam;
            else {
                u32 codepoint = 0;

                if (wParam >= 0xdc00 && wParam <= 0xdfff) {
                    if (win->src.highSurrogate) {
                        codepoint += (u32)((win->src.highSurrogate - 0xd800) << 10);
                        codepoint += (u32)((WCHAR) wParam - 0xdc00);
                        codepoint += 0x10000;
                    }
                }
                else
                    codepoint = (WCHAR) wParam;

                win->src.highSurrogate = 0;
				DF_KEY_CHAR_CALLBACK(win, (u32)codepoint);
            }

            return 0;
        }

        case WM_UNICHAR: {
            if (wParam == UNICODE_NOCHAR) {
                return true;
            }

			DF_KEY_CHAR_CALLBACK(win, (u32)wParam);
            return 0;
        }
		case WM_SYSKEYUP: case WM_KEYUP: {
			if (!(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG)) return DefWindowProcW(hWnd, message, wParam, lParam);
			i32 scancode = (HIWORD(lParam) & (KF_EXTENDED | 0xff));
			if (!(scancode & 0xff)) {
				scancode = (i32)MapVirtualKeyW((UINT)wParam, MAPVK_VK_TO_VSC);
			}
			/* wParam disambiguates E0-prefixed keys: the numpad
			   keys have distinct virtual-key codes, so these VKs
			   always mean the extended-key variant even when the
			   reported scancode lacks the extended bit (injected
			   input, or keybd_event with an explicit scan code) */
			switch (wParam) {
				case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN:
				case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END:
				case VK_PRIOR: case VK_NEXT: case VK_DIVIDE:
					scancode |= 0x100;
					break;
				default: break;
			}

			switch (scancode) {
				case 0x54: scancode = 0x137; break; /*  Alt+PrtS */
				case 0x146: scancode = 0x45; break; /* Ctrl+Pause */
				case 0x136: scancode = 0x36; break; /*  CJK IME sets the extended bit for right Shift */
				default: break;
			}

			DF_Key value = (u8)df_key_from_native((u32) scancode);
			if (value == DF_KEY_NULL && scancode && !(scancode & 0x100))
				value = (u8)df_key_from_native((u32)(scancode | 0x100));

			if (wParam == VK_CONTROL) {
				if (HIWORD(lParam) & KF_EXTENDED)
					value = DF_KEY_CONTROL_R;
				else value = DF_KEY_CONTROL_L;
			}

			DF_KEY_UPDATE_KEY_MODS(win, (GetKeyState(VK_CAPITAL) & 0x0001), (GetKeyState(VK_NUMLOCK) & 0x0001), (GetKeyState(VK_SCROLL) & 0x0001));
			DF_KEY_CALLBACK(win, value, win->internal.mod, DF_FALSE, DF_FALSE);
			break;
		}
		case WM_SYSKEYDOWN: case WM_KEYDOWN: {
			if (!(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG)) return DefWindowProcW(hWnd, message, wParam, lParam);
            i32 scancode = (HIWORD(lParam) & (KF_EXTENDED | 0xff));
			if (!(scancode & 0xff)) {
				scancode = (i32)MapVirtualKeyW((u32)wParam, MAPVK_VK_TO_VSC);
			}
			/* wParam disambiguates E0-prefixed keys: the numpad
			   keys have distinct virtual-key codes, so these VKs
			   always mean the extended-key variant even when the
			   reported scancode lacks the extended bit (injected
			   input, or keybd_event with an explicit scan code) */
			switch (wParam) {
				case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN:
				case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END:
				case VK_PRIOR: case VK_NEXT: case VK_DIVIDE:
					scancode |= 0x100;
					break;
				default: break;
			}

			switch (scancode) {
				case 0x54: scancode = 0x137; break; /*  Alt+PrtS */
				case 0x146: scancode = 0x45; break; /* Ctrl+Pause */
				case 0x136: scancode = 0x36; break; /*  CJK IME sets the extended bit for right Shift */
				default: break;
			}

			DF_Key value = (u8)df_key_from_native((u32) scancode);
			if (value == DF_KEY_NULL && scancode && !(scancode & 0x100))
				value = (u8)df_key_from_native((u32)(scancode | 0x100));

			if (wParam == VK_CONTROL) {
				if (HIWORD(lParam) & KF_EXTENDED)
					value = DF_KEY_CONTROL_R;
				else value = DF_KEY_CONTROL_L;
			}

			DF_Bool repeat = df_is_key_down(value);

			DF_KEY_UPDATE_KEY_MODS(win, (GetKeyState(VK_CAPITAL) & 0x0001), (GetKeyState(VK_NUMLOCK) & 0x0001), (GetKeyState(VK_SCROLL) & 0x0001));
			DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);
			break;
		}
		case WM_MOUSEMOVE: {
			if (win->internal.mouseInside == DF_FALSE) {
				DF_MOUSE_ICON_NOTIFY_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), DF_TRUE);
			}

			DF_MOUSE_ICON_MOTION_CALLBACK(win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
			break;
		}
		case WM_INPUT: {
			if (!(win->internal.rawMouse || df_plat->rawMouse)) return DefWindowProcW(hWnd, message, wParam, lParam);
			unsigned size = sizeof(RAWINPUT);
			static RAWINPUT raw;

			GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER));

			if (raw.header.dwType != RIM_TYPEMOUSE || (raw.data.mouse.lLastX == 0 && raw.data.mouse.lLastY == 0) )
				break;

			float vecX = 0.0f;
			float vecY = 0.0f;

			if (raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
				POINT pos = {0, 0};
				int width, height;

				if (raw.data.mouse.usFlags & MOUSE_VIRTUAL_DESKTOP) {
					pos.x += GetSystemMetrics(SM_XVIRTUALSCREEN);
					pos.y += GetSystemMetrics(SM_YVIRTUALSCREEN);
					width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
					height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
				}
				else {
					width = GetSystemMetrics(SM_CXSCREEN);
					height = GetSystemMetrics(SM_CYSCREEN);
				}

				pos.x += (int) (((float)raw.data.mouse.lLastX / 65535.f) * (float)width);
				pos.y += (int) (((float)raw.data.mouse.lLastY / 65535.f) * (float)height);
				ScreenToClient(win->src.window, &pos);

				vecX = (float)(pos.x - win->internal.lastMouseX);
				vecY = (float)(pos.y - win->internal.lastMouseY);
			} else {
				vecX = (float)(raw.data.mouse.lLastX);
				vecY = (float)(raw.data.mouse.lLastY);
			}

			df_raw_motion_callback(win, vecX, vecY);
			break;
		}
		case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: {
			DF_MouseButton value = 0;
			if (message == WM_XBUTTONDOWN)
				value = DF_MOUSE_MISC1 + (GET_XBUTTON_WPARAM(wParam) == XBUTTON2);
			else value = (message == WM_LBUTTONDOWN) ? (u8)DF_MOUSE_LEFT :
									 (message == WM_RBUTTONDOWN) ? (u8)DF_MOUSE_RIGHT : (u8)DF_MOUSE_MIDDLE;

			SetCapture(win->src.window);
			DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 1);
			break;
		}
		case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: {
			DF_MouseButton value = 0;
			if (message == WM_XBUTTONUP)
				value = DF_MOUSE_MISC1 + (GET_XBUTTON_WPARAM(wParam) == XBUTTON2);
			else value = (message == WM_LBUTTONUP) ? (u8)DF_MOUSE_LEFT :
									 (message == WM_RBUTTONUP) ? (u8)DF_MOUSE_RIGHT : (u8)DF_MOUSE_MIDDLE;

			DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 0);

			DF_MouseButton i = 0;
			for (i = DF_MOUSE_LEFT; i < DF_MOUSE_FINAL && df_is_mouse_down(i) == DF_FALSE; i += 1);
			if (i == DF_MOUSE_FINAL) ReleaseCapture();
			break;
		}
		case WM_MOUSEWHEEL: {
			float scrollY = (float)((i16) HIWORD(wParam) / (double) WHEEL_DELTA);
			DF_MOUSE_ICON_SCROLL_CALLBACK(win, 0.0f, scrollY);
			break;
		}
		case 0x020E: {/* WM_MOUSEHWHEEL */
			float scrollX = -(float)((i16) HIWORD(wParam) / (double) WHEEL_DELTA);
			DF_MOUSE_ICON_SCROLL_CALLBACK(win, scrollX, 0.0f);
			break;
		}
		case WM_DROPFILES: {
			HDROP drop = (HDROP) wParam;
			POINT pt;

			/* Move the mouse to the position of the drop */
			DragQueryPoint(drop, &pt);
			df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_MOVE, pt.x, pt.y);

			if (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP)) return DefWindowProcW(hWnd, message, wParam, lParam);
			size_t count = DragQueryFileW(drop, 0xffffffff, NULL, 0);

			u32 i;
			for (i = 0; i < count; i++) {
				UINT length = DragQueryFileW(drop, i, NULL, 0) + 1;
				if (length <= 1)
					continue;

				WCHAR* buffer = (WCHAR*)DF_ALLOC(sizeof(WCHAR) * length);
				DragQueryFileW(drop, i, buffer, length);

				i32 clength = df_create_utf8_from_wide_string_win32(buffer, NULL, 0);
				if (clength > 0) {
					char* cbuffer = (char*)DF_ALLOC((size_t)clength);
					if (df_create_utf8_from_wide_string_win32(buffer, cbuffer, (size_t)clength) != DF_FALSE) {
						df_data_drop_callback(win, cbuffer, (size_t)clength, DF_DATA_FILE);
					}
					DF_FREE(cbuffer);
				}

				DF_FREE(buffer);
			}

			DragFinish(drop);

			break;
		}
		default: break;
	}

	return DefWindowProcW(hWnd, message, wParam, lParam);
}

DF_Format df_native_format(void) { return DF_FORMAT_BGRA8; }

DF_Bool df_create_surface_ptr(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	DF_ASSERT(surface != NULL);
	surface->data = data;
	surface->w = w;
	surface->h = h;
	surface->format = format;

	BITMAPV5HEADER bi;
	ZeroMemory(&bi, sizeof(bi));
	bi.bV5Size = sizeof(bi);
	bi.bV5Width = (i32)w;
	bi.bV5Height = -((LONG) h);
	bi.bV5Planes = 1;
	bi.bV5BitCount = (format >= DF_FORMAT_RGBA8) ? 32 : 24;
	bi.bV5Compression = BI_RGB;

	surface->native.bitmap = CreateDIBSection(df_plat->root->src.hdc,
		(BITMAPINFO*) &bi, DIB_RGB_COLORS,
		(void**) &surface->native.bitmapBits,
		NULL, (DWORD) 0);

	surface->native.format = (format >= DF_FORMAT_RGBA8) ? (DF_Format) DF_FORMAT_BGRA8 : (DF_Format) DF_FORMAT_BGR8;

	if (surface->native.bitmap == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_BUFFER,  "Failed to create DIB section.");
		return DF_FALSE;
	}

	surface->native.hdcMem = CreateCompatibleDC(df_plat->root->src.hdc);
	SelectObject(surface->native.hdcMem, surface->native.bitmap);

	return DF_TRUE;
}

void df_surface_free_ptr(DF_Surface* surface) {
	DF_ASSERT(surface != NULL);

	DeleteDC(surface->native.hdcMem);
	DeleteObject(surface->native.bitmap);
}

void df_window_blit_surface(DF_Window* win, DF_Surface* surface) {
	/* DIB scanlines are padded to 4-byte (DWORD) boundaries, but
	   df_copy_image_data writes tightly packed rows. Copy row by row
	   at the real pitch or every row after the first is misaligned
	   (visible as diagonal shear/dither once w*channels is not a
	   multiple of 4). */
	i32 copy_h = DF_MIN(win->h, surface->h);
	i32 src_channels = (surface->format >= DF_FORMAT_RGBA8) ? 4 : 3;
	i32 dst_channels = (surface->native.format >= DF_FORMAT_RGBA8) ? 4 : 3;
	i32 pitch = ((surface->w * dst_channels * 8 + 31) / 32) * 4;
	for (i32 y = 0; y < copy_h; y++) {
		df_copy_image_data(surface->native.bitmapBits + (size_t)y * pitch,
		                   surface->w, 1, surface->native.format,
		                   surface->data + (size_t)y * surface->w * src_channels,
		                   surface->format, surface->convertFunc);
	}
	BitBlt(win->src.hdc, 0, 0, DF_MIN(win->w, surface->w), DF_MIN(win->h, surface->h), surface->native.hdcMem, 0, 0, SRCCOPY);
}

void df_window_set_raw_mouse_mode_platform(DF_Window* win, DF_Bool state) {
	DF_UNUSED(win);
	RAWINPUTDEVICE id = { 0x01, 0x02, 0, win->src.window };
	id.dwFlags = (state == DF_TRUE) ? 0 : RIDEV_REMOVE;

	RegisterRawInputDevices(&id, 1, sizeof(id));
}

void df_window_capture_mouse_platform(DF_Window* win, DF_Bool state) {
	if (state == DF_FALSE) {
		ClipCursor(NULL);
		return;
	}

	RECT clipRect;
	GetClientRect(win->src.window, &clipRect);
	ClientToScreen(win->src.window, (POINT*) &clipRect.left);
	ClientToScreen(win->src.window, (POINT*) &clipRect.right);
	ClipCursor(&clipRect);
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


i32 DF_INIT_PLATFORM(const char* className, DF_InitFlags flags) {
	DF_UNUSED(flags);
	#if (_WIN32_WINNT >= 0x0600)
		SetProcessDPIAware();
	#endif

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
	df_plat->wndClass.cbClsExtra = sizeof(DF_Window*);
    df_plat->wndClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	df_plat->wndClass.hIcon = (HICON)LoadImageA(df_plat->instance, "DF_ICON", IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
	if (df_plat->wndClass.hIcon == NULL)
		df_plat->wndClass.hIcon = (HICON)LoadImageA(NULL, (LPCSTR)IDI_APPLICATION, IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);

	RegisterClassW(&df_plat->wndClass);

	df_plat->helperWindow = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t*)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);

	u8 df_blk[] = { 0, 0, 0, 0 };
	df_plat->hiddenMouse = df_create_mouse(df_blk, 1, 1, DF_FORMAT_RGBA8);
    return 0;
}

DF_Window* df_create_window_platform(const char* name, DF_WindowFlags flags, DF_Window* win) {
	if (name[0] == 0) name = (char*) " ";
	win->src.hIconSmall = win->src.hIconBig = NULL;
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

	RECT rect = { 0, 0, win->w, win->h};
	DWORD style = df_winapi_window_get_style(win, flags);
	DWORD exStyle = df_winapi_window_get_ex_style(win, flags);
	AdjustWindowRectEx(&rect, style, false, exStyle);

	if (flags & DF_WINDOW_NO_POSITION)
		win->src.window = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t*)wide_name, window_style, CW_USEDEFAULT, 0, rect.right - rect.left, rect.bottom - rect.top, 0, 0, df_plat->instance, 0);
	else
		win->src.window = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t*)wide_name, window_style, win->x + rect.left, win->y + rect.top, rect.right - rect.left, rect.bottom - rect.top, 0, 0, df_plat->instance, 0);
	SetPropW(win->src.window, L"DF", win);
	df_window_resize(win, win->w, win->h); /* so WM_GETMINMAXINFO gets called again */

	if (flags & DF_WINDOW_ALLOW_DND) {
		win->internal.flags |= DF_WINDOW_ALLOW_DND;
		df_window_set_dnd(win, 1);
	}
	win->src.hdc = GetDC(win->src.window);

	df_win32_make_window_dark_mode(win, df_win32_get_dark_mode_state());
	df_win32_make_window_transparent(win);
	return win;
}

void df_window_set_border(DF_Window* win, DF_Bool border) {
	DF_ASSERT(win != NULL);
	if (border)
		win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
	else
		win->internal.chrome = (DF_Chrome)(win->internal.chrome & (u32)~DF_CHROME_DECOR);
	df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
	df_window_update_chrome(win);
}

void df_window_update_chrome(DF_Window* win) {
	DF_ASSERT(win != NULL && win->src.window != NULL);

	RECT rect;
    GetClientRect(win->src.window, &rect);

	/* replace only the decoration style bits; runtime state bits
	   (WS_VISIBLE, WS_MAXIMIZE, WS_MINIMIZE, scroll styles, ...) and
	   unrelated ex-style bits (WS_EX_LAYERED etc.) are preserved */
	const DWORD decorStyle = WS_POPUP | WS_CAPTION | WS_THICKFRAME |
		WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_BORDER |
		WS_DLGFRAME | WS_SIZEBOX;
	DWORD style = (GetWindowLong(win->src.window, GWL_STYLE) & ~decorStyle) |
		df_winapi_window_get_style(win, win->internal.flags);

	const DWORD decorExStyle = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW |
		WS_EX_TOPMOST;
	DWORD exStyle = (GetWindowLong(win->src.window, GWL_EXSTYLE) & ~decorExStyle) |
		df_winapi_window_get_ex_style(win, win->internal.flags);

	ClientToScreen(win->src.window, (POINT*) &rect.left);
    ClientToScreen(win->src.window, (POINT*) &rect.right);

	AdjustWindowRectEx(&rect, (DWORD)style, false, exStyle);
	SetWindowLong(win->src.window, GWL_STYLE, style);
	SetWindowLongW(win->src.window, GWL_STYLE, style);
	SetWindowLongW(win->src.window, GWL_EXSTYLE, exStyle);
    SetWindowPos(win->src.window, HWND_TOP, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER);
}

void df_window_set_dnd(DF_Window* win, DF_Bool allow) {
	df_set_bit(&win->internal.flags, DF_WINDOW_ALLOW_DND, allow);
	DragAcceptFiles(win->src.window, allow);
}

DF_Bool df_get_global_mouse(i32* x, i32* y) {
	POINT p;
	GetCursorPos(&p);
	if (x) *x = p.x;
	if (y) *y = p.y;
	return DF_TRUE;
}

void df_window_set_aspect_ratio(DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
	win->src.aspectRatioW = w;
	win->src.aspectRatioH = h;
}

void df_window_set_min_size(DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
	win->src.minSizeW = w;
	win->src.minSizeH = h;
}

void df_window_set_max_size(DF_Window* win, i32 w, i32 h) {
	DF_ASSERT(win != NULL);
	win->src.maxSizeW = w;
	win->src.maxSizeH = h;
}

void df_window_focus(DF_Window* win) {
	DF_ASSERT(win);
	SetForegroundWindow(win->src.window);
	SetFocus(win->src.window);
}

void df_window_raise(DF_Window* win) {
	DF_ASSERT(win);
	BringWindowToTop(win->src.window);
	SetWindowPos(win->src.window, HWND_TOP, win->x, win->y, win->w, win->h, SWP_NOSIZE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
}

void df_window_set_fullscreen_platform(DF_Window* win, DF_Bool fullscreen) { DF_UNUSED(win); DF_UNUSED(fullscreen); }

void df_window_maximize_platform(DF_Window* win) {
	DF_ASSERT(win != NULL);
	df_window_hide(win);
	ShowWindow(win->src.window, SW_MAXIMIZE);
}

void df_window_minimize_platform(DF_Window* win) {
	DF_ASSERT(win != NULL);
	ShowWindow(win->src.window, SW_MINIMIZE);
}

void df_window_set_floating(DF_Window* win, DF_Bool floating) {
    DF_ASSERT(win != NULL);
    if (floating) SetWindowPos(win->src.window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    else SetWindowPos(win->src.window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
}

void df_window_set_opacity(DF_Window* win, u8 opacity) {
	SetWindowLong(win->src.window, GWL_EXSTYLE, WS_EX_LAYERED);
	SetLayeredWindowAttributes(win->src.window, 0, opacity, LWA_ALPHA);
}

void df_window_restore_platform(DF_Window* win) { DF_UNUSED(win); }

DF_Bool df_window_is_floating(DF_Window* win) {
	return (GetWindowLongPtr(win->src.window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

void df_stop_check_events(void) {
	PostMessageW(df_plat->helperWindow, WM_NULL, 0, 0);
}

void df_wait_for_event(i32 waitMS) {
	MsgWaitForMultipleObjects(0, NULL, false, (DWORD)waitMS, QS_ALLINPUT);
}

DF_Key df_physical_to_mapped_key(DF_Key key) {
	if ((key >= DF_KEY_PAD_SLASH && key <= DF_KEY_PAD_RETURN) || (key >= DF_KEY_WORLD1 && key <= DF_KEY_WORLD2) || key == DF_KEY_DELETE || (key >= DF_KEY_SHIFT_L && key <= DF_KEY_SUPER_R) || (key >= DF_KEY_UP && key <= DF_KEY_PAGE_DOWN) || key == DF_KEY_NUM_LOCK || key == DF_KEY_PRINT_SCREEN || key == DF_KEY_PAUSE) return key;

    UINT vsc = df_key_to_native(key);
    UINT vk = MapVirtualKeyW(vsc, MAPVK_VSC_TO_VK);

	switch (vk) {
        case VK_BACK:   return DF_KEY_BACK_SPACE;
        case VK_TAB:    return DF_KEY_TAB;
        case VK_RETURN: return DF_KEY_RETURN;
        case VK_ESCAPE: return DF_KEY_ESCAPE;
        case VK_DELETE: return DF_KEY_DELETE;
        case VK_F1:  return DF_KEY_F1;
        case VK_F2:  return DF_KEY_F2;
        case VK_F3:  return DF_KEY_F3;
        case VK_F4:  return DF_KEY_F4;
        case VK_F5:  return DF_KEY_F5;
        case VK_F6:  return DF_KEY_F6;
        case VK_F7:  return DF_KEY_F7;
        case VK_F8:  return DF_KEY_F8;
        case VK_F9:  return DF_KEY_F9;
        case VK_F10: return DF_KEY_F10;
        case VK_F11: return DF_KEY_F11;
        case VK_F12: return DF_KEY_F12;
        case VK_F13: return DF_KEY_F13;
        case VK_F14: return DF_KEY_F14;
        case VK_F15: return DF_KEY_F15;
        case VK_F16: return DF_KEY_F16;
        case VK_F17: return DF_KEY_F17;
        case VK_F18: return DF_KEY_F18;
        case VK_F19: return DF_KEY_F19;
        case VK_F20: return DF_KEY_F20;
        case VK_F21: return DF_KEY_F21;
        case VK_F22: return DF_KEY_F22;
        case VK_F23: return DF_KEY_F23;
        case VK_F24: return DF_KEY_F24;
        case VK_LSHIFT:   return DF_KEY_SHIFT_L;
        case VK_RSHIFT:   return DF_KEY_SHIFT_R;
        case VK_LCONTROL: return DF_KEY_CONTROL_L;
        case VK_RCONTROL: return DF_KEY_CONTROL_R;
        case VK_LMENU:    return DF_KEY_ALT_L;
        case VK_RMENU:    return DF_KEY_ALT_R;
        case VK_LWIN:     return DF_KEY_SUPER_L;
        case VK_RWIN:     return DF_KEY_SUPER_R;
        case VK_CAPITAL:  return DF_KEY_CAPS_LOCK;
        case VK_NUMLOCK:  return DF_KEY_NUM_LOCK;
        case VK_SCROLL:   return DF_KEY_SCROLL_LOCK;
        case VK_UP:       return DF_KEY_UP;
        case VK_DOWN:     return DF_KEY_DOWN;
        case VK_LEFT:     return DF_KEY_LEFT;
        case VK_RIGHT:    return DF_KEY_RIGHT;
        case VK_HOME:     return DF_KEY_HOME;
        case VK_END:      return DF_KEY_END;
        case VK_PRIOR:    return DF_KEY_PAGE_UP;
        case VK_NEXT:     return DF_KEY_PAGE_DOWN;
        case VK_INSERT:   return DF_KEY_INSERT;
        case VK_APPS:     return DF_KEY_MENU;
        case VK_ADD:      return DF_KEY_PAD_PLUS;
        case VK_SUBTRACT: return DF_KEY_PAD_MINUS;
        case VK_MULTIPLY: return DF_KEY_PAD_MULTIPLY;
        case VK_DIVIDE:   return DF_KEY_PAD_SLASH;
        case VK_DECIMAL:  return DF_KEY_PAD_PERIOD;
        case VK_NUMPAD0: return DF_KEY_PAD0;
        case VK_NUMPAD1: return DF_KEY_PAD1;
        case VK_NUMPAD2: return DF_KEY_PAD2;
        case VK_NUMPAD3: return DF_KEY_PAD3;
        case VK_NUMPAD4: return DF_KEY_PAD4;
        case VK_NUMPAD5: return DF_KEY_PAD5;
        case VK_NUMPAD6: return DF_KEY_PAD6;
        case VK_NUMPAD7: return DF_KEY_PAD7;
        case VK_NUMPAD8: return DF_KEY_PAD8;
        case VK_NUMPAD9: return DF_KEY_PAD9;
        case VK_SNAPSHOT: return DF_KEY_PRINT_SCREEN;
        case VK_PAUSE:    return DF_KEY_PAUSE;
        default: break;
    }

	if ((key >= DF_KEY_F13 && key <= DF_KEY_F25) ||
		(key >= DF_KEY_WORLD1 && key <= DF_KEY_WORLD2) || key == DF_KEY_PAUSE
	) return key;

	HKL layout = GetKeyboardLayout(0);
	BYTE keyboardState[256];
	DF_MEMZERO(&keyboardState, sizeof(keyboardState));

	wchar_t charBuffer[4] = {0};
    int result = ToUnicodeEx(vk, vsc, keyboardState, charBuffer, 4, 0, layout);

	if (result > 0 && result <= 4 && charBuffer[0] < 127 &&
		charBuffer[0] >= 32) {
		return (DF_Key)charBuffer[0];
	}

	return DF_KEY_NULL;
}

DF_Bool df_window_fetch_size(DF_Window* win, i32* w, i32* h) {
    RECT area;
    GetClientRect(win->src.window, &area);

    win->w = area.right;
    win->h = area.bottom;

	return df_window_get_size(win, w, h);
}

void df_poll_events(void) {
	df_reset_prev_state();
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0u, 0u, PM_REMOVE)) {
		if (msg.message == WM_QUIT) {
			DF_Window* cur = df_plat->root;
			while (cur) {
				DF_Window* next = cur->next;
				DF_WINDOW_CLOSE_CALLBACK(cur);
				cur = next;
			}
		}

		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
}

DF_Bool df_window_is_hidden(DF_Window* win) {
	DF_ASSERT(win != NULL);
	return IsWindowVisible(win->src.window) == 0 && !df_window_is_minimized(win);
}

DF_Bool df_window_is_minimized(DF_Window* win) {
	DF_ASSERT(win != NULL);

	WINDOWPLACEMENT placement;
	DF_MEMZERO(&placement, sizeof(placement));
	GetWindowPlacement(win->src.window, &placement);
	return placement.showCmd == SW_SHOWMINIMIZED;
}

DF_Bool df_window_is_maximized(DF_Window* win) {
	DF_ASSERT(win != NULL);

	WINDOWPLACEMENT placement;
	DF_MEMZERO(&placement, sizeof(placement));
	GetWindowPlacement(win->src.window, &placement);
	return placement.showCmd == SW_SHOWMAXIMIZED || IsZoomed(win->src.window);
}

DF_Bool df_monitor_get_workarea(DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) {
	DF_ASSERT(monitor != NULL);
    MONITORINFOEX mi;
	mi.cbSize = sizeof(MONITORINFOEX);
	GetMonitorInfoA(monitor->node->hMonitor, (LPMONITORINFO)&mi);

    if (x) *x = mi.rcWork.left;
    if (y) *y = mi.rcWork.top;
    if (width) *width = mi.rcWork.right - mi.rcWork.left;
    if (height) *height = mi.rcWork.bottom - mi.rcWork.top;

	return DF_TRUE;
}

size_t df_monitor_get_gamma_ramp_ptr(DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
    WORD values[3][256];

    HDC dc = CreateDCW(L"DISPLAY", monitor->node->adapterName, NULL, NULL);
    GetDeviceGammaRamp(dc, values);
    DeleteDC(dc);

	if (ramp) {
	    memcpy(ramp->red,   values[0], sizeof(values[0]));
		memcpy(ramp->green, values[1], sizeof(values[1]));
	    memcpy(ramp->blue,  values[2], sizeof(values[2]));
	}

    return sizeof(values[0]) / sizeof(WORD);
}

DF_Bool df_monitor_set_gamma_ramp(DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
    WORD values[3][256];
    if (ramp->count != 256) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_X11, "Win32: Gamma ramp size must be 256");
        return DF_FALSE;
    }

    memcpy(values[0], ramp->red,   sizeof(values[0]));
    memcpy(values[1], ramp->green, sizeof(values[1]));
    memcpy(values[2], ramp->blue,  sizeof(values[2]));

    HDC dc = CreateDCW(L"DISPLAY", monitor->node->adapterName, NULL, NULL);
    SetDeviceGammaRamp(dc, values);
    DeleteDC(dc);
	return DF_TRUE;
}

BOOL CALLBACK df_win32_get_monitor_handle(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData);
BOOL CALLBACK df_win32_get_monitor_handle(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData) {
	DF_UNUSED(hMonitor);
	DF_UNUSED(hdcMonitor);
	DF_UNUSED(lprcMonitor);
	DF_UNUSED(dwData);

    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);

    if (GetMonitorInfoW(hMonitor, (MONITORINFO*) &mi)) {
		DF_MonitorNode* node = (DF_MonitorNode*)dwData;
        if (wcscmp(mi.szDevice, node->adapterName) == 0) {
            node->hMonitor = hMonitor;
		}
    }

	return true;
}

void df_win32_get_mode(DEVMODEW* dm, DF_MonitorMode* mode);
void df_win32_get_mode(DEVMODEW* dm, DF_MonitorMode* mode) {
	mode->w = (i32)dm->dmPelsWidth;
	mode->h = (i32)dm->dmPelsHeight;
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

size_t df_monitor_get_modes_ptr(DF_Monitor* monitor, DF_MonitorMode** modes) {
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
			for (i = 0; i < count;  i++) {
				if (df_monitor_mode_compare(&(*modes)[i], &mode, DF_MONITOR_ALL) == DF_TRUE) {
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

DF_Bool df_win32_init_monitor(DISPLAY_DEVICEW* adapter, DF_MonitorNode* node);
DF_Bool df_win32_init_monitor(DISPLAY_DEVICEW* adapter, DF_MonitorNode* node) {
	DEVMODEW dm;
	ZeroMemory(&dm, sizeof(dm));
	dm.dmSize = sizeof(dm);

	if (!EnumDisplaySettingsW(adapter->DeviceName, ENUM_CURRENT_SETTINGS, &dm)) {
		return DF_FALSE;
	}

	RECT rect;
	rect.left = (LONG)dm.dmPosition.x;
	rect.top = (LONG)dm.dmPosition.y;
	rect.right = (LONG)((LONG)dm.dmPosition.x + (LONG)dm.dmPelsWidth);
	rect.bottom = (LONG)((long)dm.dmPosition.y + (LONG)dm.dmPelsHeight);

	node->hMonitor = NULL;
	EnumDisplayMonitors(NULL, &rect, df_win32_get_monitor_handle, (LPARAM)node);

	if (node->hMonitor == NULL) return DF_FALSE;

	df_win32_get_mode(&dm, &node->mon.mode);

	MONITORINFOEXW monitorInfo;
	monitorInfo.cbSize = sizeof(MONITORINFOEXW);
	if (GetMonitorInfoW(node->hMonitor, (LPMONITORINFO)&monitorInfo) == false) {
		return DF_FALSE;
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
		u32 x, y;
		GetDpiForMonitor(node->hMonitor, MDT_EFFECTIVE_DPI, &x, &y);
		node->mon.scaleX = (float) (x) / (float) 96.0f;
		node->mon.scaleY = (float) (y) / (float) 96.0f;
		node->mon.pixelRatio = dpiX >= 192.0f ? 2.0f : 1.0f;
	}

	if (monitorInfo.dwFlags & MONITORINFOF_PRIMARY) {
		df_plat->monitors.primary = node;
	}
	
	return DF_TRUE;
}

void df_win32_create_monitor(DISPLAY_DEVICEW* adapter, DISPLAY_DEVICEW* dd);
void df_win32_create_monitor(DISPLAY_DEVICEW* adapter, DISPLAY_DEVICEW* dd) {
	DF_MonitorNode* prev = df_plat->monitors.list.cur;
	DF_MonitorNode* node = df_monitors_add(NULL);
	wcscpy(node->adapterName, adapter->DeviceName);

	if (df_win32_init_monitor(adapter, node) == DF_FALSE) {	
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_PLATFORM, "failed to create a monitor");
		df_monitors_remove(node, prev);
		return;
	}

	if (dd) {
		wcscpy(node->deviceName, dd->DeviceName);
		i32 size = df_create_utf8_from_wide_string_win32(dd->DeviceString, node->mon.name, sizeof(node->mon.name));
		node->mon.name[size - 1] = '\0';
	} else {
		i32 size = df_create_utf8_from_wide_string_win32(adapter->DeviceString, node->mon.name, sizeof(node->mon.name));
		node->mon.name[size - 1] = '\0';
	}

	df_monitor_callback(df_plat->root, &node->mon, DF_TRUE);
}

void df_poll_monitors(void) {
	for (DF_MonitorNode* node = df_plat->monitors.list.head; node; node = node->next) {
		node->disconnected = DF_TRUE;
	}

	/* loop through display adapters (GPU) */
	DISPLAY_DEVICEW adapter;
	DWORD adapterNum;
	for (adapterNum = 0; ; adapterNum++) {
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
		for (deviceNum = 0; ; deviceNum++) {
            ZeroMemory(&dd, sizeof(dd));
            dd.cb = sizeof(dd);

			if (!EnumDisplayDevicesW(adapter.DeviceName, deviceNum, &dd, 0))
				break;

			if (!(dd.StateFlags & DISPLAY_DEVICE_ACTIVE))
				continue;

			DF_MonitorNode* node;
			for (node = df_plat->monitors.list.head; node; node = node->next) {
				if (node->disconnected == DF_TRUE && wcscmp(node->deviceName, dd.DeviceName) == 0) {
					node->disconnected = DF_FALSE;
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
   			DF_MonitorNode* node;
			for (node = df_plat->monitors.list.head; node; node = node->next) {
				if (node->disconnected == DF_TRUE && wcscmp(node->adapterName, adapter.DeviceName) == 0) {
					node->disconnected = DF_FALSE;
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

void df_monitor_node_free(DF_MonitorNode* node) {
	DF_ASSERT(node);
}

DF_Monitor* df_window_get_monitor(DF_Window* win) {
	HMONITOR src = MonitorFromWindow(win->src.window, MONITOR_DEFAULTTOPRIMARY);
	DF_MonitorNode* node = df_plat->monitors.list.head;

	for (node = df_plat->monitors.list.head; node; node = node->next) {
		if (node->hMonitor == src) {
			return &node->mon;
		}
	}

	return df_get_primary_monitor();
}

DF_Bool df_monitor_set_mode(DF_Monitor* mon, DF_MonitorMode* mode) {
	DF_ASSERT(mon != NULL);
	DEVMODEW dm;
	ZeroMemory(&dm, sizeof(dm));
	dm.dmSize = sizeof(dm);

	dm.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT;
	dm.dmPelsWidth = (u32)mode->w;
	dm.dmPelsHeight = (u32)mode->h;

	dm.dmFields |= DM_DISPLAYFREQUENCY;
	dm.dmDisplayFrequency = (DWORD)mode->refreshRate;

	dm.dmFields |= DM_BITSPERPEL;
	dm.dmBitsPerPel = (DWORD)(mode->red + mode->green + mode->blue);

	if (ChangeDisplaySettingsExW(mon->node->adapterName, &dm, NULL, CDS_TEST, NULL) == DISP_CHANGE_SUCCESSFUL) {
		if (ChangeDisplaySettingsExW(mon->node->adapterName, &dm, NULL, CDS_UPDATEREGISTRY, NULL) == DISP_CHANGE_SUCCESSFUL) {
			df_win32_get_mode(&dm, &mon->mode);
			mon->mode = *mode;
			return DF_TRUE;
		}
		return DF_FALSE;
	} else return DF_FALSE;
}

DF_Bool df_monitor_request_mode(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) {
	DF_ASSERT(mon != NULL);
	HMONITOR src = mon->node->hMonitor;

	MONITORINFOEX  monitorInfo;
	monitorInfo.cbSize = sizeof(MONITORINFOEX);
	GetMonitorInfoA(src, (LPMONITORINFO)&monitorInfo);

	DEVMODEW dm;
	ZeroMemory(&dm, sizeof(dm));
	dm.dmSize = sizeof(dm);

	DWORD index = 0;

	for (;;) {
		if (EnumDisplaySettingsW(mon->node->adapterName, index, &dm) == 0) {
			break;
		}

		index += 1;

		if (request & DF_MONITOR_SCALE) {
			dm.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT;
			dm.dmPelsWidth = (u32)mode->w;
			dm.dmPelsHeight = (u32)mode->h;
		}

		if (request & DF_MONITOR_REFRESH) {
			dm.dmFields |= DM_DISPLAYFREQUENCY;
			dm.dmDisplayFrequency = (DWORD)mode->refreshRate;
		}

		if (request & DF_MONITOR_RGB) {
			dm.dmFields |= DM_BITSPERPEL;
			dm.dmBitsPerPel = (DWORD)(mode->red + mode->green + mode->blue);
		}

		if (ChangeDisplaySettingsExW(mon->node->adapterName, &dm, NULL, CDS_TEST, NULL) == DISP_CHANGE_SUCCESSFUL) {
			if (ChangeDisplaySettingsExW(mon->node->adapterName, &dm, NULL, CDS_UPDATEREGISTRY, NULL) == DISP_CHANGE_SUCCESSFUL) {
				df_win32_get_mode(&dm, &mon->mode);
				return DF_TRUE;
			}
			return DF_FALSE;
		}
	}

	return DF_FALSE;
}

HICON df_load_handle_image(u8* data, i32 w, i32 h, DF_Format format, BOOL icon);
HICON df_load_handle_image(u8* data, i32 w, i32 h, DF_Format format, BOOL icon) {
	BITMAPV5HEADER bi;
	ZeroMemory(&bi, sizeof(bi));
	bi.bV5Size = sizeof(bi);
	bi.bV5Width = (i32)w;
	bi.bV5Height = -((LONG) h);
	bi.bV5Planes = 1;
	bi.bV5BitCount = (WORD)32;
	bi.bV5Compression = BI_RGB;
	HDC dc = GetDC(NULL);
	u8* target = NULL;

	HBITMAP color = CreateDIBSection(dc,
		(BITMAPINFO*) &bi, DIB_RGB_COLORS, (void**) &target,
		NULL, (DWORD) 0);

	df_copy_image_data(target, w, h, DF_FORMAT_BGRA8, data, format, NULL);
    ReleaseDC(NULL, dc);

	HBITMAP mask = CreateBitmap((i32)w, (i32)h, 1, 1, NULL);

	ICONINFO ii;
	ZeroMemory(&ii, sizeof(ii));
	ii.fIcon = icon;
	ii.xHotspot = (u32)w / 2;
	ii.yHotspot = (u32)h / 2;
	ii.hbmMask = mask;
	ii.hbmColor = color;

	HICON handle = CreateIconIndirect(&ii);

	DeleteObject(color);
	DeleteObject(mask);

	return handle;
}

df_mouse* df_create_mouse_standard(DF_MouseIcon mouse) {
	u32 mouseIcon = 0;

    switch (mouse) {
		case DF_MOUSE_ICON_NORMAL: mouseIcon = OCR_NORMAL; break;
		case DF_MOUSE_ICON_ARROW: mouseIcon = OCR_NORMAL; break;
		case DF_MOUSE_ICON_IBEAM: mouseIcon = OCR_IBEAM; break;
		case DF_MOUSE_ICON_WAIT: mouseIcon = OCR_WAIT; break;
		case DF_MOUSE_ICON_CROSSHAIR: mouseIcon = OCR_CROSS; break;
		case DF_MOUSE_ICON_PROGRESS: mouseIcon = OCR_APPSTARTING; break;
		case DF_MOUSE_ICON_RESIZE_NWSE: mouseIcon = OCR_SIZENWSE; break;
		case DF_MOUSE_ICON_RESIZE_NESW: mouseIcon = OCR_SIZENESW; break;
		case DF_MOUSE_ICON_RESIZE_EW: mouseIcon = OCR_SIZEWE; break;
		case DF_MOUSE_ICON_RESIZE_NS: mouseIcon = OCR_SIZENS; break;
		case DF_MOUSE_ICON_RESIZE_ALL: mouseIcon = OCR_SIZEALL; break;
		case DF_MOUSE_ICON_NOT_ALLOWED: mouseIcon = OCR_NO; break;
		case DF_MOUSE_ICON_POINTING_HAND: mouseIcon = OCR_HAND; break;
		case DF_MOUSE_ICON_RESIZE_NW: mouseIcon = OCR_SIZENWSE; break;
		case DF_MOUSE_ICON_RESIZE_N: mouseIcon = OCR_SIZENS; break;
		case DF_MOUSE_ICON_RESIZE_NE: mouseIcon = OCR_SIZENESW; break;
		case DF_MOUSE_ICON_RESIZE_E: mouseIcon = OCR_SIZEWE; break;
		case DF_MOUSE_ICON_RESIZE_SE: mouseIcon = OCR_SIZENWSE; break;
		case DF_MOUSE_ICON_RESIZE_S: mouseIcon = OCR_SIZENS; break;
		case DF_MOUSE_ICON_RESIZE_SW: mouseIcon = OCR_SIZENESW; break;
		case DF_MOUSE_ICON_RESIZE_W: mouseIcon = OCR_SIZEWE; break;
		default: return NULL;
    }

	char* icon = MAKEINTRESOURCEA(mouseIcon);
	return LoadCursorA(NULL, icon);
}

df_mouse* df_create_mouse(u8* data, i32 w, i32 h, DF_Format format) {
	HCURSOR cursor = (HCURSOR) df_load_handle_image(data, w, h, format, false);
	return cursor;
}

DF_Bool df_window_set_mouse_platform(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win && mouse);
	SetClassLongPtrA(win->src.window, GCLP_HCURSOR, (LPARAM) mouse);
	SetCursor((HCURSOR)mouse);

	return DF_FALSE;
}

void df_free_mouse(df_mouse* mouse) {
	DF_ASSERT(mouse);
	DestroyCursor((HCURSOR)mouse);
}

void df_window_hide(DF_Window* win) {
	ShowWindow(win->src.window, SW_HIDE);
}

void df_window_show_platform(DF_Window* win) {
	if (!(win->internal.flags & DF_WINDOW_MAXIMIZE)) {
		ShowWindow(win->src.window, SW_RESTORE);
	}
}

void df_window_flash(DF_Window* win, DF_FlashRequest request) {
	if (df_window_is_in_focus(win) && request) {
		return;
	}

	FLASHWINFO desc;
	DF_MEMZERO(&desc, sizeof(desc));

    desc.cbSize = sizeof(desc);
    desc.hwnd = win->src.window;

    switch (request) {
		case DF_FLASH_CANCEL:
			desc.dwFlags = FLASHW_STOP;
			break;
		case DF_FLASH_BRIEFLY:
			desc.dwFlags = FLASHW_TRAY;
			desc.uCount = 1;
			break;
		case DF_FLASH_UNTIL_FOCUSED:
			desc.dwFlags = (FLASHW_TRAY | FLASHW_TIMERNOFG);
			break;
		default: break;
    }

    FlashWindowEx(&desc);
}

#define df_free_library(x) if (x != NULL) FreeLibrary(x); x = NULL;
void df_deinit_platform(void) {
	df_free_library(df_shcore_dll);

	if (df_winmm_dll) {
		if (timeEndPeriod) timeEndPeriod(1);
		df_free_library(df_winmm_dll);
	}

	if (df_plat->helperWindow)
		DestroyWindow(df_plat->helperWindow);

	if (df_plat->instance)
		UnregisterClassW(df_plat->wndClass.lpszClassName, df_plat->instance);

	if (df_plat->hiddenMouse)
	    df_free_mouse(df_plat->hiddenMouse);
}

void df_window_close_platform(DF_Window* win) {
	RemovePropW(win->src.window, L"DF");
	ReleaseDC(win->src.window, win->src.hdc); /*!< delete device context */
	DestroyWindow(win->src.window); /*!< delete window */

	if (win->src.hIconSmall) DestroyIcon(win->src.hIconSmall);
	if (win->src.hIconBig) DestroyIcon(win->src.hIconBig);
}

void df_window_move_platform(DF_Window* win, i32 x, i32 y) {
	SetWindowPos(win->src.window, HWND_TOP, x, y, 0, 0, SWP_NOSIZE);
}

void df_window_resize_platform(DF_Window* win, i32 w, i32 h) {
	if (win->internal.flags & DF_WINDOW_NO_RESIZE) {
		win->src.minSizeW = win->src.maxSizeW = w;
		win->src.minSizeH = win->src.maxSizeH = h;
	}

	RECT rect = { 0, 0, w, h};
	DWORD style = df_winapi_window_get_style(win, win->internal.flags);
	DWORD exStyle = df_winapi_window_get_ex_style(win, win->internal.flags);
	AdjustWindowRectEx(&rect, style, false, exStyle);
	SetWindowPos(win->src.window, HWND_TOP, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOMOVE | SWP_NOZORDER);
}

void df_window_set_name(DF_Window* win, const char* name) {
	DF_ASSERT(win != NULL);
	if (name == NULL) name = "\0";

	wchar_t wide_name[256];
	MultiByteToWideChar(CP_UTF8, 0, name, -1, wide_name, 256);
	SetWindowTextW(win->src.window, wide_name);
}

#ifndef DF_NO_PASSTHROUGH
void df_window_set_mouse_passthrough(DF_Window* win, DF_Bool passthrough) {
	DF_ASSERT(win != NULL);
	COLORREF key = 0;
	BYTE alpha = 0;
	DWORD flags = 0;
	i32 exStyle = GetWindowLongW(win->src.window, GWL_EXSTYLE);

	if (exStyle & WS_EX_LAYERED)
		GetLayeredWindowAttributes(win->src.window, &key, &alpha, &flags);

	if (passthrough)
		exStyle |= (WS_EX_TRANSPARENT | WS_EX_LAYERED);
	else {
		exStyle &= ~WS_EX_TRANSPARENT;
		if (exStyle & WS_EX_LAYERED && !(flags & LWA_ALPHA))
			exStyle &= ~WS_EX_LAYERED;
	}

	SetWindowLongW(win->src.window, GWL_EXSTYLE, exStyle);

	if (passthrough)
		SetLayeredWindowAttributes(win->src.window, key, alpha, flags);
}
#endif

DF_Bool df_window_set_icon_ex(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Icon type) {
	DF_ASSERT(win != NULL);
	#ifndef DF_WIN95
		if (win->src.hIconSmall && (type & DF_ICON_WINDOW)) DestroyIcon(win->src.hIconSmall);
		if (win->src.hIconBig && (type & DF_ICON_TASKBAR)) DestroyIcon(win->src.hIconBig);

		if (data == NULL) {
			HICON defaultIcon = LoadIcon(NULL, IDI_APPLICATION);
			if (type & DF_ICON_WINDOW)
				SendMessage(win->src.window, WM_SETICON, (WPARAM)ICON_SMALL, (LPARAM)defaultIcon);
			if (type & DF_ICON_TASKBAR)
				SendMessage(win->src.window, WM_SETICON, (WPARAM)ICON_BIG, (LPARAM)defaultIcon);
			return DF_TRUE;
		}

		if (type & DF_ICON_WINDOW) {
			win->src.hIconSmall = df_load_handle_image(data, w, h, format, true);
			SendMessage(win->src.window, WM_SETICON, (WPARAM)ICON_SMALL, (LPARAM)win->src.hIconSmall);
		}
		if (type & DF_ICON_TASKBAR) {
			win->src.hIconBig = df_load_handle_image(data, w, h, format, true);
			SendMessage(win->src.window, WM_SETICON, (WPARAM)ICON_BIG, (LPARAM)win->src.hIconBig);
		}
		return DF_TRUE;
	#else
		DF_UNUSED(img);
		DF_UNUSED(type);
		return DF_FALSE;
	#endif
}

DF_Bool df_read_clipboard_ptr(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);

	if (requestedType != DF_DATA_TEXT) return DF_FALSE;

	/* Open the clipboard */
	size_t retry = 0;
	BOOL isOpen = false;
	while (isOpen == false && retry < 3) {
		isOpen = OpenClipboard(NULL);
		retry += 1;
	}

	if (isOpen == false) return DF_FALSE;

	/* Get the clipboard data as a Unicode string */
	HANDLE hData = GetClipboardData(CF_UNICODETEXT);
	if (hData == NULL) {
		CloseClipboard();
		return DF_FALSE;
	}

	wchar_t* wstr = (wchar_t*) GlobalLock(hData);

	DF_Bool ret = DF_TRUE;

	i32 length = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
	if (length <= 0) return DF_FALSE;

	data->length = (size_t)length;
	data->type = DF_DATA_TEXT;

	if (buffer != NULL && capacity < data->length) {
		ret = DF_FALSE;
	} else if (buffer != NULL && data->length) {
		if (WideCharToMultiByte(CP_UTF8, 0, wstr, -1, (char*)buffer, length, NULL, NULL) <= 0) return DF_FALSE;
		data->data = (const char*)buffer;
	}

	/* Release the clipboard data */
	GlobalUnlock(hData);
	CloseClipboard();

	return ret;
}

DF_Bool df_write_clipboard(const DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);
	HANDLE object = GlobalAlloc(GMEM_MOVEABLE, data->length * sizeof(WCHAR));
	if (!object)
		return DF_FALSE;

	WCHAR* buffer = (WCHAR*) GlobalLock(object);
	if (!buffer) {
		GlobalFree(object);
		return DF_FALSE;
	}

	MultiByteToWideChar(CP_UTF8, 0, data->data, -1, buffer, (i32)data->length);
	GlobalUnlock(object);

	size_t retry = 0;
	BOOL isOpen = false;
	while (isOpen == false && retry < 3) {
		isOpen = OpenClipboard(NULL);
		retry += 1;
	}

	if (isOpen == false) {
		GlobalFree(object);
		return DF_FALSE;
	}

	EmptyClipboard();
	SetClipboardData(CF_UNICODETEXT, object);
	CloseClipboard();

	return DF_TRUE;
}

void df_window_move_mouse(DF_Window* win, i32 x, i32 y) {
	DF_ASSERT(win != NULL);
	win->internal.lastMouseX = x - win->x;
	win->internal.lastMouseY = y - win->y;
	SetCursorPos(x, y);
}

#ifdef DF_DIRECTX
i32 df_window_create_swap_chain_direct_x(DF_Window* win, IDXGIFactory* pFactory, IUnknown* pDevice, IDXGISwapChain** swapchain) {
    DF_ASSERT(win && pFactory && pDevice && swapchain);

	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	DF_MEMZERO(&swapChainDesc, sizeof(swapChainDesc));
    swapChainDesc.BufferCount = 2;
    swapChainDesc.BufferDesc.Width = win->w;
    swapChainDesc.BufferDesc.Height = win->h;
    swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.OutputWindow = (HWND)win->src.window;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.SampleDesc.Quality = 0;
    swapChainDesc.Windowed = true;
    swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
#ifdef __cplusplus
    HRESULT hr = pFactory->CreateSwapChain(pDevice, &swapChainDesc, swapchain);
#else
    HRESULT hr = pFactory->lpVtbl->CreateSwapChain(pFactory, (IUnknown*)pDevice, &swapChainDesc, swapchain);
#endif
    if (FAILED(hr)) {
        df_debug_callback(DF_DEBUG_ERROR, DF_ERR_DIRECT_X_CONTEXT,  "Failed to create DirectX swap chain!");
        return -2;
    }

    return 0;
}
#endif

#ifdef DF_OPENGL
DF_Bool df_extension_supported_platform_open_gl(const char * extension, size_t len) {
	const char* extensions = NULL;

    df_proc proc = df_get_proc_address_open_gl("wglGetExtensionsStringARB");
    df_proc proc2 = df_get_proc_address_open_gl("wglGetExtensionsStringEXT");

    if (proc)
        extensions = ((const char* (*)(HDC))proc)(df_wgl_get_current_dc());
    else if (proc2)
        extensions = ((const char*(*)(void))proc2)();
    return extensions != NULL && df_extension_supported_str(extensions, extension, len);
}

df_proc df_get_proc_address_open_gl(const char* procname) {
    df_proc proc = (df_proc)df_plat->glGetProcAddress(procname);
    if (proc)
        return proc;

    return (df_proc) GetProcAddress((HMODULE)df_plat->nativeGL_handle, procname);
}

DF_Bool df_create_context_ptr_open_gl(DF_GlContext* ctx, DF_GlHints* hints) {
	const char flushControl[] = "WGL_ARB_context_flush_control";
	const char noError[] = "WGL_ARB_create_context_no_error";
	const char robustness[] = "WGL_ARB_create_context_robustness";

	HWND dummyWindow = CreateWindowW(df_plat->wndClass.lpszClassName, (wchar_t*)NULL, 0, 0, 0, 0, 0, 0, 0, df_plat->instance, 0);
	HDC hdc = GetDC(dummyWindow);

	PIXELFORMATDESCRIPTOR pfd;
	pfd.nSize        = sizeof(PIXELFORMATDESCRIPTOR);
	pfd.nVersion     = 1;
	pfd.dwFlags      = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType   = PFD_TYPE_RGBA;
	pfd.iLayerType   = PFD_MAIN_PLANE;
	pfd.cColorBits   = (BYTE)(hints->red + hints->green + hints->blue + hints->alpha);
	pfd.cAlphaBits   = (BYTE)hints->alpha;
	pfd.cDepthBits   = (BYTE)hints->depth;
	pfd.cStencilBits = (BYTE)hints->stencil;
	pfd.cAuxBuffers  = (BYTE)hints->auxBuffers;
	if (hints->stereo) pfd.dwFlags |= PFD_STEREO;

	/* try to create the pixel format we want for OpenGL and then try to create an OpenGL context for the specified version */
	if (hints->renderer == DF_GL_SOFTWARE)
		pfd.dwFlags |= PFD_GENERIC_FORMAT | PFD_GENERIC_ACCELERATED;

	/* get pixel format, default to a basic pixel format */
	ctx->format = ChoosePixelFormat(hdc, &pfd);
	if (df_wgl_choose_pixel_format_arb != NULL) {
		i32 pixel_format_attribs[50];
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

		if(hints->sRGB) {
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
		else ctx->format = new_pixel_format;
	}


	PIXELFORMATDESCRIPTOR suggested;
	if (!DescribePixelFormat(hdc, ctx->format, sizeof(suggested), &suggested) ||
		!SetPixelFormat(hdc, ctx->format, &suggested))
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

	if (df_wgl_create_context_attribs_arb != NULL) {
		/* create OpenGL/WGL context for the specified version */
		i32 attribs[40];
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, attribs, 50);


		i32 mask = 0;
		switch (hints->profile) {
			case DF_GL_ES: mask |= WGL_CONTEXT_ES_PROFILE_BIT_EXT; break;
			case DF_GL_COMPATIBILITY: mask |= WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB; break;
			case DF_GL_FORWARD_COMPATIBILITY: mask |= WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB; break;
			case DF_GL_CORE: mask |= WGL_CONTEXT_CORE_PROFILE_BIT_ARB; break;
			default: mask |= WGL_CONTEXT_CORE_PROFILE_BIT_ARB; break;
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
				df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_RELEASE_BEHAVIOR_ARB, WGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB); /* WGL_CONTEXT_RELEASE_BEHAVIOR_ARB */
			} else if (hints->releaseBehavior == DF_GL_RELEASE_NONE) {
				df_attrib_stack_push_attribs(&stack, WGL_CONTEXT_RELEASE_BEHAVIOR_ARB, WGL_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB);
			}
		}

		i32 flags = 0;
		if (hints->debug) flags |= WGL_CONTEXT_DEBUG_BIT_ARB;
		if (hints->robustness && df_extension_supported_platform_open_gl(robustness, sizeof(robustness))) flags |= WGL_CONTEXT_ROBUST_ACCESS_BIT_ARB;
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
	return DF_TRUE;
}

DF_Bool df_window_set_context_open_gl(DF_Window* win, DF_GlContext* ctx) {
	DF_ASSERT(win);
	if (ctx == NULL && win->src.ctx.native != NULL) {
		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
		win->src.ctx.native = NULL;

		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL window surface freed");
		return DF_TRUE;
	}

	win->src.ctx.native = ctx;
	win->src.gfxType = df_gfx_native_open_gl;

	PIXELFORMATDESCRIPTOR suggested;
	if (!DescribePixelFormat(win->src.hdc, ctx->format, sizeof(suggested), &suggested) ||
		!SetPixelFormat(win->src.hdc, ctx->format, &suggested))
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

	if (df_wgl_make_current(win->src.hdc, win->src.ctx.native->ctx) == false) {
		/*
			Windows may fail to set the pixel format if the window was already created,
			this tries to make a new window as a fallback
		*/

		int length = GetWindowTextLengthW(win->src.window);
		char* name = NULL;
		if (length > 0) {
			WCHAR* buffer = (WCHAR*)DF_ALLOC(sizeof(WCHAR) * (size_t)(length));
			if (GetWindowTextW(win->src.window, buffer, length) > 0) {
				i32 clength = df_create_utf8_from_wide_string_win32(buffer, NULL, 0);
				if (clength > 0) {
					name = (char*)DF_ALLOC((size_t)clength + 1);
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

		df_window_close_platform(win);
		win = df_create_window_platform(name ? name : "", win->internal.flags, win);

		if (name) DF_FREE(name);

		win->src.ctx.native = ctx;
		win->src.gfxType = df_gfx_native_open_gl;

		if (!DescribePixelFormat(win->src.hdc, ctx->format, sizeof(suggested), &suggested) ||
			!SetPixelFormat(win->src.hdc, ctx->format, &suggested))
				df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set the WGL pixel format");

		if (df_wgl_make_current(win->src.hdc, win->src.ctx.native->ctx) == false) {
			df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "failed to create OpenGL surface.");
			return DF_FALSE;
		}
	}

	df_window_swap_interval_open_gl(win, 0);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");
	return DF_TRUE;
}

void df_delete_context_ptr_open_gl(DF_GlContext* ctx) {
	df_wgl_delete_context((HGLRC) ctx->ctx); /*!< delete OpenGL context */
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

void* df_window_get_surface_open_gl(DF_Window* win) { return win->src.hdc;  }

void df_window_make_current_context_open_gl(DF_Window* win) {
	if (win == NULL)
		df_wgl_make_current(NULL, NULL);
	else
		df_wgl_make_current(win->src.hdc, (HGLRC) win->src.ctx.native->ctx);
}
void* df_get_current_context_open_gl(void) {
	return df_wgl_get_current_context();
}

void* df_get_current_surface_open_gl(void) {
	return df_wgl_get_current_dc();
}

void df_window_swap_buffers_open_gl(DF_Window* win) {
	DF_ASSERT(win->src.ctx.native);
	SwapBuffers(win->src.hdc);
}

void df_window_swap_interval_open_gl(DF_Window* win, i32 swapInterval) {
	DF_ASSERT(win != NULL);
	void* ctx = df_get_current_context_open_gl();
	void* surf = df_get_current_surface_open_gl();
	if (ctx != win->src.ctx.native->ctx || surf != win->src.hdc)
		df_wgl_make_current(win->src.hdc, (HGLRC) win->src.ctx.native->ctx);

    if (df_wgl_swap_interval_ext == NULL || df_wgl_swap_interval_ext(swapInterval) == false)
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to set swap interval");

	if (ctx != win->src.ctx.native->ctx || surf != win->src.hdc)
		df_wgl_make_current((HDC)surf, (HGLRC)ctx);
}
#endif

#ifdef DF_WEBGPU
WGPUSurface df_window_create_surface_web_gpu(DF_Window* window, WGPUInstance instance) {
	WGPUSurfaceDescriptor surfaceDesc = {0};
	WGPUSurfaceSourceWindowsHWND fromHwnd = {0};
    fromHwnd.chain.sType = WGPUSType_SurfaceSourceWindowsHWND;
    fromHwnd.hwnd = window->src.window;

	fromHwnd.hinstance = df_plat->instance;

    surfaceDesc.nextInChain = (WGPUChainedStruct*)&fromHwnd.chain;
    return wgpuInstanceCreateSurface(instance, &surfaceDesc);
}
#endif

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

#include <CoreGraphics/CoreGraphics.h>
#include <ApplicationServices/ApplicationServices.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <mach/mach_time.h>

#include <Carbon/Carbon.h>

typedef TISInputSourceRef (*PFN_TISCopyCurrentKeyboardLayoutInputSource)(void);
PFN_TISCopyCurrentKeyboardLayoutInputSource TISCopyCurrentKeyboardLayoutInputSourceSrc;
#define TISCopyCurrentKeyboardLayoutInputSource TISCopyCurrentKeyboardLayoutInputSourceSrc

typedef CFDataRef (*PFN_TISGetInputSourceProperty)(TISInputSourceRef, CFStringRef);
PFN_TISGetInputSourceProperty TISGetInputSourcePropertySrc;
#define TISGetInputSourceProperty TISGetInputSourcePropertySrc

typedef u8 (*PFN_LMGetKbdType)(void);
PFN_LMGetKbdType LMGetKbdTypeSrc;
#define LMGetKbdType LMGetKbdTypeSrc

CFStringRef kTISPropertyUnicodeKeyLayoutDataSrc;

#define RSGL_NSPasteboardTypeURL "public.url"
#define RSGL_NSPasteboardTypeFileURL "public.file-url"
#define RSGL_NSPasteboardTypeString "public.utf8-plain-text"

#ifndef  __OBJC__
typedef CGRect NSRect;
typedef CGPoint NSPoint;
typedef CGSize NSSize;

typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef NSInteger NSModalResponse;

typedef enum NSRequestUserAttentionType {
	NSCriticalRequest = 0,
    NSInformationalRequest = 10
} NSRequestUserAttentionType;

typedef DF_ENUM(NSInteger, NSApplicationActivationPolicy) {
	NSApplicationActivationPolicyRegular,
	NSApplicationActivationPolicyAccessory,
	NSApplicationActivationPolicyProhibited
};

typedef DF_ENUM(NSUInteger, NSBackingStoreType) {
	NSBackingStoreRetained = 0,
		NSBackingStoreNonretained = 1,
		NSBackingStoreBuffered = 2
};

typedef DF_ENUM(NSUInteger, NSWindowStyleMask) {
	NSWindowStyleMaskBorderless = 0,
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
		NSWindowStyleMaskHUDWindow = 1 << 13
};

typedef DF_ENUM(NSUInteger, NSDragOperation) {
	NSDragOperationNone = 0,
		NSDragOperationCopy = 1,
		NSDragOperationLink = 2,
		NSDragOperationGeneric = 4,
		NSDragOperationPrivate = 8,
		NSDragOperationMove = 16,
		NSDragOperationDelete = 32,
		NSDragOperationEvery = (int)ULONG_MAX
};

typedef DF_ENUM(NSInteger, NSOpenGLContextParameter) {
	NSOpenGLContextParameterSwapInterval            = 222, /* 1 param.  0 -> Don't sync, 1 -> Sync to vertical retrace     */
		NSOpenGLContextParametectxaceOrder            = 235, /* 1 param.  1 -> Above Window (default), -1 -> Below Window    */
		NSOpenGLContextParametectxaceOpacity          = 236, /* 1 param.  1-> Surface is opaque (default), 0 -> non-opaque   */
		NSOpenGLContextParametectxaceBackingSize      = 304, /* 2 params.  Width/height of surface backing size              */
		NSOpenGLContextParameterReclaimResources        = 308, /* 0 params.                                                    */
		NSOpenGLContextParameterCurrentRendererID       = 309, /* 1 param.   Retrieves the current renderer ID                 */
		NSOpenGLContextParameterGPUVertexProcessing     = 310, /* 1 param.   Currently processing vertices with GPU (get)      */
		NSOpenGLContextParameterGPUFragmentProcessing   = 311, /* 1 param.   Currently processing fragments with GPU (get)     */
		NSOpenGLContextParameterHasDrawable             = 314, /* 1 param.   bool returned if drawable is attached          */
		NSOpenGLContextParameterMPSwapsInFlight         = 315, /* 1 param.   Max number of swaps queued by the MP GL engine    */

		NSOpenGLContextParameterSwapRectangle API_DEPRECATED("", macos(10.0, 10.14)) = 200, /* 4 params.  Set or get the swap rectangle {x, y, w, h} */
		NSOpenGLContextParameterSwapRectangleEnable API_DEPRECATED("", macos(10.0, 10.14)) = 201, /* Enable or disable the swap rectangle */
		NSOpenGLContextParameterRasterizationEnable API_DEPRECATED("", macos(10.0, 10.14)) = 221, /* Enable or disable all rasterization */
		NSOpenGLContextParameterStateValidation API_DEPRECATED("", macos(10.0, 10.14)) = 301, /* Validate state for multi-screen functionality */
		NSOpenGLContextParametectxaceSurfaceVolatile API_DEPRECATED("", macos(10.0, 10.14)) = 306, /* 1 param.   Surface volatile state */
};

typedef DF_ENUM(NSInteger, NSWindowButton) {
    NSWindowCloseButton            = 0,
    NSWindowMiniaturizeButton      = 1,
    NSWindowZoomButton             = 2,
    NSWindowToolbarButton          = 3,
    NSWindowDocumentIconButton     = 4,
    NSWindowDocumentVersionsButton = 6,
    NSWindowFullScreenButton       = 7,
};

#define NSTrackingMouseEnteredAndExited   0x01
#define NSTrackingMouseMoved              0x02
#define NSTrackingCursorUpdate            0x04
#define NSTrackingActiveWhenFirstResponder 0x10
#define NSTrackingActiveInKeyWindow       0x20
#define NSTrackingActiveInActiveApp       0x40
#define NSTrackingActiveAlways            0x80
#define NSTrackingAssumeInside            0x100
#define NSTrackingInVisibleRect           0x200
#define NSTrackingEnabledDuringMouseDrag  0x400
enum {
	NSOpenGLPFAAllRenderers =   1,	/* choose from all available renderers          */
	NSOpenGLPFATripleBuffer =   3,	/* choose a triple buffered pixel format        */
	NSOpenGLPFADoubleBuffer      =   5,	/* choose a double buffered pixel format        */
	NSOpenGLPFAAuxBuffers   =   7,	/* number of aux buffers                        */
	NSOpenGLPFAColorSize       =   8,	/* number of color buffer bits                  */
	NSOpenGLPFAAlphaSize  =  11,	/* number of alpha component bits               */
	NSOpenGLPFADepthSize   =  12,	/* number of depth buffer bits                  */
	NSOpenGLPFAStencilSize   =  13,	/* number of stencil buffer bits                */
	NSOpenGLPFAAccumSize       =  14,	/* number of accum buffer bits                  */
	NSOpenGLPFAMinimumPolicy   =  51,	/* never choose smaller buffers than requested  */
	NSOpenGLPFAMaximumPolicy =  52,	/* choose largest buffers of type requested     */
	NSOpenGLPFASampleBuffers     =  55,	/* number of multi sample buffers               */
	NSOpenGLPFASamples            =  56,	/* number of samples per multi sample buffer    */
	NSOpenGLPFAAuxDepthStencil     =  57,	/* each aux buffer has its own depth stencil    */
	NSOpenGLPFAColorFloat   =  58,	/* color buffers store floating point pixels    */
	NSOpenGLPFAMultisample   =  59,    /* choose multisampling                         */
	NSOpenGLPFASupersample    =  60,    /* choose supersampling                         */
	NSOpenGLPFASampleAlpha     =  61,    /* request alpha filtering                      */
	NSOpenGLPFARendererID       =  70,	/* request renderer by ID                       */
	NSOpenGLPFANoRecovery   =  72,	/* disable all failure recovery systems         */
	NSOpenGLPFAAccelerated      =  73,	/* choose a hardware accelerated renderer       */
	NSOpenGLPFAClosestPolicy   =  74,	/* choose the closest color buffer to request   */
	NSOpenGLPFABackingStore     =  76,	/* back buffer contents are valid after swap    */
	NSOpenGLPFAScreenMask     =  84,	/* bit mask of supported physical screens       */
	NSOpenGLPFAAllowOfflineRenderers  =  96,  /* allow use of offline renderers               */
	NSOpenGLPFAAcceleratedCompute   =  97,	/* choose a hardware accelerated compute device */
	NSOpenGLPFAOpenGLProfile      =  99,    /* specify an OpenGL Profile to use             */
	NSOpenGLProfileVersionLegacy     = 0x1000, /* The requested profile is a legacy (pre-OpenGL 3.0) profile. */
	NSOpenGLProfileVersion3_2Core    = 0x3200, /* The 3.2 Profile of OpenGL */
	NSOpenGLProfileVersion4_1Core  = 0x3200, /* The 4.1 profile of OpenGL */
	NSOpenGLPFAVirtualScreenCount      = 128,	/* number of virtual screens in this format     */
	NSOpenGLPFAStereo                 =   6,
	NSOpenGLPFAOffScreen             =  53,
	NSOpenGLPFAFullScreen           =  54,
	NSOpenGLPFASingleRenderer      =  71,
	NSOpenGLPFARobust                 =  75,
	NSOpenGLPFAMPSafe           =  78,
	NSOpenGLPFAWindow                 =  80,
	NSOpenGLPFAMultiScreen =    81,
	NSOpenGLPFACompliant   =   83,
	NSOpenGLPFAPixelBuffer            =  90,
	NSOpenGLPFARemotePixelBuffer =  91,
};

typedef DF_ENUM(NSUInteger, NSEventType) {        /* various types of events */
	NSEventTypeApplicationDefined = 15,
};
typedef NSUInteger NSEventMask;

typedef DF_ENUM(NSUInteger, NSEventModifierFlags) {
	NSEventModifierFlagCapsLock = 1 << 16,
	NSEventModifierFlagShift = 1 << 17,
	NSEventModifierFlagControl = 1 << 18,
	NSEventModifierFlagOption = 1 << 19,
	NSEventModifierFlagCommand = 1 << 20,
	NSEventModifierFlagNumericPad = 1 << 21
};

typedef DF_ENUM(NSUInteger, NSBitmapFormat) {
	NSBitmapFormatAlphaFirst = 1 << 0,       /* 0 means is alpha last (RGBA, CMYKA, etc.) */
		NSBitmapFormatAlphaNonpremultiplied = 1 << 1,       /* 0 means is premultiplied */
		NSBitmapFormatFloatingpointSamples = 1 << 2,  /* 0 is integer */

		NSBitmapFormatSixteenBitLittleEndian = (1 << 8),
		NSBitmapFormatThirtyTwoBitLittleEndian = (1 << 9),
		NSBitmapFormatSixteenBitBigEndian = (1 << 10),
		NSBitmapFormatThirtyTwoBitBigEndian = (1 << 11)
};

#else
#import <AppKit/AppKit.h>
#include <Foundation/Foundation.h>
#endif /* notdef __OBJC__ */

#ifdef __arm64__
	/* ARM just uses objc_msgSend */
#define abi_objc_msgSend_stret objc_msgSend
#define abi_objc_msgSend_fpret objc_msgSend
#else /* __i386__ */
	/* x86 just uses abi_objc_msgSend_fpret and (NSColor *)objc_msgSend_id respectively */
#define abi_objc_msgSend_stret objc_msgSend_stret
#define abi_objc_msgSend_fpret objc_msgSend_fpret
#endif

#define NSAlloc(nsclass) objc_msgSend_id((id)nsclass, sel_registerName("alloc"))
#define objc_msgSend_bool(x, y)			((BOOL (*)(id, SEL))objc_msgSend) ((id)(x), (SEL)y)
#define objc_msgSend_void(x, y)			((void (*)(id, SEL))objc_msgSend) ((id)(x), (SEL)y)
#define objc_msgSend_void_id(x, y, z)		((void (*)(id, SEL, id))objc_msgSend) ((id)x, (SEL)y, (id)z)
#define objc_msgSend_uint(x, y)			((NSUInteger (*)(id, SEL))objc_msgSend)  ((id)(x), (SEL)y)
#define objc_msgSend_void_bool(x, y, z)		((void (*)(id, SEL, BOOL))objc_msgSend)  ((id)(x), (SEL)y, (BOOL)z)
#define objc_msgSend_bool_void(x, y)		((BOOL (*)(id, SEL))objc_msgSend)  ((id)(x), (SEL)y)
#define objc_msgSend_void_SEL(x, y, z)		((void (*)(id, SEL, SEL))objc_msgSend)  ((id)(x), (SEL)y, (SEL)z)
#define objc_msgSend_id(x, y)				((id (*)(id, SEL))objc_msgSend)  ((id)(x), (SEL)y)
#define objc_msgSend_id_id(x, y, z)			((id (*)(id, SEL, id))objc_msgSend)  ((id)(x), (SEL)y, (id)z)
#define objc_msgSend_id_bool(x, y, z)			((BOOL (*)(id, SEL, id))objc_msgSend)  ((id)(x), (SEL)y, (id)z)
#define objc_msgSend_int(x, y, z) 				((id (*)(id, SEL, int))objc_msgSend)  ((id)(x), (SEL)y, (int)z)
#define objc_msgSend_arr(x, y, z)				 	((id (*)(id, SEL, int))objc_msgSend)  ((id)(x), (SEL)y, (int)z)
#define objc_msgSend_ptr(x, y, z) 					((id (*)(id, SEL, void*))objc_msgSend)  ((id)(x), (SEL)y, (void*)z)
#define objc_msgSend_class(x, y) 					((id (*)(Class, SEL))objc_msgSend)  ((Class)(x), (SEL)y)
#define objc_msgSend_class_char(x, y, z) 			((id (*)(Class, SEL, char*))objc_msgSend)  ((Class)(x), (SEL)y, (char*)z)

#define NSRelease(obj) objc_msgSend_void((id)obj, sel_registerName("release"))
id NSString_stringWithUTF8String(const char* str);
id NSString_stringWithUTF8String(const char* str) {
	return ((id(*)(id, SEL, const char*))objc_msgSend) ((id)objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), str);
}

float df_cocoa_y_transform(float y);
float df_cocoa_y_transform(float y) { return (float)(CGDisplayBounds(CGMainDisplayID()).size.height - (double)y - (double)1.0f); }

void df_cocoa_fetch_rect(DF_Window* win);
void df_cocoa_fetch_rect(DF_Window* win) {
	NSRect frame = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
	NSRect content = ((NSRect(*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

	win->x = (i32)content.origin.x;
	win->y = (i32)df_cocoa_y_transform((float)(content.origin.y + content.size.height - 1));
	win->w = (i32)content.size.width;
	win->h = (i32)content.size.height;
}

const char* NSString_to_char(id str);
const char* NSString_to_char(id str) {
	return ((const char* (*)(id, SEL)) objc_msgSend) ((id)(id)str, sel_registerName("UTF8String"));
}

unsigned char* NSBitmapImageRep_bitmapData(id imageRep);
unsigned char* NSBitmapImageRep_bitmapData(id imageRep) {
	return ((unsigned char* (*)(id, SEL))objc_msgSend) ((id)imageRep, sel_registerName("bitmapData"));
}

id NSBitmapImageRep_initWithBitmapData(unsigned char** planes, NSInteger width, NSInteger height, NSInteger bps, NSInteger spp, bool alpha, bool isPlanar, const char* colorSpaceName, NSBitmapFormat bitmapFormat, NSInteger rowBytes, NSInteger pixelBits);
id NSBitmapImageRep_initWithBitmapData(unsigned char** planes, NSInteger width, NSInteger height, NSInteger bps, NSInteger spp, bool alpha, bool isPlanar, const char* colorSpaceName, NSBitmapFormat bitmapFormat, NSInteger rowBytes, NSInteger pixelBits) {
	SEL func = sel_registerName("initWithBitmapDataPlanes:pixelsWide:pixelsHigh:bitsPerSample:samplesPerPixel:hasAlpha:isPlanar:colorSpaceName:bitmapFormat:bytesPerRow:bitsPerPixel:");

	return (id) ((id(*)(id, SEL, unsigned char**, NSInteger, NSInteger, NSInteger, NSInteger, bool, bool, id, NSBitmapFormat, NSInteger, NSInteger))objc_msgSend)
		(NSAlloc((id)objc_getClass("NSBitmapImageRep")), func, planes, width, height, bps, spp, alpha, isPlanar, NSString_stringWithUTF8String(colorSpaceName), bitmapFormat, rowBytes, pixelBits);
}

id NSColor_colorWithSRGB(CGFloat red, CGFloat green, CGFloat blue, CGFloat alpha);
id NSColor_colorWithSRGB(CGFloat red, CGFloat green, CGFloat blue, CGFloat alpha) {
	Class nsclass = objc_getClass("NSColor");
	SEL func = sel_registerName("colorWithSRGBRed:green:blue:alpha:");
	return ((id(*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)
		((id)nsclass, func, red, green, blue, alpha);
}

id NSPasteboard_generalPasteboard(void);
id NSPasteboard_generalPasteboard(void) {
	return (id) objc_msgSend_id((id)objc_getClass("NSPasteboard"), sel_registerName("generalPasteboard"));
}

id* cstrToNSStringArray(char** strs, size_t len);
id* cstrToNSStringArray(char** strs, size_t len) {
	static id nstrs[6];
	size_t i;
	for (i = 0; i < len; i++)
		nstrs[i] = NSString_stringWithUTF8String(strs[i]);

	return nstrs;
}

const char* NSPasteboard_stringForType(id pasteboard, const char* dataType, size_t* len);
const char* NSPasteboard_stringForType(id pasteboard, const char* dataType, size_t* len) {
	SEL func = sel_registerName("stringForType:");
	id nsstr = NSString_stringWithUTF8String((const char*)dataType);
	id nsString = ((id(*)(id, SEL, id))objc_msgSend)(pasteboard, func, nsstr);
	const char* str = NSString_to_char(nsString);
	if (len != NULL)
		*len = (size_t)((NSUInteger(*)(id, SEL, int))objc_msgSend)(nsString, sel_registerName("maximumLengthOfBytesUsingEncoding:"), 4);
	return str;
}

id c_array_to_NSArray(void* array, size_t len);
id c_array_to_NSArray(void* array, size_t len) {
	return ((id (*)(id, SEL, void*, NSUInteger))objc_msgSend) (NSAlloc(objc_getClass("NSArray")), sel_registerName("initWithObjects:count:"), array, len);
}


void NSregisterForDraggedTypes(id view, const char** newTypes, size_t len);
void NSregisterForDraggedTypes(id view, const char** newTypes, size_t len) {
	id* ntypes = cstrToNSStringArray((char**)newTypes, len);

	id array = c_array_to_NSArray(ntypes, len);
	objc_msgSend_void_id(view, sel_registerName("registerForDraggedTypes:"), array);
	NSRelease(array);
}

NSInteger NSPasteBoard_declareTypes(id pasteboard, const char** newTypes, size_t len, void* owner);
NSInteger NSPasteBoard_declareTypes(id pasteboard, const char** newTypes, size_t len, void* owner) {
	id* ntypes = cstrToNSStringArray((char**)newTypes, len);

	SEL func = sel_registerName("declareTypes:owner:");

	id array = c_array_to_NSArray(ntypes, len);

	NSInteger output = ((NSInteger(*)(id, SEL, id, void*))objc_msgSend)
		(pasteboard, func, array, owner);
	NSRelease(array);

	return output;
}

/*
	End of cocoa wrapper
*/

static id df_osx_custom_init_with_df_window(id self, SEL _cmd, DF_Window* win) {
	DF_UNUSED(_cmd);
    struct objc_super s = { self, class_getSuperclass(object_getClass(self)) };

    self = ((id (*)(struct objc_super*, SEL))objc_msgSendSuper)(&s, sel_registerName("init"));
	if (self == nil) return nil;

	df_osx_init_view(win, (void*)self);
    return self;
}

static void df_osx_update_tracking_areas(id self, SEL _cmd) {
	DF_UNUSED(_cmd);
	id trackingArea = NULL;

	object_getInstanceVariable(self, (const char*)"trackingArea", (void**)&trackingArea);
	if (trackingArea != NULL) {
		((void (*)(id, SEL, id))objc_msgSend)((id)self, sel_registerName("removeTrackingArea:"), trackingArea);
		NSRelease(trackingArea);
	}

	trackingArea = ((id (*)(id, SEL, NSRect, NSUInteger, id, id))objc_msgSend)(
		NSAlloc(objc_getClass("NSTrackingArea")),
		sel_registerName("initWithRect:options:owner:userInfo:"),
		((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)self, sel_registerName("bounds")),
		NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingEnabledDuringMouseDrag | NSTrackingCursorUpdate | NSTrackingInVisibleRect | NSTrackingAssumeInside | NSTrackingActiveAlways,
		self,
		nil
	);

	object_setInstanceVariable(self, "trackingArea", trackingArea);
	((void (*)(id, SEL, id))objc_msgSend)((id)self, sel_registerName("addTrackingArea:"), trackingArea);

	struct objc_super s = { self, class_getSuperclass(object_getClass(self)) };
	((void (*)(struct objc_super*, SEL))objc_msgSendSuper)(&s, sel_registerName("updateTrackingAreas"));
}

static void df_osx_view_dealloc(id self, SEL _cmd) {
	DF_UNUSED(_cmd);
    struct objc_super super = { self, class_getSuperclass(object_getClass(self)) };
	id trackingArea = NULL;
	id markedText = NULL;
	object_getInstanceVariable(self, (const char*)"trackingArea", (void**)&trackingArea);
	object_getInstanceVariable(self, (const char*)"markedText", (void**)&markedText);

	if (trackingArea != NULL) NSRelease(trackingArea);
	if (markedText != NULL) NSRelease(markedText);

	((void (*)(struct objc_super*, SEL))objc_msgSendSuper)(&super, sel_registerName("dealloc"));
}

static BOOL df_osx_window_should_close(id self, SEL _cmd, id sender) {
	DF_UNUSED(_cmd); DF_UNUSED(sender);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, (const char*)"DF_Window", (void**)&win);
	if (win == NULL) return true;

	DF_WINDOW_CLOSE_CALLBACK(win);
	return false;
}

static BOOL df_osx_accepts_first_responder(id self, SEL _cmd) { DF_UNUSED(self); DF_UNUSED(_cmd); return true; }
static BOOL df_osx_perform_key_equivalent(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, (const char*)"DF_Window", (void**)&win);
	if (win == NULL) return true;

    /* claim and emit consumed key combinations so they aren't missed (hack borrowed from GLFW (I'm not giving it back)) */
	u32 key = (u16)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));
	DF_Key value = (u8)df_key_from_native(key);

    u32 flags = (u32)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("modifierFlags"));
    DF_KEY_UPDATE_KEY_MODS_EX(win,
                          ((u32)(flags & NSEventModifierFlagCapsLock) % 255),
                          ((flags & NSEventModifierFlagNumericPad) % 255),
                          ((flags & NSEventModifierFlagControl) % 255),
                          ((flags & NSEventModifierFlagOption) % 255),
                          ((flags & NSEventModifierFlagShift) % 255),
                          ((flags & NSEventModifierFlagCommand) % 255), 0);

	DF_Bool repeat = df_is_key_down(value);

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

	struct objc_super s = { self, class_getSuperclass(object_getClass(self)) };
    return ((bool (*)(struct objc_super*, SEL, id))objc_msgSendSuper)(&s, sel_registerName("performKeyEquivalent:"), event);
}

static BOOL df_osx_accepts_first_mouse(id self, SEL _cmd, id event) { DF_UNUSED(self); DF_UNUSED(_cmd); DF_UNUSED(event); return true; }

static NSDragOperation df_osx_dragging_entered(id self, SEL sel, id sender) {
	DF_UNUSED(sel);

	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL)
		return 0;

	NSPoint p = ((NSPoint(*)(id, SEL)) objc_msgSend)(sender, sel_registerName("draggingLocation"));
	df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_ENTER, (i32) p.x, (i32) (win->h - p.y));
	return NSDragOperationCopy;
}
static NSDragOperation df_osx_dragging_updated(id self, SEL sel, id sender) {
	DF_UNUSED(sel);

	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL)
		return 0;
	if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG)) return NSDragOperationCopy;

	NSPoint p = ((NSPoint(*)(id, SEL)) objc_msgSend)(sender, sel_registerName("draggingLocation"));
	df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_MOVE, (i32) p.x, (i32) (win->h - p.y));
	return NSDragOperationCopy;
}
static BOOL df_osx_prepare_for_drag_operation(id self) {
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL || (!(win->internal.enabledEvents & DF_EVENT_DATA_DROP_FLAG)))
		return true;

	if (!(win->internal.flags & DF_WINDOW_ALLOW_DND)) {
		return false;
	}

	return true;
}

static void df_osx_dragging_ended(id self, SEL sel, id sender) {
	DF_UNUSED(sel);

	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL)
		return;
	if (!(win->internal.enabledEvents & DF_EVENT_DATA_DRAG_FLAG)) return;

	NSPoint p = ((NSPoint(*)(id, SEL)) objc_msgSend)(sender, sel_registerName("draggingLocation"));
	df_data_drag_callback(win, DF_DATA_FILE, DF_DND_ACTION_EXIT, (i32) p.x, (i32) (win->h - p.y));
	return;
}

static BOOL df_osx_perform_drag_operation(id self, SEL sel, id sender) {
	DF_UNUSED(sender); DF_UNUSED(self); DF_UNUSED(sel);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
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
		int string_count = ((int (*)(id, SEL))objc_msgSend)(propertyList , sel_registerName("length"));
		const char *filePath = ((const char* (*)(id, SEL))objc_msgSend)(propertyList, sel_registerName("UTF8String"));
		df_data_drop_callback(win, filePath, (size_t)string_count + 1, DF_DATA_FILE);
	/*} if (objc_msgSend_id_bool(propertyList, sel_registerName("isKindOfClass:"), objc_getClass("NSData"))) { */
	} if (objc_msgSend_id_bool(propertyList, sel_registerName("isKindOfClass:"), objc_getClass("NSArray")) == false) return false;

	int count = ((int (*)(id, SEL))objc_msgSend)(propertyList, sel_registerName("count"));

	if (count == 0)
		return 0;

	u32 i;
    for (i = 0; i < (u32)count; i++) {
		id fileURL = objc_msgSend_arr(propertyList, sel_registerName("objectAtIndex:"), i);
		const char *filePath = ((const char* (*)(id, SEL))objc_msgSend)(fileURL, sel_registerName("UTF8String"));
		int string_count = ((int (*)(id, SEL))objc_msgSend)(fileURL, sel_registerName("length"));

		df_data_drop_callback(win, filePath, (size_t)string_count + 1, DF_DATA_FILE);
	}

	return false;
}

#ifndef DF_NO_IOKIT
#include <IOKit/IOKitLib.h>

float df_osx_get_fallback_refresh_rate(CGDirectDisplayID displayID);
float df_osx_get_fallback_refresh_rate(CGDirectDisplayID displayID) {
    float refreshRate = 0;
    io_iterator_t it;
    io_service_t service;
    CFNumberRef indexRef, clockRef, countRef;
    u32 clock, count;

#ifdef kIOMainPortDefault
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOFramebuffer"), &it) != 0)
#elif defined(kIOMasterPortDefault)
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOFramebuffer"), &it) != 0)
#endif
        return DF_FALSE;

    while ((service = IOIteratorNext(it)) != 0) {
        u32 index;
        indexRef = (CFNumberRef)IORegistryEntryCreateCFProperty(service, CFSTR("IOFramebufferOpenGLIndex"), kCFAllocatorDefault, kNilOptions);
        if (indexRef == 0) continue;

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
					refreshRate = (float)((double)clock / (double) count);
                    CFRelease(countRef);
                }
            }
            CFRelease(clockRef);
        }
    }

    IOObjectRelease(it);
    return refreshRate;
}
#endif

void df_move_to_mac_os_resource_dir(void) {
	char resourcesPath[256];

	CFBundleRef bundle = CFBundleGetMainBundle();
	if (!bundle)
		return;

	CFURLRef resourcesURL = CFBundleCopyResourcesDirectoryURL(bundle);
	CFStringRef last = CFURLCopyLastPathComponent(resourcesURL);

	if (
		CFStringCompare(CFSTR("Resources"), last, 0) != kCFCompareEqualTo ||
		CFURLGetFileSystemRepresentation(resourcesURL, true, (u8*) resourcesPath, 255) == 0
		) {
		CFRelease(last);
		CFRelease(resourcesURL);
		return;
	}

	CFRelease(last);
	CFRelease(resourcesURL);

	chdir(resourcesPath);
}

static void df_osx_did_change_screen_parameters(id self, SEL _cmd, id notification) {
	DF_UNUSED(self); DF_UNUSED(_cmd); DF_UNUSED(notification);
	df_poll_monitors();
}

static NSUInteger df_osx_application_should_terminate(id self, SEL _cmd, id sender) {
	DF_UNUSED(self); DF_UNUSED(_cmd); DF_UNUSED(sender);

    id windows = objc_msgSend_id(df_plat->NSApp, sel_registerName("windows"));
	NSUInteger count = (NSUInteger)objc_msgSend_uint(windows, sel_registerName("count"));

    for (unsigned long i = 0; i < count; i++) {
		id window = ((id (*)(id, SEL, int))objc_msgSend) (windows, sel_registerName("objectAtIndex:"), (int)i);
		id delegate = ((id (*)(id, SEL))objc_msgSend) (window, sel_registerName("delegate"));
		((void(*)(id, SEL, id))objc_msgSend)(delegate, sel_registerName("windowShouldClose:"), window);
    }

	return 0; /* NSTerminateCancel */
}

static void df_osx_window_deminiaturize(id self, SEL sel, id notification) {
	DF_UNUSED(sel);  DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);

}
static void df_osx_window_miniaturize(id self, SEL sel, id notification) {
	DF_UNUSED(sel);  DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	DF_WINDOW_MINIMIZED_CALLBACK(win);

}

static void df_osx_window_became_key(id self, SEL sel, id notification) {
	DF_UNUSED(sel);  DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	DF_WINDOW_FOCUS_CALLBACK(win, DF_TRUE);
}

static void df_osx_window_resign_key(id self, SEL sel, id notification) {
	DF_UNUSED(sel);  DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	DF_WINDOW_FOCUS_CALLBACK(win, DF_FALSE);
}

static void df_osx_did_window_resize(id self, SEL _cmd, id notification) {
	DF_UNUSED(_cmd); DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	NSRect frame;
	if (win->src.view) frame = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));
	else return;

	if (frame.size.width == 0 || frame.size.height == 0) return;
	win->w = (i32)frame.size.width;
	win->h = (i32)frame.size.height;

	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon == NULL) return;

	if (df_window_is_maximized(win) == DF_TRUE) {
		DF_WINDOW_MAXIMIZED_CALLBACK(win, 0, 0, win->w, win->h);
	} else if (win->internal.flags & DF_WINDOW_MAXIMIZE) {
		DF_WINDOW_RESTORED_CALLBACK(win, win->x, win->y, win->w, win->h);
	}

	DF_WINDOW_RESIZED_CALLBACK(win, win->w, win->h);
}

static void df_osx_window_move(id self, SEL sel, id notification) {
	DF_UNUSED(sel); DF_UNUSED(notification);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	NSRect frame = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
	NSRect content = ((NSRect(*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

	float y = df_cocoa_y_transform((float)(content.origin.y + content.size.height - 1));

	DF_WINDOW_MOVED_CALLBACK(win, (i32)content.origin.x, (i32)y);
}

static void df_osx_view_did_change_backing_properties(id self, SEL _cmd) {
	DF_UNUSED(_cmd);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon == NULL) return;

	df_scale_updated_callback(win, mon->scaleX, mon->scaleY);
}

static BOOL df_osx_wants_update_layer(id self, SEL _cmd) { DF_UNUSED(self); DF_UNUSED(_cmd); return YES; }

static void df_osx_update_layer(id self, SEL _cmd) {
	DF_UNUSED(self); DF_UNUSED(_cmd);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;
	DF_WINDOW_REFRESH_CALLBACK(win, 0, 0, win->w, win->h);
}

static void df_osx_draw_rect(id self, SEL _cmd, CGRect rect) {
	DF_UNUSED(rect); DF_UNUSED(_cmd);
	DF_Window* win = NULL;
	object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

	float y = df_cocoa_y_transform((float)(rect.size.height - 1));

	DF_WINDOW_REFRESH_CALLBACK(win, (i32)rect.origin.x, (i32)y, (i32)rect.size.width, (i32)rect.size.height);
}

static void df_osx_mouse_entered(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
	DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

    NSPoint p = ((NSPoint(*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow"));
    DF_MOUSE_ICON_NOTIFY_CALLBACK(win, (i32)p.x, (i32)(win->h - p.y), 1);
}

static void df_osx_mouse_exited(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd); DF_UNUSED(event);
	DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

	DF_MOUSE_ICON_NOTIFY_CALLBACK(win, win->internal.lastMouseX, win->internal.lastMouseY, DF_FALSE);
}

static void df_osx_key_down(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
	DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL || !(win->internal.enabledEvents & DF_EVENT_KEY_PRESSED_FLAG)) return;

    u32 key = (u16)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));

	DF_Key value = (u8)df_key_from_native(key);
	DF_Bool repeat = df_is_key_down(value);

    DF_KEY_CALLBACK(win, value, win->internal.mod, repeat, 1);

	id nsstring = ((id(*)(id, SEL))objc_msgSend)(event, sel_registerName("charactersIgnoringModifiers"));
    const char* string = NSString_to_char(nsstring);
	size_t count = (size_t)((int (*)(id, SEL))objc_msgSend)(nsstring, sel_registerName("length"));

	for (size_t index = 0; index < count;
			DF_KEY_CHAR_CALLBACK(win, df_decode_utf8(&string[index], &index))
		);
}

static void df_osx_key_up(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
	DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL || !(win->internal.enabledEvents & DF_EVENT_KEY_RELEASED_FLAG)) return;

    u32 key = (u16)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("keyCode"));

    DF_Key value = (u8)df_key_from_native(key);

    DF_KEY_CALLBACK(win, value, win->internal.mod, DF_FALSE, 0);
}

static void df_osx_flags_changed(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
    DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

	DF_Key value = 0;
	DF_Bool pressed = DF_FALSE;

    u32 flags = (u32)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("modifierFlags"));
    DF_KEY_UPDATE_KEY_MODS_EX(win,
                          ((u32)(flags & NSEventModifierFlagCapsLock) % 255),
                          ((flags & NSEventModifierFlagNumericPad) % 255),
                          ((flags & NSEventModifierFlagControl) % 255),
                          ((flags & NSEventModifierFlagOption) % 255),
                          ((flags & NSEventModifierFlagShift) % 255),
                          ((flags & NSEventModifierFlagCommand) % 255), 0);
    u8 i;
    for (i = 0; i < 9; i++)
        df_plat->keyboard[i + DF_KEY_CAPS_LOCK].prev = df_plat->keyboard[i + DF_KEY_CAPS_LOCK].current;

    for (i = 0; i < 5; i++) {
        u32 shift = (1 << (i + 16));
        DF_Key key = i + DF_KEY_CAPS_LOCK;
        if ((flags & shift) && !df_is_key_down((u8)key)) {
			pressed = DF_TRUE;
            value = (u8)key;
            break;
        }
        if (!(flags & shift) && df_is_key_down((u8)key)) {
			pressed = DF_FALSE;
            value = (u8)key;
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
    DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
	if (win == NULL) return;

    NSPoint p = ((NSPoint(*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow"));

	CGFloat vecX = ((CGFloat(*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("deltaX"));
    CGFloat vecY = ((CGFloat(*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("deltaY"));

    DF_MOUSE_ICON_MOTION_CALLBACK(win, (i32)p.x, (i32)(win->h - p.y));
	df_raw_motion_callback(win, (float)vecX, (float)vecY);
}

static void df_osx_mouse_down(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
    DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

    u32 buttonNumber = (u32)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("buttonNumber"));

	DF_MouseButton value = 0;
    switch (buttonNumber) {
        case 0: value = DF_MOUSE_LEFT; break;
        case 1: value = DF_MOUSE_RIGHT; break;
        case 2: value = DF_MOUSE_MIDDLE; break;
        default: value = (u8)buttonNumber;
    }

    DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 1);
}

static void df_osx_mouse_up(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
    DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

    u32 buttonNumber = (u32)((u32(*)(id, SEL))objc_msgSend)(event, sel_registerName("buttonNumber"));

	DF_MouseButton value = 0;
	switch (buttonNumber) {
        case 0: value = DF_MOUSE_LEFT; break;
        case 1: value = DF_MOUSE_RIGHT; break;
        case 2: value = DF_MOUSE_MIDDLE; break;
        default: value = (u8)buttonNumber;
    }

    DF_MOUSE_ICON_BUTTON_CALLBACK(win, value, 0);
}

static void df_osx_scroll_wheel(id self, SEL _cmd, id event) {
	DF_UNUSED(_cmd);
    DF_Window* win = NULL;
    object_getInstanceVariable(self, "DF_Window", (void**)&win);
    if (win == NULL) return;

	CGFloat deltaX = ((CGFloat(*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("scrollingDeltaX"));
	CGFloat deltaY = ((CGFloat(*)(id, SEL))abi_objc_msgSend_fpret)(event, sel_registerName("scrollingDeltaY"));

	if (objc_msgSend_bool(event, sel_registerName("hasPreciseScrollingDeltas"))) {
		deltaX *= (CGFloat)0.1;
		deltaY *= (CGFloat)0.1;
	}

    DF_MOUSE_ICON_SCROLL_CALLBACK(win, (float)deltaX, (float)deltaY);
}

BOOL df_osx_can_become_key_window(id self, SEL _cmd);
BOOL df_osx_can_become_key_window(id self, SEL _cmd) {
	DF_UNUSED(self); DF_UNUSED(_cmd);
    return YES;
}

BOOL df_osx_can_become_main_window(id self, SEL _cmd);
BOOL df_osx_can_become_main_window(id self, SEL _cmd) {
	DF_UNUSED(self); DF_UNUSED(_cmd);
	return YES;
}

DF_Format df_native_format(void) { return DF_FORMAT_RGBA8; }

DF_Bool df_create_surface_ptr(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	surface->data = data;
	surface->w = w;
	surface->h = h;
	surface->format = format;
	surface->native.format = DF_FORMAT_RGBA8;

	surface->native.buffer = (u8*)DF_ALLOC((size_t)(w * h * 4));
	return DF_TRUE;
}

void df_surface_free_ptr(DF_Surface* surface) {
	DF_FREE(surface->native.buffer);
}

void df_window_blit_surface(DF_Window* win, DF_Surface* surface) {
	int minW = DF_MIN(win->w, surface->w);
	int minH = DF_MIN(win->h, surface->h);

	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon == NULL) return;

	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	minW =  (i32)((float)minW * mon->pixelRatio);
	minH = (i32)((float)minH * mon->pixelRatio);

	surface->native.rep = (void*)NSBitmapImageRep_initWithBitmapData(&surface->native.buffer, minW, minH, 8, 4, true, false, "NSDeviceRGBColorSpace", 1 << 1, (u32)surface->w * 4, 32);

	NSSize size = (NSSize){(double)minW, (double)minH};
	id image = ((id (*)(id, SEL, NSSize))objc_msgSend)((id)NSAlloc(objc_getClass("NSImage")), sel_getUid("initWithSize:"), size);

	df_copy_image_data(NSBitmapImageRep_bitmapData((id)surface->native.rep), surface->w, minH, DF_FORMAT_RGBA8, surface->data, surface->native.format, surface->convertFunc);
	((void (*)(id, SEL, id))objc_msgSend)((id)image, sel_getUid("addRepresentation:"), (id)surface->native.rep);

	id layer = ((id (*)(id, SEL))objc_msgSend)((id)win->src.view, sel_getUid("layer"));
	((void (*)(id, SEL, id))objc_msgSend)(layer, sel_getUid("setContents:"), (id)image);

	NSRelease(image);
	NSRelease(surface->native.rep);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

void* df_window_get_view_osx(DF_Window* win) { return win->src.view; }

void df_window_set_layer_osx(DF_Window* win, void* layer) {
	objc_msgSend_void_id((id)win->src.view, sel_registerName("setLayer:"), (id)layer);
}

void* df_get_layer_osx(void) {
	return objc_msgSend_class((id)objc_getClass("CAMetalLayer"), (SEL)sel_registerName("layer"));
}
void* df_window_get_window_osx(DF_Window* win) { return win->src.window; }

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

i32 DF_INIT_PLATFORM(const char* className, DF_InitFlags flags) {
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	DF_UNUSED(className); DF_UNUSED(flags);
	df_plat->tisBundle = (void*)CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));

	TISGetInputSourcePropertySrc = (PFN_TISGetInputSourceProperty)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("TISGetInputSourceProperty"));
	TISCopyCurrentKeyboardLayoutInputSourceSrc = (PFN_TISCopyCurrentKeyboardLayoutInputSource)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("TISCopyCurrentKeyboardLayoutInputSource"));
	LMGetKbdTypeSrc = (PFN_LMGetKbdType)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("LMGetKbdType"));

	CFStringRef* cfStr = (CFStringRef*)CFBundleGetDataPointerForName((CFBundleRef)df_plat->tisBundle, CFSTR("kTISPropertyUnicodeKeyLayoutData"));;
	if (cfStr) kTISPropertyUnicodeKeyLayoutDataSrc = *cfStr;
	df_plat->NSApp = objc_msgSend_id(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
	((void (*)(id, SEL, NSUInteger))objc_msgSend) ((id)df_plat->NSApp, sel_registerName("setActivationPolicy:"), NSApplicationActivationPolicyRegular);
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

	class_addMethod((Class)df_plat->customNSAppDelegateClass, sel_registerName("applicationDidChangeScreenParameters:"), (IMP)df_osx_did_change_screen_parameters, "v@:@");
	class_addMethod((Class)df_plat->customNSAppDelegateClass, sel_registerName("applicationShouldTerminate:"), (IMP)df_osx_application_should_terminate, "@:@");
	objc_registerClassPair((Class)df_plat->customNSAppDelegateClass);
	df_plat->customNSAppDelegate = objc_msgSend_id(NSAlloc(df_plat->customNSAppDelegateClass), sel_registerName("init"));

	objc_msgSend_void_id(df_plat->NSApp, sel_registerName("setDelegate:"), df_plat->customNSAppDelegate);

	objc_msgSend_void(df_plat->NSApp, sel_registerName("finishLaunching"));

	df_plat->customViewClasses[0] = objc_allocateClassPair(objc_getClass("NSView"), "DFCustomView", 0);
	df_plat->customViewClasses[1] = objc_allocateClassPair(objc_getClass("NSOpenGLView"), "DFOpenGLCustomView", 0);
	for (size_t i = 0; i < 2; i++) {
		if (df_plat->customViewClasses[i] == NULL) {
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, (i == 0) ? "failed to create DFCustomView class" : "failed to create DFOpenGLCustomView class");
			return -1;
		}

		DF_ASSERT((sizeof(DF_Window*) <= 8)); /* some future where pointers are greater than 8 bytes (64-bit) (I'm pretty sure much more will be broken if this is the case) */
		class_addIvar((Class)df_plat->customViewClasses[i], "DF_Window", sizeof(DF_Window*), (sizeof(DF_Window*) == 8) ? 3 : 2, "^v");
		class_addIvar((Class)df_plat->customViewClasses[i], "trackingArea", sizeof(id), (sizeof(id) == 8) ? 3 : 2, "^v");
		class_addIvar((Class)df_plat->customViewClasses[i], "markedText", sizeof(id), (sizeof(id) == 8) ? 3 : 2, "^v");
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("acceptsFirstMouse:"), (IMP)df_osx_accepts_first_mouse, "B@:@");
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("drawRect:"), (IMP)df_osx_draw_rect, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("viewDidChangeBackingProperties"), (IMP)df_osx_view_did_change_backing_properties, "v@:");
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
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("performKeyEquivalent:"), (IMP)(void*)df_osx_perform_key_equivalent, "B@:@");
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("updateTrackingAreas"), (IMP)(void*)df_osx_update_tracking_areas, "v@:");
		class_addMethod((Class)df_plat->customViewClasses[i], sel_registerName("dealloc"), (IMP)(void*)df_osx_view_dealloc, "v@:");
		objc_registerClassPair((Class)df_plat->customViewClasses[i]);
	}

	df_plat->customWindowDelegateClass = objc_allocateClassPair(objc_getClass("NSObject"), "DFWindowDelegate", 0);
	if (df_plat->customWindowDelegateClass == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, "failed to create DFWindowDelegate class");
		return -1;
	}

	class_addIvar((Class)df_plat->customWindowDelegateClass, "DF_Window", sizeof(DF_Window*), (sizeof(DF_Window*) == 8) ? 3 : 2, "^v");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidResize:"), (IMP)df_osx_did_window_resize, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidMove:"), (IMP) df_osx_window_move, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidMiniaturize:"), (IMP) df_osx_window_miniaturize, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidDeminiaturize:"), (IMP) df_osx_window_deminiaturize, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidBecomeKey:"), (IMP) df_osx_window_became_key, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowDidResignKey:"), (IMP) df_osx_window_resign_key, "v@:@");
	class_addMethod((Class)df_plat->customWindowDelegateClass, sel_registerName("windowShouldClose:"), (IMP)(void*)df_osx_window_should_close, "B@:@");
	objc_registerClassPair((Class)df_plat->customWindowDelegateClass);

	df_plat->customWindowClass = objc_getClass("DFWindowClass");
	if (df_plat->customWindowClass == NULL) {
		df_plat->customWindowClass = objc_allocateClassPair(objc_getClass("NSWindow"), "DFWindowClass", 0);

		if (df_plat->customWindowClass== NULL) {
			df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OBJC_RUNTIME, "failed to create DFWindowClass class");
			return -1;
		}

		class_addMethod((Class)df_plat->customWindowClass, sel_registerName("canBecomeKeyWindow"), (IMP)df_osx_can_become_key_window, "B@:");
		class_addMethod((Class)df_plat->customWindowClass, sel_registerName("canBecomeMainWindow"),(IMP)df_osx_can_become_main_window, "B@:");
		objc_registerClassPair((Class)df_plat->customWindowClass);
	}

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
	return 0;
}

void df_osx_init_view(DF_Window* win, void* view) {
	object_setInstanceVariable(
		(id)view, "markedText",
		((id (*)(id, SEL))objc_msgSend)(
			NSAlloc(objc_getClass("NSMutableAttributedString")),
			sel_registerName("init")
		)
	);

	object_setInstanceVariable((id)view, "DF_Window", win);
	object_setInstanceVariable((id)view, "trackingArea", nil);
	((void (*)(id, SEL))objc_msgSend)((id)view, sel_registerName("updateTrackingAreas"));

	const char* types[] = {RSGL_NSPasteboardTypeURL, RSGL_NSPasteboardTypeFileURL, RSGL_NSPasteboardTypeString};
	NSregisterForDraggedTypes((id)view, types, 3);

	objc_msgSend_void_id((id)win->src.window, sel_registerName("setContentView:"), view);
	objc_msgSend_void_bool((id)view, sel_registerName("setWantsLayer:"), true);
}

DF_Window* df_create_window_platform(const char* name, DF_WindowFlags flags, DF_Window* win) {
	/* RR Create an autorelease pool */
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	df_window_set_mouse_default(win);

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
		if (macChrome & DF_CHROME_CAPTION)   macArgs |= (NSWindowStyleMask)NSWindowStyleMaskTitled;
		if (macChrome & DF_CHROME_CLOSE)     macArgs |= (NSWindowStyleMask)NSWindowStyleMaskClosable;
		if (macChrome & DF_CHROME_MINIMIZE)  macArgs |= (NSWindowStyleMask)NSWindowStyleMaskMiniaturizable;
		if ((macChrome & DF_CHROME_FRAME) && !(flags & DF_WINDOW_NO_RESIZE))
			macArgs |= (NSWindowStyleMask)NSWindowStyleMaskResizable;
	}
	{
		void* nsclass = objc_getClass("DFWindowClass");
		SEL func = sel_registerName("initWithContentRect:styleMask:backing:defer:");

		win->src.window = ((id(*)(id, SEL, NSRect, NSWindowStyleMask, NSBackingStoreType, bool))objc_msgSend)
			(NSAlloc(nsclass), func, windowRect, (NSWindowStyleMask)macArgs, NSBackingStoreBuffered, false);
	}

	id str = NSString_stringWithUTF8String(name);
	objc_msgSend_void_id((id)win->src.window, sel_registerName("setTitle:"), str);

	win->src.delegate = (void*)objc_msgSend_id(NSAlloc((Class)df_plat->customWindowDelegateClass), sel_registerName("init"));
	object_setInstanceVariable((id)win->src.delegate, "DF_Window", win);

	objc_msgSend_void_id((id)win->src.window, sel_registerName("setDelegate:"), (id)win->src.delegate);

	objc_msgSend_void_bool((id)win->src.window, sel_registerName("setAcceptsMouseMovedEvents:"), true);

	if (flags & DF_WINDOW_TRANSPARENT) {
		objc_msgSend_void_bool(win->src.window, sel_registerName("setOpaque:"), false);

		objc_msgSend_void_id((id)win->src.window, sel_registerName("setBackgroundColor:"),
		NSColor_colorWithSRGB(0, 0, 0, 0));
	}

	if (flags & DF_WINDOW_ALLOW_DND) {
		win->internal.flags |= DF_WINDOW_ALLOW_DND;
	}

	if (df_plat->root == NULL) {
		objc_msgSend_void(win->src.window, sel_registerName("makeMainWindow"));
	}

	win->src.view = ((id(*)(id, SEL, DF_Window*))objc_msgSend) (NSAlloc((Class)df_plat->customViewClasses[0]), sel_registerName("initWithDFWindow:"), win);

	if (flags & DF_WINDOW_NO_POSITION) {
		id screen = ((id(*)(id, SEL))objc_msgSend) ((id)objc_getClass("NSScreen"), sel_registerName("mainScreen"));
		NSRect visible = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret) (screen, sel_registerName("visibleFrame"));
		((void(*)(id, SEL, NSPoint))objc_msgSend) ((id)win->src.window, sel_registerName("cascadeTopLeftFromPoint:"),
			(NSPoint){visible.origin.x, visible.origin.y + visible.size.height});
	}

	df_cocoa_fetch_rect(win);

	if (DF_COCOA_FRAME_NAME)
		objc_msgSend_ptr(win->src.window, sel_registerName("setFrameAutosaveName:"), DF_COCOA_FRAME_NAME);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
	return win;
}

void df_window_set_border(DF_Window* win, DF_Bool border) {
	DF_ASSERT(win != NULL);
	if (border)
		win->internal.chrome = (DF_Chrome)(win->internal.chrome | DF_CHROME_DECOR);
	else
		win->internal.chrome = (DF_Chrome)(win->internal.chrome & (u32)~DF_CHROME_DECOR);
	df_set_bit(&win->internal.flags, DF_WINDOW_NO_BORDER, !border);
	df_window_update_chrome(win);
}

void df_window_update_chrome(DF_Window* win) {
	DF_ASSERT(win != NULL);

	DF_Chrome chrome = win->internal.chrome;
	if (win->internal.flags & DF_WINDOW_NO_RESIZE)
		chrome = (DF_Chrome)(chrome & (u32)~(DF_CHROME_FRAME | DF_CHROME_MAXIMIZE));

	/* swap only the decoration bits of the style mask; unrelated
	   bits (FullScreen, UtilityWindow, ...) are preserved */
	const NSWindowStyleMask decorMask =
		(NSWindowStyleMask)(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
			NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable |
			NSWindowStyleMaskBorderless);
	NSWindowStyleMask styleMask = ((NSWindowStyleMask (*)(id, SEL))objc_msgSend)((id)win->src.window, sel_registerName("styleMask"));
	styleMask &= (u32)~decorMask;

	if ((chrome & DF_CHROME_DECOR) == 0)
		styleMask |= NSWindowStyleMaskBorderless;
	else {
		if (chrome & DF_CHROME_CAPTION)   styleMask |= NSWindowStyleMaskTitled;
		if (chrome & DF_CHROME_CLOSE)     styleMask |= NSWindowStyleMaskClosable;
		if (chrome & DF_CHROME_MINIMIZE)  styleMask |= NSWindowStyleMaskMiniaturizable;
		if (chrome & DF_CHROME_FRAME)     styleMask |= NSWindowStyleMaskResizable;
	}

	((void (*)(id, SEL, NSWindowStyleMask))objc_msgSend)((id)win->src.window, sel_registerName("setStyleMask:"), styleMask);

	/* changing the style can clear the first responder */
	((void (*)(id, SEL, id))objc_msgSend)((id)win->src.window, sel_registerName("makeFirstResponder:"), (id)win->src.view);

	df_window_move(win, win->x, win->y);
}

DF_Bool df_get_global_mouse(i32* x, i32* y) {
	DF_ASSERT(df_plat->root != NULL);

	CGEventRef e = CGEventCreate(NULL);
	CGPoint point = CGEventGetLocation(e);
	CFRelease(e);

	if (x) *x = (i32)point.x;
	if (y) *y = (i32)point.y;
	return DF_TRUE;
}

void df_stop_check_events(void) {
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	id e = (id) ((id(*)(Class, SEL, NSEventType, NSPoint, NSEventModifierFlags, void*, NSInteger, void**, short, NSInteger, NSInteger))objc_msgSend)
		(objc_getClass("NSEvent"), sel_registerName("otherEventWithType:location:modifierFlags:timestamp:windowNumber:context:subtype:data1:data2:"),
			NSEventTypeApplicationDefined, (NSPoint){0, 0}, (NSEventModifierFlags)0, NULL, (NSInteger)0, NULL, 0, 0, 0);

	((void (*)(id, SEL, id, bool))objc_msgSend)
		((id)df_plat->NSApp, sel_registerName("postEvent:atStart:"), e, 1);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

void df_wait_for_event(i32 waitMS) {
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	void* date = objc_msgSend_class(objc_getClass("NSDate"), sel_registerName("distantFuture"));
	if (waitMS >= 0) {
    double seconds = (((double)waitMS) / ((double)1000));
		date = (void*) ((id(*)(Class, SEL, double))objc_msgSend)
					(objc_getClass("NSDate"), sel_registerName("dateWithTimeIntervalSinceNow:"), seconds);
	}

	SEL eventFunc = sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:");
	id e = (id) ((id(*)(id, SEL, NSEventMask, void*, id, bool))objc_msgSend)
		((id)df_plat->NSApp, eventFunc,
			ULONG_MAX, date, NSString_stringWithUTF8String("kCFRunLoopDefaultMode"), true);

	if (e) {
		((void (*)(id, SEL, id, bool))objc_msgSend)
			((id)df_plat->NSApp, sel_registerName("postEvent:atStart:"), e, 1);

		u32 flags = (u32)((u32(*)(id, SEL))objc_msgSend)((id)e, sel_registerName("modifierFlags"));
		if (flags & NSEventModifierFlagCommand) {
			id window = objc_msgSend_id(df_plat->NSApp, sel_registerName("keyWindow"));

			if (window) {
				objc_msgSend_void_id((id)window, sel_registerName("sendEvent:"), e);
			}
		}
	}

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

DF_Key df_physical_to_mapped_key(DF_Key key) {
	if (key >= DF_KEY_DELETE) return key;

	u16 keycode = (u16)df_key_to_native(key);
    TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
    if (source == NULL)
        return key;

    CFDataRef layoutData = TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutDataSrc);

    if (layoutData == NULL) {
        CFRelease(source);
        return key;
    }

    UCKeyboardLayout *layout = (UCKeyboardLayout*)(void*)CFDataGetBytePtr(layoutData);

    UInt32 deadKeyState = 0;
    UniChar chars[4];
    UniCharCount len = 0;
	u32 type =  LMGetKbdType();
	OSStatus status = UCKeyTranslate(layout, keycode, kUCKeyActionDown, 0, type, kUCKeyTranslateNoDeadKeysBit, &deadKeyState, 4, &len, chars );

    CFRelease(source);

    if (status == noErr && len == 1 && chars[0] < 256) {
        return (DF_Key)chars[0];
    }

	return key;
}

DF_Bool df_window_fetch_size(DF_Window* win, i32* w, i32* h) {
	NSRect content = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));

	win->w = (i32)content.size.width;
	win->h = (i32)content.size.height;

	return df_window_get_size(win, w, h);
}

void df_poll_events(void) {
	df_reset_prev_state();

	id eventPool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));
	SEL eventFunc = sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:");

	while (1) {
		void* date = NULL;
		id e = (id) ((id(*)(id, SEL, NSEventMask, void*, id, bool))objc_msgSend)
			((id)df_plat->NSApp, eventFunc, ULONG_MAX, date, NSString_stringWithUTF8String("kCFRunLoopDefaultMode"), true);

		if (e == NULL) {
			break;
		}

		objc_msgSend_void_id((id)df_plat->NSApp, sel_registerName("sendEvent:"), e);
	}

	objc_msgSend_bool_void(eventPool, sel_registerName("drain"));
}


void df_window_move_platform(DF_Window* win, i32 x, i32 y) {
	NSRect content = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.view, sel_registerName("frame"));
	float yFlip = df_cocoa_y_transform((float)y + (float)content.size.height - 1.0f);
	((void(*)(id,SEL,NSPoint))objc_msgSend)((id)win->src.window, sel_registerName("setFrameOrigin:"), (NSPoint){(double)x, (double)yFlip});
	df_cocoa_fetch_rect(win);
}

void df_window_resize_platform(DF_Window* win, i32 w, i32 h) {
	NSRect frame = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frame"));
	NSRect content = ((NSRect(*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("contentRectForFrameRect:"), frame);

	content.origin.y += content.size.height - (CGFloat)h;
    content.size = (CGSize){(CGFloat)w, (CGFloat)h};
	frame = ((NSRect(*)(id, SEL, NSRect))abi_objc_msgSend_stret)((id)win->src.window, sel_registerName("frameRectForContentRect:"), content);

	((void(*)(id, SEL, CGRect, BOOL))objc_msgSend)((id)win->src.window, sel_registerName("setFrame:display:"), frame, YES);
	df_cocoa_fetch_rect(win);
}

void df_window_focus(DF_Window* win) {
	DF_ASSERT(win);
	objc_msgSend_void_bool((id)df_plat->NSApp, sel_registerName("activateIgnoringOtherApps:"), true);
	((void (*)(id, SEL))objc_msgSend)((id)win->src.window, sel_registerName("makeKeyWindow"));
}

void df_window_raise(DF_Window* win) {
	DF_ASSERT(win != NULL);
	((id(*)(id, SEL, SEL))objc_msgSend)((id)win->src.window, sel_registerName("orderFront:"), (SEL)NULL);
}

void df_window_set_fullscreen_platform(DF_Window* win, DF_Bool fullscreen) {
	if (fullscreen) {
		((id(*)(id, SEL, SEL))objc_msgSend)((id)win->src.window, sel_registerName("orderFront:"), (SEL)NULL);
		objc_msgSend_void_id(win->src.window, sel_registerName("setLevel:"), 25);
	} else {
		objc_msgSend_void_id(win->src.window, sel_registerName("setLevel:"), kCGNormalWindowLevel);
	}

	NSWindowStyleMask styleMask = ((NSWindowStyleMask (*)(id, SEL))objc_msgSend)((id)win->src.window, sel_registerName("styleMask"));

	if (DF_BOOL(styleMask & NSWindowStyleMaskFullScreen) != fullscreen) {
		objc_msgSend_void_SEL(win->src.window, sel_registerName("toggleFullScreen:"), NULL);
	}
}

void df_window_maximize_platform(DF_Window* win) {
	if (df_window_is_maximized(win)) return;

	objc_msgSend_void_SEL(win->src.window, sel_registerName("zoom:"), NULL);
}

void df_window_minimize_platform(DF_Window* win) {
	DF_ASSERT(win != NULL);
	objc_msgSend_void_SEL(win->src.window, sel_registerName("miniaturize:"), NULL);
}

void df_window_set_floating(DF_Window* win, DF_Bool floating) {
    DF_ASSERT(win != NULL);
    if (floating) objc_msgSend_void_id(win->src.window, sel_registerName("setLevel:"), kCGFloatingWindowLevel);
    else 		  objc_msgSend_void_id(win->src.window, sel_registerName("setLevel:"), kCGNormalWindowLevel);
}

void df_window_set_opacity(DF_Window* win, u8 opacity) {
	((void(*)(id, SEL, CGFloat))objc_msgSend) ((id)win->src.window, sel_registerName("setAlphaValue:"), ((CGFloat)opacity) / (CGFloat)255.0);

	objc_msgSend_void_bool(win->src.window, sel_registerName("setOpaque:"), (opacity < (u8)255));

	if (opacity)
		objc_msgSend_void_id((id)win->src.window, sel_registerName("setBackgroundColor:"), NSColor_colorWithSRGB(0, 0, 0, opacity));

}

void df_window_restore_platform(DF_Window* win) {
	DF_ASSERT(win != NULL);

	if (df_window_is_maximized(win))
		objc_msgSend_void_SEL(win->src.window, sel_registerName("zoom:"), NULL);

	objc_msgSend_void_SEL(win->src.window, sel_registerName("deminiaturize:"), NULL);
	df_window_show(win);
}

DF_Bool df_window_is_floating(DF_Window* win) {
	DF_ASSERT(win != NULL);
	int level = ((int (*)(id, SEL))objc_msgSend) ((id)(win->src.window), (SEL)sel_registerName("level"));
	return level > kCGNormalWindowLevel;
}

void df_window_set_name(DF_Window* win, const char* name) {
	DF_ASSERT(win != NULL);
	if (name == NULL) name = "\0";

	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));
	id str = NSString_stringWithUTF8String(name);
	objc_msgSend_void_id((id)win->src.window, sel_registerName("setTitle:"), str);
	objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

#ifndef DF_NO_PASSTHROUGH
void df_window_set_mouse_passthrough(DF_Window* win, DF_Bool passthrough) {
	objc_msgSend_void_bool(win->src.window, sel_registerName("setIgnoresMouseEvents:"), passthrough);
}
#endif

void df_window_set_aspect_ratio(DF_Window* win, i32 w, i32 h) {
	if (w == 0 && h == 0) {  w = 1; h = 1; };

	((void (*)(id, SEL, NSSize))objc_msgSend)
		((id)win->src.window, sel_registerName("setContentAspectRatio:"), (NSSize){(CGFloat)w, (CGFloat)h});
}

void df_window_set_min_size(DF_Window* win, i32 w, i32 h) {
	((void (*)(id, SEL, NSSize))objc_msgSend) ((id)win->src.window, sel_registerName("setMinSize:"), (NSSize){(CGFloat)w, (CGFloat)h});
}

void df_window_set_max_size(DF_Window* win, i32 w, i32 h) {
	if (w == 0 && h == 0) {
		DF_Monitor* mon = df_window_get_monitor(win);
		if (mon != NULL) {
			w = mon->mode.w;
			h = mon->mode.h;
		}
	}

	((void (*)(id, SEL, NSSize))objc_msgSend)
		((id)win->src.window, sel_registerName("setMaxSize:"), (NSSize){(CGFloat)w, (CGFloat)h});
}

DF_Bool df_window_set_icon_ex(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Icon type) {
	DF_ASSERT(win != NULL);
	DF_UNUSED(type);

	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	if (data == NULL) {
		objc_msgSend_void_id((id)df_plat->NSApp, sel_registerName("setApplicationIconImage:"), NULL);
		objc_msgSend_bool_void(pool, sel_registerName("drain"));
		return DF_TRUE;
	}

	id representation = NSBitmapImageRep_initWithBitmapData(NULL, w, h, 8, (NSInteger)4, true, false, "NSCalibratedRGBColorSpace", 1 << 1, w * 4, 32);
	df_copy_image_data(NSBitmapImageRep_bitmapData(representation), w, h, DF_FORMAT_RGBA8, data, format, NULL);

	id dock_image = ((id(*)(id, SEL, NSSize))objc_msgSend) (NSAlloc((id)objc_getClass("NSImage")), sel_registerName("initWithSize:"), ((NSSize){(CGFloat)w, (CGFloat)h}));

	objc_msgSend_void_id(dock_image, sel_registerName("addRepresentation:"), representation);

	objc_msgSend_void_id((id)df_plat->NSApp, sel_registerName("setApplicationIconImage:"), dock_image);

	NSRelease(dock_image);
	NSRelease(representation);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));

	return DF_TRUE;
}

id NSCursor_arrowStr(const char* str);
id NSCursor_arrowStr(const char* str) {
	void* nclass = objc_getClass("NSCursor");
	SEL func = sel_registerName(str);
	id mouse = (id) objc_msgSend_id(nclass, func);
	objc_msgSend_void((id)mouse, sel_registerName("retain"));
	return mouse;
}

df_mouse* df_create_mouse_standard(DF_MouseIcon mouse) {
	switch (mouse) {
        case DF_MOUSE_ICON_NORMAL: return NSCursor_arrowStr("arrowCursor");
        case DF_MOUSE_ICON_ARROW: return NSCursor_arrowStr("arrowCursor");
        case DF_MOUSE_ICON_IBEAM: return NSCursor_arrowStr("IBeamCursor");
        case DF_MOUSE_ICON_CROSSHAIR: return NSCursor_arrowStr("crosshairCursor");
        case DF_MOUSE_ICON_POINTING_HAND: return NSCursor_arrowStr("pointingHandCursor");
        case DF_MOUSE_ICON_RESIZE_EW: return NSCursor_arrowStr("resizeLeftRightCursor");
        case DF_MOUSE_ICON_RESIZE_E: return NSCursor_arrowStr("resizeLeftRightCursor");
        case DF_MOUSE_ICON_RESIZE_W: return NSCursor_arrowStr("resizeLeftRightCursor");
        case DF_MOUSE_ICON_RESIZE_NS: return NSCursor_arrowStr("resizeUpDownCursor");
        case DF_MOUSE_ICON_RESIZE_N: return NSCursor_arrowStr("resizeUpDownCursor");
        case DF_MOUSE_ICON_RESIZE_S: return NSCursor_arrowStr("resizeUpDownCursor");
        case DF_MOUSE_ICON_RESIZE_NWSE: return NSCursor_arrowStr("_windowResizeNorthWestSouthEastCursor");
        case DF_MOUSE_ICON_RESIZE_NW: return NSCursor_arrowStr("_windowResizeNorthWestSouthEastCursor");
        case DF_MOUSE_ICON_RESIZE_SE: return NSCursor_arrowStr("_windowResizeNorthWestSouthEastCursor");
        case DF_MOUSE_ICON_RESIZE_NESW: return NSCursor_arrowStr("_windowResizeNorthEastSouthWestCursor");
        case DF_MOUSE_ICON_RESIZE_NE: return NSCursor_arrowStr("_windowResizeNorthEastSouthWestCursor");
        case DF_MOUSE_ICON_RESIZE_SW: return NSCursor_arrowStr("_windowResizeNorthEastSouthWestCursor");
        case DF_MOUSE_ICON_RESIZE_ALL: return NSCursor_arrowStr("openHandCursor");
        case DF_MOUSE_ICON_NOT_ALLOWED: return NSCursor_arrowStr("operationNotAllowedCursor");
        case DF_MOUSE_ICON_WAIT: return NSCursor_arrowStr("arrowCursor");
        case DF_MOUSE_ICON_PROGRESS: return NSCursor_arrowStr("arrowCursor");
        default: return NULL;
    }
	return NULL;
}

df_mouse* df_create_mouse(u8* data, i32 w, i32 h, DF_Format format) {
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	if (data == NULL) {
		objc_msgSend_void(NSCursor_arrowStr("arrowCursor"), sel_registerName("set"));

		objc_msgSend_bool_void(pool, sel_registerName("drain"));
		return NULL;
	}

	id representation = (id)NSBitmapImageRep_initWithBitmapData(NULL, w, h, 8, (NSInteger)4, true, false, "NSCalibratedRGBColorSpace", 1 << 1, w * 4, 32);
	df_copy_image_data(NSBitmapImageRep_bitmapData(representation), w, h, DF_FORMAT_RGBA8, data, format, NULL);

	id cursor_image = ((id(*)(id, SEL, NSSize))objc_msgSend) (NSAlloc((id)objc_getClass("NSImage")), sel_registerName("initWithSize:"), ((NSSize){(CGFloat)w, (CGFloat)h}));

	objc_msgSend_void_id(cursor_image, sel_registerName("addRepresentation:"), representation);

	id cursor = (id) ((id(*)(id, SEL, id, NSPoint))objc_msgSend)
		(NSAlloc(objc_getClass("NSCursor")),  sel_registerName("initWithImage:hotSpot:"), cursor_image, (NSPoint){0.0, 0.0});

	NSRelease(cursor_image);
	NSRelease(representation);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));

	return (void*)cursor;
}

DF_Bool df_window_set_mouse_platform(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win != NULL); DF_ASSERT(mouse);
	CGDisplayShowCursor(kCGDirectMainDisplay);
	objc_msgSend_void((id)mouse, sel_registerName("set"));
	win->src.mouse = mouse;
	return DF_TRUE;
}

void df_free_mouse(df_mouse* mouse) {
	DF_ASSERT(mouse);
	NSRelease((id)mouse);
}

void df_window_show_mouse(DF_Window* win, DF_Bool show) {
	if (df_window_is_mouse_hidden(win) != show) return;
	df_window_show_mouse_flags(win, show);

	if (show)   CGDisplayShowCursor(kCGDirectMainDisplay);
	else        CGDisplayHideCursor(kCGDirectMainDisplay);
}

void df_window_set_raw_mouse_mode_platform(DF_Window* win, DF_Bool state) {
	DF_UNUSED(win); DF_UNUSED(state);
}

void df_window_capture_mouse_platform(DF_Window* win, DF_Bool state) {
	DF_UNUSED(win);
	CGAssociateMouseAndMouseCursorPosition(!(state == DF_TRUE));
}

void df_window_move_mouse(DF_Window* win, i32 x, i32 y) {
	DF_UNUSED(win);

	win->internal.lastMouseX = x - win->x;
	win->internal.lastMouseY = y - win->y;
	CGWarpMouseCursorPosition((CGPoint){(CGFloat)x, (CGFloat)y});
}


void df_window_hide(DF_Window* win) {
	objc_msgSend_void_bool(win->src.window, sel_registerName("setIsVisible:"), false);
}

void df_window_show_platform(DF_Window* win) {
	if (win->internal.flags & DF_WINDOW_FOCUS_ON_SHOW)
		((id(*)(id, SEL, SEL))objc_msgSend)((id)win->src.window, sel_registerName("makeKeyAndOrderFront:"), NULL);

	((id(*)(id, SEL, SEL))objc_msgSend)((id)win->src.window, sel_registerName("orderFront:"), NULL);
	objc_msgSend_void_bool(win->src.window, sel_registerName("setIsVisible:"), true);
	df_cocoa_fetch_rect(win);
}

void df_window_flash(DF_Window* win, DF_FlashRequest request) {
	if (df_window_is_in_focus(win) && request) {
		return;
	}

	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

	if (df_plat->flash) {
		((void (*)(id, SEL, NSInteger))objc_msgSend) ((id)df_plat->NSApp, sel_registerName("cancelUserAttentionRequest:"), df_plat->flash);
	}

	switch (request) {
		case DF_FLASH_BRIEFLY:
			df_plat->flash = ((NSInteger (*)(id, SEL, NSInteger))objc_msgSend) ((id)df_plat->NSApp, sel_registerName("requestUserAttention:"), NSInformationalRequest);
			break;
		case DF_FLASH_UNTIL_FOCUSED:
			df_plat->flash = ((NSInteger (*)(id, SEL, NSInteger))objc_msgSend) ((id)df_plat->NSApp, sel_registerName("requestUserAttention:"), NSCriticalRequest);
			break;
		default: break;
	}

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
}

DF_Bool df_window_is_hidden(DF_Window* win) {
	DF_ASSERT(win != NULL);

	bool visible = objc_msgSend_bool(win->src.window, sel_registerName("isVisible"));
	return visible == NO && !df_window_is_minimized(win);
}

DF_Bool df_window_is_minimized(DF_Window* win) {
	DF_ASSERT(win != NULL);

	return objc_msgSend_bool(win->src.window, sel_registerName("isMiniaturized")) == YES;
}

DF_Bool df_window_is_maximized(DF_Window* win) {
	DF_ASSERT(win != NULL);
	DF_Bool b = (DF_Bool)objc_msgSend_bool(win->src.window, sel_registerName("isZoomed"));
	return b;
}

id df_get_ns_screen_for_display_u_int(u32 uintNum);
id df_get_ns_screen_for_display_u_int(u32 uintNum) {
	Class NSScreenClass = objc_getClass("NSScreen");

	id screens = objc_msgSend_id(NSScreenClass, sel_registerName("screens"));

	NSUInteger count = (NSUInteger)objc_msgSend_uint(screens, sel_registerName("count"));
    NSUInteger i;
	for (i = 0; i < count; i++) {
		id screen = ((id (*)(id, SEL, int))objc_msgSend) (screens, sel_registerName("objectAtIndex:"), (int)i);
		id description = objc_msgSend_id(screen, sel_registerName("deviceDescription"));
		id screenNumberKey = NSString_stringWithUTF8String("NSScreenNumber");
		id screenNumber = objc_msgSend_id_id(description, sel_registerName("objectForKey:"), screenNumberKey);

		if (CGDisplayUnitNumber((CGDirectDisplayID)objc_msgSend_uint(screenNumber, sel_registerName("unsignedIntValue"))) == uintNum) {
			return screen;
		}
	}

	return NULL;
}

float df_osx_get_refresh_rate(CGDirectDisplayID display, CGDisplayModeRef mode);
float df_osx_get_refresh_rate(CGDirectDisplayID display, CGDisplayModeRef mode) {
	if (mode) {
		float refreshRate = (float)CGDisplayModeGetRefreshRate(mode);
		if (refreshRate != 0)  return refreshRate;
	}

#ifndef DF_NO_IOKIT
    float res = df_osx_get_fallback_refresh_rate(display);
    if (res != 0) return res;
#else
    DF_UNUSED(display);
#endif
    return 60;
}

void df_poll_monitors(void) {
	u32 count;

	if (CGGetActiveDisplayList(0, NULL, &count) != kCGErrorSuccess) {
		return;
	}

	CGDirectDisplayID* displays = (CGDirectDisplayID*)DF_ALLOC(sizeof(CGDirectDisplayID) * count);
	if (CGGetActiveDisplayList(count, displays, &count) != kCGErrorSuccess) {
		return;
	}


	for (DF_MonitorNode* node = df_plat->monitors.list.head; node; node = node->next) {
		node->disconnected = DF_TRUE;
	}

	CGDirectDisplayID primary = CGMainDisplayID();

	u32 i;
	for (i = 0; i < count; i++) {
		DF_Monitor monitor;

		u32 uintNum = CGDisplayUnitNumber(displays[i]);
		id screen = df_get_ns_screen_for_display_u_int(uintNum);

		DF_MonitorNode* node;
		for (node = df_plat->monitors.list.head; node; node = node->next) {
			if (node->uintNum == uintNum) break;
		}

		const char name[] = "MacOS\0";
		DF_MEMCPY(monitor.name, name, 6);

		CGRect bounds = CGDisplayBounds(displays[i]);
		monitor.x = (i32)bounds.origin.x;
		monitor.y = (i32)bounds.origin.y;

		CGDisplayModeRef mode = CGDisplayCopyDisplayMode(displays[i]);

		CFArrayRef allModes = CGDisplayCopyAllDisplayModes(displays[i], NULL);
		CFIndex modeCount = (CFIndex)CFArrayGetCount(allModes);

		CFIndex modeIndex;
		for (modeIndex = 0; modeIndex < modeCount && allModes; modeIndex++) {
			CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(allModes, modeIndex);
			if (cmode == mode) {
				monitor.mode.src = (void*)modeIndex;
				break;
			}
		}

		monitor.mode.w = (i32)CGDisplayModeGetWidth(mode);
		monitor.mode.h = (i32)CGDisplayModeGetHeight(mode);
		monitor.mode.red = 8; monitor.mode.green = 8; monitor.mode.blue = 8;

		monitor.mode.refreshRate = df_osx_get_refresh_rate(displays[i], mode);
		CFRelease(mode);

		CGSize screenSizeMM = CGDisplayScreenSize(displays[i]);
		monitor.physW = (float)screenSizeMM.width / 25.4f;
		monitor.physH = (float)screenSizeMM.height / 25.4f;

		monitor.pixelRatio = (float)((CGFloat (*)(id, SEL))abi_objc_msgSend_fpret) (screen, sel_registerName("backingScaleFactor"));
		monitor.scaleX = monitor.pixelRatio;
		monitor.scaleY = monitor.pixelRatio;

		if (node) {
			node->screen = (void*)screen;
			node->display = displays[i];
			node->disconnected = DF_FALSE;
			if (displays[i] == primary) {
				df_plat->monitors.primary = node;
			}
			continue;
		} else {
			node = df_monitors_add(&monitor);

			node->allModes = allModes;
			node->screen = (void*)screen;
			node->uintNum = uintNum;
			node->display = displays[i];

			if (displays[i] == primary) {
				df_plat->monitors.primary = node;
			}

			df_monitor_callback(df_plat->root, &node->mon, DF_TRUE);
		}
	}

	DF_FREE(displays);

	df_monitors_refresh();
}

void df_monitor_node_free(DF_MonitorNode* node) {
	DF_ASSERT(node);
    CFRelease(node->allModes);
}

DF_Bool df_monitor_get_workarea(DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) {
	DF_ASSERT(monitor != NULL);
	NSRect frameRect = ((NSRect(*)(id, SEL))abi_objc_msgSend_stret)((id)monitor->node->screen, sel_registerName("visibleFrame"));

    if (x) *x = (i32)frameRect.origin.x;
    if (y) *y = (i32)df_cocoa_y_transform((float)(frameRect.origin.y + frameRect.size.height - (double)1.0f));
    if (width) *width = (i32)frameRect.size.width;
    if (height) *height = (i32)frameRect.size.height;

	return DF_TRUE;
}

size_t df_monitor_get_gamma_ramp_ptr(DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    u32 size = CGDisplayGammaTableCapacity(monitor->node->display);
    CGGammaValue* values = (CGGammaValue*)DF_ALLOC(size * 3 * sizeof(CGGammaValue));

    CGGetDisplayTransferByTable(monitor->node->display, size, values, values + size, values + size * 2, &size);

    for (u32 i = 0;  ramp && i < size; i++) {
        ramp->red[i] = (u16) (values[i] * 65535);
        ramp->green[i] = (u16) (values[i + size] * 65535);
        ramp->blue[i] = (u16) (values[i + size * 2] * 65535);
    }

    DF_FREE(values);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));
	return size;
}

DF_Bool df_monitor_set_gamma_ramp(DF_Monitor* monitor, DF_GammaRamp* ramp) {
	DF_ASSERT(monitor != NULL);
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    CGGammaValue* values = (CGGammaValue*)DF_ALLOC(ramp->count * 3 * sizeof(CGGammaValue));

    for (u32 i = 0;  i < ramp->count;  i++) {
        values[i] = ramp->red[i] / 65535.f;
        values[i + ramp->count] = ramp->green[i] / 65535.f;
        values[i + ramp->count * 2] = ramp->blue[i] / 65535.f;
    }

    CGSetDisplayTransferByTable(monitor->node->display, (u32)ramp->count, values, values + ramp->count, values + ramp->count * 2);

    DF_FREE(values);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));

	return DF_TRUE;
}

size_t df_monitor_get_modes_ptr(DF_Monitor* mon, DF_MonitorMode** modes) {
	DF_ASSERT(mon != NULL);
    CGDirectDisplayID display = mon->node->display;
    CFArrayRef allModes = mon->node->allModes;

    if (allModes == NULL) {
        return DF_FALSE;
	}

	size_t count = (size_t)CFArrayGetCount(allModes);

    CFIndex i;
    for (i = 0; i < (CFIndex)count && modes; i++) {
        CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(allModes, i);

		DF_MonitorMode foundMode;
		foundMode.w = (i32)CGDisplayModeGetWidth(cmode);
		foundMode.h = (i32)CGDisplayModeGetHeight(cmode);
		foundMode.refreshRate =  df_osx_get_refresh_rate(display, cmode);
		foundMode.red = 8; foundMode.green = 8; foundMode.blue = 8;
		foundMode.src = (void*)i;
		(*modes)[i] = foundMode;
    }

	return count;
}

DF_Bool df_monitor_set_mode(DF_Monitor* mon, DF_MonitorMode* mode) {
	DF_ASSERT(mon != NULL);

    CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(mon->node->allModes, (CFIndex)mode->src);
	if (CGDisplaySetDisplayMode(mon->node->display, cmode, NULL) == kCGErrorSuccess) {
		mon->mode = *mode;
		return DF_TRUE;
	}

	return DF_FALSE;
}

DF_Bool df_monitor_request_mode(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) {
	DF_ASSERT(mon != NULL);
    CGDirectDisplayID display = mon->node->display;
    CFArrayRef allModes = mon->node->allModes;

    if (allModes == NULL) {
        return DF_FALSE;
	}

	CGDisplayModeRef native = NULL;

    CFIndex i;
    for (i = 0; i < CFArrayGetCount(allModes); i++) {
        CGDisplayModeRef cmode = (CGDisplayModeRef)CFArrayGetValueAtIndex(allModes, i);

		DF_MonitorMode foundMode;
		foundMode.w = (i32)CGDisplayModeGetWidth(cmode);
		foundMode.h = (i32)CGDisplayModeGetHeight(cmode);
		foundMode.refreshRate =  df_osx_get_refresh_rate(display, cmode);
		foundMode.red = 8; foundMode.green = 8; foundMode.blue = 8;
		foundMode.src = (void*)i;

		if (df_monitor_mode_compare(mode, &foundMode, request)) {
			native = cmode;
			mon->mode = foundMode;
			break;
        }
    }

	if (native) {
		if (CGDisplaySetDisplayMode(display, native, NULL) == kCGErrorSuccess) {
			return DF_TRUE;
		}
	}

	return DF_FALSE;
}

DF_Monitor* df_window_get_monitor(DF_Window* win) {
	id screen = objc_msgSend_id(win->src.window, sel_registerName("screen"));
	id description = objc_msgSend_id(screen, sel_registerName("deviceDescription"));
	id screenNumberKey = NSString_stringWithUTF8String("NSScreenNumber");
	id screenNumber = objc_msgSend_id_id(description, sel_registerName("objectForKey:"), screenNumberKey);

	CGDirectDisplayID display = (CGDirectDisplayID)objc_msgSend_uint(screenNumber, sel_registerName("unsignedIntValue"));

	DF_MonitorNode* node = df_plat->monitors.list.head;
	for (node = df_plat->monitors.list.head; node; node = node->next) {
		if (node->display == display) {
			break;
		}
	}

    if (node == NULL) {
		node = df_plat->monitors.primary ? df_plat->monitors.primary : df_plat->monitors.list.head;
	}

	if (node == NULL) return NULL;
	return &node->mon;
}

DF_Bool df_read_clipboard_ptr(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);

	if (requestedType != DF_DATA_TEXT) return DF_FALSE;

	size_t length = 0;
	char* clip = (char*)NSPasteboard_stringForType(NSPasteboard_generalPasteboard(), RSGL_NSPasteboardTypeString, &length);
	if (clip == NULL) return DF_FALSE;

	data->type = DF_DATA_TEXT;
	data->length = length;

	if (clip[data->length - 1] != '\0') data->length += 1;

	if (buffer == NULL) return DF_TRUE;
	if (capacity < data->length) return DF_FALSE;

	DF_MEMCPY(buffer, clip, length);
	buffer[data->length - 1] = '\0';
	data->data = (const char*)buffer;

	return DF_TRUE;
}

DF_Bool df_write_clipboard(const DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);

	const char* array[] = { RSGL_NSPasteboardTypeString, NULL };
	NSPasteBoard_declareTypes(NSPasteboard_generalPasteboard(), array, 1, NULL);

	SEL func = sel_registerName("setString:forType:");
	bool ret = ((bool (*)(id, SEL, id, id))objc_msgSend)
		(NSPasteboard_generalPasteboard(), func, NSString_stringWithUTF8String(data->data), NSString_stringWithUTF8String((const char*)RSGL_NSPasteboardTypeString));

	return (ret == true) ? DF_TRUE : DF_FALSE;
}

#ifdef DF_OPENGL
DF_Bool df_load_gl(void) {
	df_plat->nativeGL_handle = (void*)CFBundleGetBundleWithIdentifier(CFSTR("com.apple.opengl"));
	df_plat->glGetProcAddress = df_get_proc_address_open_gl;
	return DF_TRUE;
}

void df_copy_context_osx_open_gl(DF_GlContext* ctx, DF_GlContext* newCtx) {
	id pixelFormat = (id)objc_msgSend_id((id)ctx->ctx, sel_registerName("pixelFormat"));
	id newContext = ((id (*)(id, SEL, id, id))objc_msgSend)(NSAlloc((id)objc_getClass("NSOpenGLContext")),
		sel_registerName("initWithFormat:shareContext:"),
		pixelFormat, (id)ctx->ctx
	);

	newCtx->ctx = newContext;
}

void NSOpenGLContext_setValues(id context, const int* vals, NSOpenGLContextParameter param);
void NSOpenGLContext_setValues(id context, const int* vals, NSOpenGLContextParameter param) {
	((void (*)(id, SEL, const int*, NSOpenGLContextParameter))objc_msgSend)
		(context, sel_registerName("setValues:forParameter:"), vals, param);
}


/* MacOS OpenGL API spares us yet again (there are no extensions) */
DF_Bool df_extension_supported_platform_open_gl(const char * extension, size_t len) { DF_UNUSED(extension); DF_UNUSED(len); return DF_FALSE; }

void* df_window_get_surface_open_gl(DF_Window* win) { return win->src.view;  }

df_proc df_get_proc_address_open_gl(const char* procname) {
	CFStringRef symbolName = CFStringCreateWithCString(kCFAllocatorDefault, procname, kCFStringEncodingASCII);

	df_proc symbol = (df_proc)CFBundleGetFunctionPointerForName((CFBundleRef)df_plat->nativeGL_handle, symbolName);

	CFRelease(symbolName);

	return symbol;
}

DF_Bool df_create_context_ptr_open_gl(DF_GlContext* ctx, DF_GlHints* hints) {
	i32 attribs[40];
	size_t render_type_index = 0;
	{
		df_attrib_stack stack;
		df_attrib_stack_init(&stack, attribs, 40);

		i32 colorBits = (i32)(hints->red + hints->green +  hints->blue + hints->alpha) / 4;
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAColorSize, colorBits);

		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAlphaSize, hints->alpha);
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFADepthSize, hints->depth);
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAStencilSize, hints->stencil);
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAuxBuffers, hints->auxBuffers);
		df_attrib_stack_push_attrib(&stack, NSOpenGLPFAClosestPolicy);
		if (hints->samples) {
			df_attrib_stack_push_attribs(&stack, NSOpenGLPFASampleBuffers, 1);
			df_attrib_stack_push_attribs(&stack, NSOpenGLPFASamples, hints->samples);
		} else df_attrib_stack_push_attribs(&stack, NSOpenGLPFASampleBuffers, 0);

		if (hints->doubleBuffer)
			df_attrib_stack_push_attrib(&stack, NSOpenGLPFADoubleBuffer);

		#ifdef DF_COCOA_GRAPHICS_SWITCHING
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAAllowOfflineRenderers, kCGLPFASupportsAutomaticGraphicsSwitching);
		#endif
		#if MAC_OS_X_VERSION_MAX_ALLOWED < 101200
		if (hints->stereo) df_attrib_stack_push_attrib(&stack, NSOpenGLPFAStereo);
		#endif

		/* macOS has the surface attribs and the OpenGL attribs connected for some reason maybe this is to give macOS more control to limit openGL/the OpenGL version? */
		df_attrib_stack_push_attribs(&stack, NSOpenGLPFAOpenGLProfile,
						(hints->major >= 4) ? NSOpenGLProfileVersion4_1Core  : (hints->major >= 3) ?
															NSOpenGLProfileVersion3_2Core : NSOpenGLProfileVersionLegacy);

		if (hints->major <= 2) {
			i32 accumSize = (i32)(hints->accumRed + hints->accumGreen +  hints->accumBlue + hints->accumAlpha) / 4;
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

	void* format = (void*) ((id(*)(id, SEL, const u32*))objc_msgSend) (NSAlloc((id)objc_getClass("NSOpenGLPixelFormat")), sel_registerName("initWithAttributes:"), (u32*)attribs);
	if (format == NULL) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to load pixel format for OpenGL");

		assert(render_type_index + 3 < (sizeof(attribs) / sizeof(attribs[0])));
		attribs[render_type_index] = NSOpenGLPFARendererID;
		attribs[render_type_index + 1] = kCGLRendererGenericFloatID;
		attribs[render_type_index + 3] = 0;

		format = (void*) ((id(*)(id, SEL, const u32*))objc_msgSend) (NSAlloc((id)objc_getClass("NSOpenGLPixelFormat")), sel_registerName("initWithAttributes:"), (u32*)attribs);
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

	ctx->ctx = ((id (*)(id, SEL, id, id))objc_msgSend)(NSAlloc(objc_getClass("NSOpenGLContext")),
												 sel_registerName("initWithFormat:shareContext:"),
												 (id)format, share);

	ctx->format = format;

	if (hints->depth == 32) {
		i32 opacity = 0;
		#define NSOpenGLCPSurfaceOpacity 236
		NSOpenGLContext_setValues((id)ctx->ctx, &opacity, (NSOpenGLContextParameter)NSOpenGLCPSurfaceOpacity);
	}

	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context initalized.");
	return DF_TRUE;
}

DF_Bool df_window_set_context_open_gl(DF_Window* win, DF_GlContext* ctx) {
	DF_ASSERT(win);
	if (ctx == NULL && win->src.ctx.native != NULL) {
		win->src.ctx.native = NULL;

		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
		return DF_TRUE;
	}

	win->src.ctx.native = ctx;
	win->src.gfxType = df_gfx_native_open_gl;

	if (win->src.view)
		NSRelease(win->src.view);
	win->src.view = (id) ((id(*)(id, SEL, NSRect, u32*))objc_msgSend) (NSAlloc(df_plat->customViewClasses[1]),
							sel_registerName("initWithFrame:pixelFormat:"), (NSRect){{0, 0}, {(double)win->w, (double)win->h}}, (u32*)ctx->format);


	objc_msgSend_void_id(win->src.view, sel_registerName("setOpenGLContext:"), ctx->ctx);

	objc_msgSend_void(ctx->ctx, sel_registerName("makeCurrentContext"));

	df_osx_init_view(win, (void*)win->src.view);
	((void (*)(id, SEL, id))objc_msgSend)((id)win->src.window, sel_registerName("makeFirstResponder:"), (id)win->src.view);

	df_window_swap_interval_open_gl(win, 0);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");
	return DF_TRUE;
}

void df_delete_context_ptr_open_gl(DF_GlContext* ctx) {
	NSRelease(ctx->format);
	NSRelease(ctx->ctx);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

void df_window_make_current_context_open_gl(DF_Window* win) {
	if (win) DF_ASSERT(win->src.ctx.native);
	if (win != NULL)
		objc_msgSend_void(win->src.ctx.native->ctx, sel_registerName("makeCurrentContext"));
	else
		objc_msgSend_id(objc_getClass("NSOpenGLContext"), sel_registerName("clearCurrentContext"));
}
void* df_get_current_context_open_gl(void) {
	return objc_msgSend_id(objc_getClass("NSOpenGLContext"), sel_registerName("currentContext"));
}

void* df_get_current_surface_open_gl(void) {
	id ctx = (id)df_get_current_context_open_gl();
	if (ctx == NULL) return NULL;
	return objc_msgSend_id(ctx, sel_registerName("view"));
}

void df_window_swap_buffers_open_gl(DF_Window* win) {
	DF_ASSERT(win && win->src.ctx.native);
	objc_msgSend_void(win->src.ctx.native->ctx, sel_registerName("flushBuffer"));
}
void df_window_swap_interval_open_gl(DF_Window* win, i32 swapInterval) {
	DF_ASSERT(win != NULL && win->src.ctx.native != NULL);
	NSOpenGLContext_setValues((id)win->src.ctx.native->ctx, &swapInterval, (NSOpenGLContextParameter)222);
}
#endif

void df_deinit_platform(void) {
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

void df_window_close_platform(DF_Window* win) {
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

#ifdef DF_VULKAN
VkResult df_window_create_surface_vulkan(DF_Window* win, VkInstance instance, VkSurfaceKHR* surface) {
    DF_ASSERT(win != NULL); DF_ASSERT(instance);
	DF_ASSERT(surface != NULL);

    *surface = VK_NULL_HANDLE;
	id pool = objc_msgSend_id(NSAlloc(objc_getClass("NSAutoreleasePool")), sel_registerName("init"));

    id nsView = (id)win->src.view;
    if (!nsView) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_METAL, "NSView is NULL for macOS window");
        return -1;
    }


    id layer = ((id (*)(id, SEL))objc_msgSend)(nsView, sel_registerName("layer"));

	void* metalLayer = df_get_layer_osx();
	if (metalLayer == NULL) {
		 return -1;
	}
	((void (*)(id, SEL, id))objc_msgSend)((id)nsView, sel_registerName("setLayer:"), (id)metalLayer);
    ((void (*)(id, SEL, BOOL))objc_msgSend)(nsView, sel_registerName("setWantsLayer:"), YES);

	VkResult result;
/*
	VkMetalSurfaceCreateInfoEXT macos;
	macos.sType = VK_STRUCTURE_TYPE_MACOS_SURFACE_CREATE_INFO_MVK;
	macos.slayer = metalLayer;
	DF_MEMZERO(&macos, sizeof(macos));
    result = vkCreateMacOSSurfaceMVK(instance, &macos, NULL, surface);
*/

	VkMacOSSurfaceCreateInfoMVK macos;
	DF_MEMZERO(&macos, sizeof(macos));
	macos.sType = VK_STRUCTURE_TYPE_MACOS_SURFACE_CREATE_INFO_MVK;
	macos.pView = nsView;

    result = vkCreateMacOSSurfaceMVK(instance, &macos, NULL, surface);

	objc_msgSend_bool_void(pool, sel_registerName("drain"));

	return result;
}
#endif

#ifdef DF_WEBGPU
WGPUSurface df_window_create_surface_web_gpu(DF_Window* window, WGPUInstance instance) {
	WGPUSurfaceDescriptor surfaceDesc = {0};
    id nsView = (id)window->src.view;
    if (!nsView) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_METAL, "NSView is NULL for macOS window");
        return NULL;
    }

    ((void (*)(id, SEL, BOOL))objc_msgSend)(nsView, sel_registerName("setWantsLayer:"), YES);
    id layer = ((id (*)(id, SEL))objc_msgSend)(nsView, sel_registerName("layer"));

	void* metalLayer = df_get_layer_osx();
	if (metalLayer == NULL) {
		 return NULL;
	}
	((void (*)(id, SEL, id))objc_msgSend)((id)nsView, sel_registerName("setLayer:"), (id)metalLayer);
	layer = (id)metalLayer;

    WGPUSurfaceSourceMetalLayer fromMetal = {0};
    fromMetal.chain.sType = WGPUSType_SurfaceSourceMetalLayer;
#ifdef  __OBJC__
	fromMetal.layer = (__bridge CAMetalLayer*)layer; /* Use __bridge for ARC compatibility if mixing C/Obj-C */
#else
	fromMetal.layer = layer;
#endif

    surfaceDesc.nextInChain = (WGPUChainedStruct*)&fromMetal.chain;
    return wgpuInstanceCreateSurface(instance, &surfaceDesc);
}
#endif

#endif /* DF_MACOS */

/*
	End of MaOS defines
*/

/*
	WASM defines
*/

#ifdef DF_WASM
EM_BOOL Emscripten_on_resize(int eventType, const EmscriptenUiEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);
	DF_WINDOW_RESIZED_CALLBACK(df_plat->root, E->windowInnerWidth, E->windowInnerHeight);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_fullscreenchange(int eventType, const EmscriptenFullscreenChangeEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	if (!(df_plat->root->internal.enabledEvents & DF_EVENT_WINDOW_RESIZED_FLAG)) return EM_TRUE;

	static u8 fullscreen = DF_FALSE;
	static i32 originalW, originalH;

	if (fullscreen == DF_FALSE) {
		originalW = df_plat->root->w;
		originalH = df_plat->root->h;
	}

	fullscreen = !fullscreen;
	df_plat->root->w = E->screenWidth;
	df_plat->root->h =  E->screenHeight;

	EM_ASM("Module.canvas.focus();");

	if (fullscreen == DF_FALSE) {
		df_plat->root->w = originalW;
		df_plat->root->h = originalH;
	} else {
		#if __EMSCRIPTEN_MAJOR__  >= 1 && __EMSCRIPTEN_MINOR__  >= 29 && __EMSCRIPTEN_TINY__  >= 0
			EmscriptenFullscreenStrategy FSStrat = {0};
			FSStrat.scaleMode = EMSCRIPTEN_FULLSCREEN_SCALE_STRETCH;
			FSStrat.canvasResolutionScaleMode = EMSCRIPTEN_FULLSCREEN_CANVAS_SCALE_HIDEF;
			FSStrat.filteringMode = EMSCRIPTEN_FULLSCREEN_FILTERING_DEFAULT;
			emscripten_request_fullscreen_strategy("#canvas", 1, &FSStrat);
		#else
			emscripten_request_fullscreen("#canvas", 1);
		#endif
	}

	emscripten_set_canvas_element_size("#canvas", df_plat->root->w, df_plat->root->h);
	DF_WINDOW_RESIZED_CALLBACK(df_plat->root, df_plat->root->w, df_plat->root->h);
	return EM_TRUE;
}

EM_BOOL Emscripten_on_focusin(int eventType, const EmscriptenFocusEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData); DF_UNUSED(E);

	DF_WINDOW_FOCUS_CALLBACK(df_plat->root, 1);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_focusout(int eventType, const EmscriptenFocusEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData); DF_UNUSED(E);

	DF_WINDOW_FOCUS_CALLBACK(df_plat->root, 0);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_mousemove(int eventType, const EmscriptenMouseEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);
	DF_MOUSE_ICON_MOTION_CALLBACK(df_plat->root, E->targetX, E->targetY);
	df_raw_motion_callback(df_plat->root, E->movementX, E->movementY);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_mousedown(int eventType, const EmscriptenMouseEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	int button = E->button;
	if (button > 2)
		button += 2;

	DF_MOUSE_ICON_BUTTON_CALLBACK(df_plat->root, button, 1);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_mouseup(int eventType, const EmscriptenMouseEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	int button = E->button;
	if (button > 2)
		button += 2;

	DF_MOUSE_ICON_BUTTON_CALLBACK(df_plat->root, button, 0);
    return EM_TRUE;
}

EM_BOOL Emscripten_on_wheel(int eventType, const EmscriptenWheelEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	DF_MOUSE_ICON_SCROLL_CALLBACK(df_plat->root, E->deltaX, E->deltaY);

    return EM_TRUE;
}

EM_BOOL Emscripten_on_touchstart(int eventType, const EmscriptenTouchEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	if (!(df_plat->root->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_PRESSED_FLAG)) return EM_TRUE;

    size_t i;
    for (i = 0; i < (size_t)E->numTouches; i++) {
        DF_MOUSE_ICON_MOTION_CALLBACK(df_plat->root, E->touches[i].targetX, E->touches[i].targetY);
		df_raw_motion_callback(df_plat->root, 0, 0);
	    DF_MOUSE_ICON_BUTTON_CALLBACK(df_plat->root, DF_MOUSE_LEFT, 1);
    }

	return EM_TRUE;
}

EM_BOOL Emscripten_on_touchmove(int eventType, const EmscriptenTouchEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	if (!(df_plat->root->internal.enabledEvents & DF_EVENT_MOUSE_MOTION_FLAG)) return EM_TRUE;

    size_t i;
    for (i = 0; i < (size_t)E->numTouches; i++) {
        DF_MOUSE_ICON_MOTION_CALLBACK(df_plat->root, E->touches[i].targetX, E->touches[i].targetY);
		df_raw_motion_callback(df_plat->root, 0, 0);
    }
    return EM_TRUE;
}

EM_BOOL Emscripten_on_touchend(int eventType, const EmscriptenTouchEvent* E, void* userData) {
	DF_UNUSED(eventType); DF_UNUSED(userData);

	if (!(df_plat->root->internal.enabledEvents & DF_EVENT_MOUSE_BUTTON_RELEASED_FLAG)) return EM_TRUE;

    size_t i;
    for (i = 0; i < (size_t)E->numTouches; i++) {
		DF_MOUSE_ICON_MOTION_CALLBACK(df_plat->root, E->touches[i].targetX, E->touches[i].targetY);
		df_raw_motion_callback(df_plat->root, 0, 0);
		DF_MOUSE_ICON_BUTTON_CALLBACK(df_plat->root, DF_MOUSE_LEFT, 0);
    }
	return EM_TRUE;
}

EM_BOOL Emscripten_on_touchcancel(int eventType, const EmscriptenTouchEvent* E, void* userData) { DF_UNUSED(eventType); DF_UNUSED(userData); return EM_TRUE; }

DF_Key DF_WASMPhysicalToDF(u32 hash);

void EMSCRIPTEN_KEEPALIVE df_handle_key_event(char* code, u32 codepoint, DF_Bool press) {
	const char* iCode = code;

	u32 hash = 0;
	while(*iCode) hash = ((hash ^ 0x7E057D79U) << 3) ^ (unsigned int)*iCode++;

	u32 physicalKey = DF_WASMPhysicalToDF(hash);

	DF_KEY_CALLBACK(df_plat->root, physicalKey, df_plat->root->internal.mod,  df_is_key_down((u8)physicalKey) && press, press);
	if (press) {
;		DF_KEY_CHAR_CALLBACK(df_plat->root, codepoint);
	}
}

void EMSCRIPTEN_KEEPALIVE df_handle_key_mods(DF_Bool capital, DF_Bool numlock, DF_Bool control, DF_Bool alt, DF_Bool shift, DF_Bool super, DF_Bool scroll) {
	DF_KEY_UPDATE_KEY_MODS_EX(df_plat->root, capital, numlock, control, alt, shift, super, scroll);
}

void EMSCRIPTEN_KEEPALIVE Emscripten_onDrop(char* file, size_t size) {
	df_data_drop_callback(df_plat->root, file, size, DF_DATA_FILE);
}

void EMSCRIPTEN_KEEPALIVE df_web_free(void* ptr) { free(ptr); }

void df_stop_check_events(void) {
	df_plat->stopCheckEvents_bool = DF_TRUE;
}

DF_Bool df_create_surface_ptr(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) {
	surface->data = data;
	surface->w = w;
	surface->h = h;
	surface->format = format;
	return DF_TRUE;
}

void df_window_blit_surface(DF_Window* win, DF_Surface* surface) {
	/* TODO: Needs fixing. */
	df_copy_image_data(surface->data, surface->w, DF_MIN(win->h, surface->h), DF_FORMAT_RGBA8, surface->data, surface->format, surface->convertFunc);
	EM_ASM_({
		var data = Module.HEAPU8.slice($0, $0 + $1 * $2 * 4);
		let context = document.getElementById("canvas").getContext("2d");
		let image = context.getImageData(0, 0, $1, $2);
		image.data.set(data);
		context.putImageData(image, 0, $4 - $2);
	}, surface->data, surface->w, surface->h, DF_MIN(win->h, surface->w), DF_MIN(win->h, surface->h));
}

void df_surface_free_ptr(DF_Surface* surface) { }

#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <stdio.h>

void EMSCRIPTEN_KEEPALIVE df_mkdir(char* name) { mkdir(name, 0755); }

void EMSCRIPTEN_KEEPALIVE df_write_file(const char *path, const char *data, size_t len) {
    FILE* file = fopen(path, "w+");
	if (file == NULL)
		return;

    fwrite(data, sizeof(char), len, file);
    fclose(file);
}

void DF_INIT_KEYCODES_PLATFORM(void) {
	df_plat->keycodes[DOM_VK_BACK_QUOTE] = DF_KEY_BACKTICK;
	df_plat->keycodes[DOM_VK_0] = DF_KEY_0;
	df_plat->keycodes[DOM_VK_1] = DF_KEY_1;
	df_plat->keycodes[DOM_VK_2] = DF_KEY_2;
	df_plat->keycodes[DOM_VK_3] = DF_KEY_3;
	df_plat->keycodes[DOM_VK_4] = DF_KEY_4;
	df_plat->keycodes[DOM_VK_5] = DF_KEY_5;
	df_plat->keycodes[DOM_VK_6] = DF_KEY_6;
	df_plat->keycodes[DOM_VK_7] = DF_KEY_7;
	df_plat->keycodes[DOM_VK_8] = DF_KEY_8;
	df_plat->keycodes[DOM_VK_9] = DF_KEY_9;
	df_plat->keycodes[DOM_VK_SPACE] = DF_KEY_SPACE;
	df_plat->keycodes[DOM_VK_A] = DF_KEY_A;
	df_plat->keycodes[DOM_VK_B] = DF_KEY_B;
	df_plat->keycodes[DOM_VK_C] = DF_KEY_C;
	df_plat->keycodes[DOM_VK_D] = DF_KEY_D;
	df_plat->keycodes[DOM_VK_E] = DF_KEY_E;
	df_plat->keycodes[DOM_VK_F] = DF_KEY_F;
	df_plat->keycodes[DOM_VK_G] = DF_KEY_G;
	df_plat->keycodes[DOM_VK_H] = DF_KEY_H;
	df_plat->keycodes[DOM_VK_I] = DF_KEY_I;
	df_plat->keycodes[DOM_VK_J] = DF_KEY_J;
	df_plat->keycodes[DOM_VK_K] = DF_KEY_K;
	df_plat->keycodes[DOM_VK_L] = DF_KEY_L;
	df_plat->keycodes[DOM_VK_M] = DF_KEY_M;
	df_plat->keycodes[DOM_VK_N] = DF_KEY_N;
	df_plat->keycodes[DOM_VK_O] = DF_KEY_O;
	df_plat->keycodes[DOM_VK_P] = DF_KEY_P;
	df_plat->keycodes[DOM_VK_Q] = DF_KEY_Q;
	df_plat->keycodes[DOM_VK_R] = DF_KEY_R;
	df_plat->keycodes[DOM_VK_S] = DF_KEY_S;
	df_plat->keycodes[DOM_VK_T] = DF_KEY_T;
	df_plat->keycodes[DOM_VK_U] = DF_KEY_U;
	df_plat->keycodes[DOM_VK_V] = DF_KEY_V;
	df_plat->keycodes[DOM_VK_W] = DF_KEY_W;
	df_plat->keycodes[DOM_VK_X] = DF_KEY_X;
	df_plat->keycodes[DOM_VK_Y] = DF_KEY_Y;
	df_plat->keycodes[DOM_VK_Z] = DF_KEY_Z;
	df_plat->keycodes[DOM_VK_PERIOD] = DF_KEY_PERIOD;
	df_plat->keycodes[DOM_VK_COMMA] = DF_KEY_COMMA;
	df_plat->keycodes[DOM_VK_SLASH] = DF_KEY_SLASH;
	df_plat->keycodes[DOM_VK_OPEN_BRACKET] = DF_KEY_BRACKET;
	df_plat->keycodes[DOM_VK_CLOSE_BRACKET] = DF_KEY_CLOSE_BRACKET;
	df_plat->keycodes[DOM_VK_SEMICOLON] = DF_KEY_SEMICOLON;
	df_plat->keycodes[DOM_VK_QUOTE] = DF_KEY_APOSTROPHE;
	df_plat->keycodes[DOM_VK_BACK_SLASH] = DF_KEY_BACK_SLASH;
	df_plat->keycodes[DOM_VK_RETURN] = DF_KEY_RETURN;
	df_plat->keycodes[DOM_VK_DELETE] = DF_KEY_DELETE;
	df_plat->keycodes[DOM_VK_NUM_LOCK] = DF_KEY_NUM_LOCK;
	df_plat->keycodes[DOM_VK_DIVIDE] = DF_KEY_PAD_SLASH;
	df_plat->keycodes[DOM_VK_ADD] = DF_KEY_PAD_PLUS;
	df_plat->keycodes[DOM_VK_MULTIPLY] = DF_KEY_PAD_MULTIPLY;
	df_plat->keycodes[DOM_VK_SUBTRACT] = DF_KEY_PAD_MINUS;
	df_plat->keycodes[DOM_VK_NUMPAD1] = DF_KEY_PAD1;
	df_plat->keycodes[DOM_VK_NUMPAD2] = DF_KEY_PAD2;
	df_plat->keycodes[DOM_VK_NUMPAD3] = DF_KEY_PAD3;
	df_plat->keycodes[DOM_VK_NUMPAD4] = DF_KEY_PAD4;
	df_plat->keycodes[DOM_VK_NUMPAD5] = DF_KEY_PAD5;
	df_plat->keycodes[DOM_VK_NUMPAD6] = DF_KEY_PAD6;
	df_plat->keycodes[DOM_VK_NUMPAD7] = DF_KEY_PAD7;
	df_plat->keycodes[DOM_VK_NUMPAD8] = DF_KEY_PAD8;
	df_plat->keycodes[DOM_VK_NUMPAD9] = DF_KEY_PAD9;
	df_plat->keycodes[DOM_VK_NUMPAD0] = DF_KEY_PAD0;
	df_plat->keycodes[DOM_VK_DECIMAL] = DF_KEY_PAD_PERIOD;
	df_plat->keycodes[DOM_VK_RETURN] = DF_KEY_PAD_RETURN;
	df_plat->keycodes[DOM_VK_HYPHEN_MINUS] = DF_KEY_MINUS;
	df_plat->keycodes[DOM_VK_EQUALS] = DF_KEY_EQUALS;
	df_plat->keycodes[DOM_VK_BACK_SPACE] = DF_KEY_BACK_SPACE;
	df_plat->keycodes[DOM_VK_TAB] = DF_KEY_TAB;
	df_plat->keycodes[DOM_VK_CAPS_LOCK] = DF_KEY_CAPS_LOCK;
	df_plat->keycodes[DOM_VK_SHIFT] = DF_KEY_SHIFT_L;
	df_plat->keycodes[DOM_VK_CONTROL] = DF_KEY_CONTROL_L;
	df_plat->keycodes[DOM_VK_ALT] = DF_KEY_ALT_L;
	df_plat->keycodes[DOM_VK_META] = DF_KEY_SUPER_L;
	df_plat->keycodes[DOM_VK_F1] = DF_KEY_F1;
	df_plat->keycodes[DOM_VK_F2] = DF_KEY_F2;
	df_plat->keycodes[DOM_VK_F3] = DF_KEY_F3;
	df_plat->keycodes[DOM_VK_F4] = DF_KEY_F4;
	df_plat->keycodes[DOM_VK_F5] = DF_KEY_F5;
	df_plat->keycodes[DOM_VK_F6] = DF_KEY_F6;
	df_plat->keycodes[DOM_VK_F7] = DF_KEY_F7;
	df_plat->keycodes[DOM_VK_F8] = DF_KEY_F8;
	df_plat->keycodes[DOM_VK_F9] = DF_KEY_F9;
	df_plat->keycodes[DOM_VK_F10] = DF_KEY_F10;
	df_plat->keycodes[DOM_VK_F11] = DF_KEY_F11;
	df_plat->keycodes[DOM_VK_F12] = DF_KEY_F12;
	df_plat->keycodes[DOM_VK_F13] = DF_KEY_F13;
	df_plat->keycodes[DOM_VK_F14] = DF_KEY_F14;
	df_plat->keycodes[DOM_VK_F15] = DF_KEY_F15;
	df_plat->keycodes[DOM_VK_F16] = DF_KEY_F16;
	df_plat->keycodes[DOM_VK_F17] = DF_KEY_F17;
	df_plat->keycodes[DOM_VK_F18] = DF_KEY_F18;
	df_plat->keycodes[DOM_VK_F19] = DF_KEY_F19;
	df_plat->keycodes[DOM_VK_F20] = DF_KEY_F20;
	df_plat->keycodes[DOM_VK_F21] = DF_KEY_F21;
	df_plat->keycodes[DOM_VK_F22] = DF_KEY_F22;
	df_plat->keycodes[DOM_VK_F23] = DF_KEY_F23;
	df_plat->keycodes[DOM_VK_F24] = DF_KEY_F24;
	df_plat->keycodes[DOM_VK_UP] = DF_KEY_UP;
	df_plat->keycodes[DOM_VK_DOWN] = DF_KEY_DOWN;
	df_plat->keycodes[DOM_VK_LEFT] = DF_KEY_LEFT;
	df_plat->keycodes[DOM_VK_RIGHT] = DF_KEY_RIGHT;
	df_plat->keycodes[DOM_VK_INSERT] = DF_KEY_INSERT;
	df_plat->keycodes[DOM_VK_END] = DF_KEY_END;
	df_plat->keycodes[DOM_VK_PAGE_UP] = DF_KEY_PAGE_UP;
	df_plat->keycodes[DOM_VK_PAGE_DOWN] = DF_KEY_PAGE_DOWN;
	df_plat->keycodes[DOM_VK_ESCAPE] = DF_KEY_ESCAPE;
	df_plat->keycodes[DOM_VK_HOME] = DF_KEY_HOME;
	df_plat->keycodes[DOM_VK_SCROLL_LOCK] = DF_KEY_SCROLL_LOCK;
	df_plat->keycodes[DOM_VK_PRINTSCREEN] = DF_KEY_PRINT_SCREEN;
	df_plat->keycodes[DOM_VK_PAUSE] = DF_KEY_PAUSE;
	df_plat->keycodes[DOM_VK_F13]  = DF_KEY_F13;
	df_plat->keycodes[DOM_VK_F14]  = DF_KEY_F14;
	df_plat->keycodes[DOM_VK_F15]  = DF_KEY_F15;
	df_plat->keycodes[DOM_VK_F16]  = DF_KEY_F16;
	df_plat->keycodes[DOM_VK_F17]  = DF_KEY_F17;
	df_plat->keycodes[DOM_VK_F18]  = DF_KEY_F18;
	df_plat->keycodes[DOM_VK_F19]  = DF_KEY_F19;
	df_plat->keycodes[DOM_VK_F20]  = DF_KEY_F20;
	df_plat->keycodes[DOM_VK_F21]  = DF_KEY_F21;
	df_plat->keycodes[DOM_VK_F22]  = DF_KEY_F22;
	df_plat->keycodes[DOM_VK_F23]  = DF_KEY_F23;
	df_plat->keycodes[DOM_VK_F24]  = DF_KEY_F24;
	df_plat->keycodes[DOM_VK_CONTEXT_MENU] = DF_KEY_MENU;
}

i32 DF_INIT_PLATFORM(const char* className, DF_InitFlags flags) {
	DF_UNUSED(className); DF_UNUSED(flags);
	DF_MonitorNode* node = NULL;
	DF_Monitor monitor;

	monitor.name[0] = '\0';

	monitor.x = 0;
	monitor.y = 0;

	monitor.pixelRatio = EM_ASM_DOUBLE({return window.devicePixelRatio || 1;});
	monitor.mode.w = EM_ASM_INT({return window.innerWidth || 0;});
	monitor.mode.h = EM_ASM_INT({return window.innerHeight || 0;});

	monitor.physW = (float)DF_ROUND((float)monitor.mode.w * monitor.pixelRatio);
	monitor.physH = (float)DF_ROUND((float)monitor.mode.h * monitor.pixelRatio);

	float dpi = 96.0f * monitor.pixelRatio;
	monitor.scaleX = dpi / 96.0f;
	monitor.scaleY = dpi / 96.0f;

	df_split_bpp(32, &monitor.mode);

	monitor.mode.refreshRate = 0;

	node = df_monitors_add(&monitor);
	if (node != NULL) {
		df_plat->monitors.primary = node;
		df_monitor_callback(df_plat->root, &node->mon, DF_TRUE);
	}

	return 0;
}

DF_Window* df_create_window_platform(const char* name, DF_WindowFlags flags, DF_Window* win) {
	emscripten_set_canvas_element_size("#canvas", win->w, win->h);
	emscripten_set_window_title(name);

	/* load callbacks */
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, Emscripten_on_resize);
    emscripten_set_fullscreenchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, EM_FALSE, Emscripten_on_fullscreenchange);
    emscripten_set_mousemove_callback("#canvas", NULL, EM_FALSE, Emscripten_on_mousemove);
    emscripten_set_touchstart_callback("#canvas", NULL, EM_FALSE, Emscripten_on_touchstart);
    emscripten_set_touchend_callback("#canvas", NULL, EM_FALSE, Emscripten_on_touchend);
    emscripten_set_touchmove_callback("#canvas", NULL, EM_FALSE, Emscripten_on_touchmove);
    emscripten_set_touchcancel_callback("#canvas", NULL, EM_FALSE, Emscripten_on_touchcancel);
    emscripten_set_mousedown_callback("#canvas", NULL, EM_FALSE, Emscripten_on_mousedown);
    emscripten_set_mouseup_callback("#canvas", NULL, EM_FALSE, Emscripten_on_mouseup);
    emscripten_set_wheel_callback("#canvas", NULL, EM_FALSE, Emscripten_on_wheel);
    emscripten_set_focusin_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, Emscripten_on_focusin);
    emscripten_set_focusout_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, Emscripten_on_focusout);

	if (flags & DF_WINDOW_ALLOW_DND)  {
		win->internal.flags |= DF_WINDOW_ALLOW_DND;
	}

	EM_ASM({
		window.addEventListener("keydown",
			(event) => {
				var code = stringToNewUTF8(event.code);
				Module.df_wasm_handle_key_mods(event.getModifierState("CapsLock"), event.getModifierState("NumLock"), event.getModifierState("Control"), event.getModifierState("Alt"), event.getModifierState("Shift"), event.getModifierState("Meta"), event.getModifierState("ScrollLock"));

				var codepoint = event.key.charCodeAt(0);
				if(codepoint < 0x7f && event.key.length > 1) {
					codepoint = 0;
				}

				Module.df_wasm_handle_key_event(code, codepoint, 1);
				Module.df_wasm_free(code);
			},
		true);
		window.addEventListener("keyup",
			(event) => {
				var code = stringToNewUTF8(event.code);
				Module.df_wasm_handle_key_mods(event.getModifierState("CapsLock"), event.getModifierState("NumLock"), event.getModifierState("Control"), event.getModifierState("Alt"), event.getModifierState("Shift"), event.getModifierState("Meta"), event.getModifierState("ScrollLock"));
				Module.df_wasm_handle_key_event(code, 0, 0);
				Module.df_wasm_free(code);
			},
		true);
	});

    EM_ASM({
		var canvas = document.getElementById('canvas');
        canvas.addEventListener('drop', function(e) {
            e.preventDefault();
            if (e.dataTransfer.file < 0)
				return;

			var count = e.dataTransfer.files.length;

			/* Read and save the files to emscripten's files */
			var drop_dir = '.rgfw_dropped_files';
			Module.df_wasm_mkdir(drop_dir);

			for (var i = 0; i < count; i++) {
				var file = e.dataTransfer.files[i];

				var path = '/' + drop_dir + '/' + file.name.replace("//", '_');
				var reader = new FileReader();

				reader.onloadend = (e) => {
					if (reader.readyState != 2) {
						out('failed to read dropped file: '+file.name+': '+reader.error);
					}
					else {
						var data = e.target.result;

						Module.df_wasm_write_file(path, new Uint8Array(data), file.size);
					}
				};

				reader.readAsArrayBuffer(file);
				var filename = stringToNewUTF8(path);

				Module._Emscripten_onDrop(filename, path.length + 1);
				free(filename);
			}

        }, true);

        canvas.addEventListener('dragover', function(e) { e.preventDefault(); return false; }, true);
    });

	return win;
}

DF_Key df_physical_to_mapped_key(DF_Key key) {
	return key;
}

DF_Bool df_window_fetch_size(DF_Window* win, i32* w, i32* h) {
	return df_window_get_size(win, w, h);
}

void df_poll_events(void) {
	static int using_asyncify = -1;
	if (using_asyncify == -1) using_asyncify = EM_ASM_INT({ return (typeof Asyncify !== 'undefined') || ('Asyncify' in Module); });

	df_reset_prev_state();
	if (using_asyncify) {
		emscripten_sleep(0);
	}
}

void df_window_resize_platform(DF_Window* win, i32 w, i32 h) {
	DF_UNUSED(win);
	emscripten_set_canvas_element_size("#canvas", w, h);
}

df_mouse* df_create_mouse_standard(DF_MouseIcon mouse) {
	char* cursorName = NULL;

	switch (mouse) {
		case DF_MOUSE_ICON_NORMAL:       cursorName = (char*)"default"; break;
		case DF_MOUSE_ICON_ARROW:        cursorName = (char*)"default"; break;
		case DF_MOUSE_ICON_IBEAM:        cursorName = (char*)"text"; break;
		case DF_MOUSE_ICON_CROSSHAIR:    cursorName = (char*)"crosshair"; break;
		case DF_MOUSE_ICON_POINTING_HAND: cursorName = (char*)"pointer"; break;
		case DF_MOUSE_ICON_RESIZE_EW:     cursorName = (char*)"ew-resize"; break;
		case DF_MOUSE_ICON_RESIZE_NS:     cursorName = (char*)"ns-resize"; break;
		case DF_MOUSE_ICON_RESIZE_NWSE:   cursorName = (char*)"nwse-resize"; break;
		case DF_MOUSE_ICON_RESIZE_NESW:   cursorName = (char*)"nesw-resize"; break;
		case DF_MOUSE_ICON_RESIZE_NW:     cursorName = (char*)"nw-resize"; break;
		case DF_MOUSE_ICON_RESIZE_N:      cursorName = (char*)"n-resize"; break;
		case DF_MOUSE_ICON_RESIZE_NE:     cursorName = (char*)"ne-resize"; break;
		case DF_MOUSE_ICON_RESIZE_E:      cursorName = (char*)"e-resize"; break;
		case DF_MOUSE_ICON_RESIZE_SE:     cursorName = (char*)"se-resize"; break;
		case DF_MOUSE_ICON_RESIZE_S:      cursorName = (char*)"s-resize"; break;
		case DF_MOUSE_ICON_RESIZE_SW:     cursorName = (char*)"sw-resize"; break;
		case DF_MOUSE_ICON_RESIZE_W:      cursorName = (char*)"w-resize"; break;
		case DF_MOUSE_ICON_RESIZE_ALL:    cursorName = (char*)"move"; break;
		case DF_MOUSE_ICON_NOT_ALLOWED:   cursorName = (char*)"not-allowed"; break;
		case DF_MOUSE_ICON_WAIT:         cursorName = (char*)"wait"; break;
		case DF_MOUSE_ICON_PROGRESS:     cursorName = (char*)"progress"; break;
		default:                     return NULL;
	}

	return (df_mouse*)cursorName;
}

/* NOTE: I don't know if this is possible */
void df_window_move_mouse(DF_Window* win, i32 x, i32 y) { DF_UNUSED(win); DF_UNUSED(x); DF_UNUSED(y); }
/* this one might be possible but it looks iffy */
df_mouse* df_create_mouse(u8* data, i32 w, i32 h, DF_Format format) { DF_UNUSED(data); DF_UNUSED(w); DF_UNUSED(h); DF_UNUSED(format); return NULL; }

DF_Bool df_window_set_mouse_platform(DF_Window* win, df_mouse* mouse) {
	DF_ASSERT(win != NULL);
	DF_ASSERT(mouse != NULL);

	EM_ASM( { document.getElementById("canvas").style.cursor = UTF8ToString($0); }, (char*)mouse);
	return DF_TRUE;
}
void df_free_mouse(df_mouse* mouse) { DF_UNUSED(mouse); }

void df_window_show_mouse(DF_Window* win, DF_Bool show) {
	df_window_show_mouse_flags(win, show);
	if (show)
		df_window_set_mouse_default(win);
	else
		EM_ASM(document.getElementById('canvas').style.cursor = 'none';);
}

DF_Bool df_get_global_mouse(i32* x, i32* y) {
    if(x) *x = EM_ASM_INT({
        return window.mouseX || 0;
    });
    if (y) *y = EM_ASM_INT({
        return window.mouseY || 0;
    });
    return DF_TRUE;
}

void df_window_set_mouse_passthrough(DF_Window* win, DF_Bool passthrough) {
	DF_UNUSED(win);

    EM_ASM_({
        var canvas = document.getElementById('canvas');
        if ($0) {
            canvas.style.pointerEvents = 'none';
        } else {
            canvas.style.pointerEvents = 'auto';
        }
    }, passthrough);
}

DF_Bool df_write_clipboard(const DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);
	EM_ASM({ navigator.clipboard.writeText(UTF8ToString($0)); }, data->data);
	return DF_TRUE;
}


DF_Bool df_read_clipboard_ptr(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data) {
	DF_ASSERT(data != NULL);
	DF_UNUSED(buffer); DF_UNUSED(capacity);

	if (requestedType != DF_DATA_TEXT) return DF_FALSE;

	/*
		placeholder code for later
		I'm not sure if this is possible do the the async stuff
	*/
	return DF_FALSE;
}

#ifdef DF_OPENGL
DF_Bool df_load_gl(void) { return DF_TRUE; }

DF_Bool df_create_context_ptr_open_gl(DF_GlContext* ctx, DF_GlHints* hints) {
	EmscriptenWebGLContextAttributes attrs;
	emscripten_webgl_init_context_attributes(&attrs);
	attrs.alpha = hints->alpha;
	attrs.depth = hints->depth;
	attrs.stencil = hints->stencil;
	attrs.antialias = hints->samples;
	attrs.premultipliedAlpha = EM_TRUE;
	attrs.preserveDrawingBuffer = EM_FALSE;

	if (hints->doubleBuffer == 0)
		attrs.renderViaOffscreenBackBuffer = 0;
	else
		attrs.renderViaOffscreenBackBuffer = hints->auxBuffers;

	attrs.failIfMajorPerformanceCaveat = EM_FALSE;

	attrs.enableExtensionsByDefault = EM_TRUE;

	if (hints->profile == DF_GL_WEB) {
		attrs.majorVersion = (hints->major == 0) ? 1 : hints->major;
		attrs.minorVersion = hints->minor;
	} else {
		attrs.majorVersion = (hints->major == 0) ? 1 : ( (hints->major > 1) ? hints->major - 1 : hints->major );
		attrs.minorVersion = hints->minor;
	}

	attrs.explicitSwapControl = EM_TRUE;
	ctx->ctx = emscripten_webgl_create_context("#canvas", &attrs);

	if (ctx->ctx == 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_WARNING_OPEN_GL, "WebGL: Failed to create an OpenGL Context with explicit swap control.");
		attrs.explicitSwapControl = EM_FALSE;
		ctx->ctx = emscripten_webgl_create_context("#canvas", &attrs);
	}

	if (ctx->ctx == 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to create an OpenGL Context with the requested attributes, falling back to defaults.");
		ctx->ctx = emscripten_webgl_create_context("#canvas", &attrs);
	}

	if (ctx->ctx == 0) {
		df_debug_callback(DF_DEBUG_ERROR, DF_ERR_OPEN_GL_CONTEXT, "Failed to create an OpenGL Context.");
		return DF_FALSE;
	}

	emscripten_webgl_make_context_current(ctx->ctx);

	#ifdef LEGACY_GL_EMULATION
	EM_ASM("Module.useWebGL = true; GLImmediate.init();");
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context initalized.");
    #endif

	return DF_TRUE;
}

DF_Bool df_window_set_context_open_gl(DF_Window* win, DF_GlContext* ctx) {
	DF_ASSERT(win);
	if (ctx == NULL && win->src.ctx.native != NULL) {
		win->src.ctx.native = NULL;

		df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface freed.");
		return DF_TRUE;
	}

	win->src.ctx.native = ctx;
	win->src.gfxType = df_gfx_native_open_gl;

	df_window_swap_interval_open_gl(win, 0);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL surface initalized.");
	return DF_TRUE;
}

void df_delete_context_ptr_open_gl(DF_GlContext* ctx) {
	emscripten_webgl_destroy_context(ctx->ctx);
	df_debug_callback(DF_DEBUG_INFO, DF_INFO_OPEN_GL, "OpenGL context freed.");
}

void df_window_make_current_context_open_gl(DF_Window* win) {
	if (win) DF_ASSERT(win->src.ctx.native);
	if (win == NULL)
	    emscripten_webgl_make_context_current(0);
	else
	    emscripten_webgl_make_context_current(win->src.ctx.native->ctx);
}

void df_window_swap_buffers_open_gl(DF_Window* win) {
	DF_ASSERT(win && win->src.ctx.native);
	emscripten_webgl_commit_frame();
}
void* df_get_current_context_open_gl(void) { return (void*)emscripten_webgl_get_current_context(); }
void* df_get_current_surface_open_gl(void) { return (void*)emscripten_webgl_get_current_context(); }
void* df_window_get_surface_open_gl(DF_Window* win) { return (win->src.ctx.native == NULL) ? NULL : (void*)win->src.ctx.native->ctx; }

DF_Bool df_extension_supported_platform_open_gl(const char* extension, size_t len) {
    return EM_ASM_INT({
        var ext = UTF8ToString($0, $1);
        var canvas = document.querySelector('canvas');
        var gl = canvas.getContext('webgl') || canvas.getContext('experimental-webgl');
        if (!gl) return 0;

        var supported = gl.getSupportedExtensions();
        return supported && supported.includes(ext) ? 1 : 0;
    }, extension, len);
    return DF_FALSE;
}

df_proc df_get_proc_address_open_gl(const char* procname) {
    return (df_proc)emscripten_webgl_get_proc_address(procname);
    return NULL;
}

#endif

void df_window_swap_interval_open_gl(DF_Window* win, i32 swapInterval) { DF_UNUSED(win); DF_UNUSED(swapInterval); }

void df_deinit_platform(void) { }

void df_window_close_platform(DF_Window* win) { }

int df_inner_width(void) {   return EM_ASM_INT({ return window.innerWidth; });  }
int df_inner_height(void) {  return EM_ASM_INT({ return window.innerHeight; });  }

void df_window_set_raw_mouse_mode_platform(DF_Window* win, DF_Bool state) {
	DF_UNUSED(win); DF_UNUSED(state);
}

void df_window_capture_mouse_platform(DF_Window* win, DF_Bool state) {
	DF_UNUSED(win);
	if (state) {
		emscripten_request_pointerlock("#canvas", 1);
	} else {
		emscripten_exit_pointerlock();
	}
}

void df_window_set_name(DF_Window* win, const char* name) {
	DF_UNUSED(win);
	if (name == NULL) name = "\0";

	emscripten_set_window_title(name);
}

void df_window_maximize_platform(DF_Window* win) {
	DF_Monitor* mon = df_window_get_monitor(win);
	if (mon != NULL) {
		df_window_resize(win, mon->mode.w, mon->mode.h);
	}

	df_window_move(win, 0, 0);
}

void df_window_set_fullscreen_platform(DF_Window* win, DF_Bool fullscreen) {
	if (fullscreen) {
		EM_ASM( Module.requestFullscreen(false, true); );
		return;
	}
	EM_ASM( Module.exitFullscreen(false, true); );
}

void df_window_set_opacity(DF_Window* win, u8 opacity) {
	DF_UNUSED(win);
	EM_ASM({
		var element = document.getElementById("canvas");
		if (element)
		  element.style.opacity = $1;
	  }, "elementId", opacity);
}

#ifdef DF_WEBGPU
WGPUSurface df_window_create_surface_web_gpu(DF_Window* window, WGPUInstance instance) {
	WGPUSurfaceDescriptor surfaceDesc = {0};
	WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvasDesc = {0};
    canvasDesc.chain.sType = WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector;
    canvasDesc.selector = (WGPUStringView){.data = "#canvas", .length = 7};

    surfaceDesc.nextInChain = &canvasDesc.chain;
    return wgpuInstanceCreateSurface(instance, &surfaceDesc);
}
#endif

DF_Key DF_WASMPhysicalToDF(u32 hash) {
	switch(hash) {             /* 0x0000 */
		case 0x67243A2DU /* Escape             */: return DF_KEY_ESCAPE;               /* 0x0001 */
		case 0x67251058U /* Digit0             */: return DF_KEY_0;                    /* 0x0002 */
		case 0x67251059U /* Digit1             */: return DF_KEY_1;                    /* 0x0003 */
		case 0x6725105AU /* Digit2             */: return DF_KEY_2;                    /* 0x0004 */
		case 0x6725105BU /* Digit3             */: return DF_KEY_3;                    /* 0x0005 */
		case 0x6725105CU /* Digit4             */: return DF_KEY_4;                    /* 0x0006 */
		case 0x6725105DU /* Digit5             */: return DF_KEY_5;                    /* 0x0007 */
		case 0x6725105EU /* Digit6             */: return DF_KEY_6;                    /* 0x0008 */
		case 0x6725105FU /* Digit7             */: return DF_KEY_7;                    /* 0x0009 */
		case 0x67251050u /* Digit8             */: return DF_KEY_8;                    /* 0x000A */
		case 0x67251051U /* Digit9             */: return DF_KEY_9;                    /* 0x000B */
		case 0x92E14DD3U /* Minus              */: return DF_KEY_MINUS;                /* 0x000C */
		case 0x92E1FBACU /* Equal              */: return DF_KEY_EQUALS;                /* 0x000D */
		case 0x36BF1CB5U /* Backspace          */: return DF_KEY_BACK_SPACE;            /* 0x000E */
		case 0x7B8E51E2U  /* Tab                */: return DF_KEY_TAB;                  /* 0x000F */
		case 0x2C595B51U /* KeyQ               */: return DF_KEY_Q;                    /* 0x0010 */
		case 0x2C595B57U /* KeyW               */: return DF_KEY_W;                    /* 0x0011 */
		case 0x2C595B45U /* KeyE               */: return DF_KEY_E;                    /* 0x0012 */
		case 0x2C595B52U /* KeyR               */: return DF_KEY_R;                    /* 0x0013 */
		case 0x2C595B54U /* KeyT               */: return DF_KEY_T;                    /* 0x0014 */
		case 0x2C595B59U /* KeyY               */: return DF_KEY_Y;                    /* 0x0015 */
		case 0x2C595B55U /* KeyU               */: return DF_KEY_U;                    /* 0x0016 */
		case 0x2C595B49U /* KeyI               */: return DF_KEY_I;                    /* 0x0017 */
		case 0x2C595B4FU /* KeyO               */: return DF_KEY_O;                    /* 0x0018 */
		case 0x2C595B50U /* KeyP               */: return DF_KEY_P;                    /* 0x0019 */
		case 0x45D8158CU /* BracketLeft        */: return DF_KEY_CLOSE_BRACKET;         /* 0x001A */
		case 0xDEEABF7CU /* BracketRight       */: return DF_KEY_BRACKET;        /* 0x001B */
		case 0x92E1C5D2U /* Enter              */: return DF_KEY_RETURN;                /* 0x001C */
		case 0xE058958CU /* ControlLeft        */: return DF_KEY_CONTROL_L;         /* 0x001D */
		case 0x2C595B41U /* KeyA               */: return DF_KEY_A;                    /* 0x001E */
		case 0x2C595B53U /* KeyS               */: return DF_KEY_S;                    /* 0x001F */
		case 0x2C595B44U /* KeyD               */: return DF_KEY_D;                    /* 0x0020 */
		case 0x2C595B46U /* KeyF               */: return DF_KEY_F;                    /* 0x0021 */
		case 0x2C595B47U /* KeyG               */: return DF_KEY_G;                    /* 0x0022 */
		case 0x2C595B48U /* KeyH               */: return DF_KEY_H;                    /* 0x0023 */
		case 0x2C595B4AU /* KeyJ               */: return DF_KEY_J;                    /* 0x0024 */
		case 0x2C595B4BU /* KeyK               */: return DF_KEY_K;                    /* 0x0025 */
		case 0x2C595B4CU /* KeyL               */: return DF_KEY_L;                    /* 0x0026 */
		case 0x2707219EU /* Semicolon          */: return DF_KEY_SEMICOLON;            /* 0x0027 */
		case 0x92E0B58DU /* Quote              */: return DF_KEY_APOSTROPHE;                /* 0x0028 */
		case 0x36BF358DU /* Backquote          */: return DF_KEY_BACKTICK;            /* 0x0029 */
		case 0x26B1958CU /* ShiftLeft          */: return DF_KEY_SHIFT_L;           /* 0x002A */
		case 0x36BF2438U /* Backslash          */: return DF_KEY_BACK_SLASH;            /* 0x002B */
		case 0x2C595B5AU /* KeyZ               */: return DF_KEY_Z;                    /* 0x002C */
		case 0x2C595B58U /* KeyX               */: return DF_KEY_X;                    /* 0x002D */
		case 0x2C595B43U /* KeyC               */: return DF_KEY_C;                    /* 0x002E */
		case 0x2C595B56U /* KeyV               */: return DF_KEY_V;                    /* 0x002F */
		case 0x2C595B42U /* KeyB               */: return DF_KEY_B;                    /* 0x0030 */
		case 0x2C595B4EU /* KeyN               */: return DF_KEY_N;                    /* 0x0031 */
		case 0x2C595B4DU /* KeyM               */: return DF_KEY_M;                    /* 0x0032 */
		case 0x92E1A1C1U /* Comma              */: return DF_KEY_COMMA;                /* 0x0033 */
		case 0x672FFAD4U /* Period             */: return DF_KEY_PERIOD;               /* 0x0034 */
		case 0x92E0A438U /* Slash              */: return DF_KEY_SLASH;                /* 0x0035 */
		case 0x5D64DA91U /* NumpadMultiply     */: return DF_KEY_PAD_MULTIPLY;
		case 0xC914958CU /* AltLeft            */: return DF_KEY_ALT_L;             /* 0x0038 */
		case 0x92E09CB5U /* Space              */: return DF_KEY_SPACE;                /* 0x0039 */
		case 0xB8FAE73BU  /* CapsLock           */: return DF_KEY_CAPS_LOCK;            /* 0x003A */
		case 0x7174B789U /* F1                 */: return DF_KEY_F1;                   /* 0x003B */
		case 0x7174B78AU /* F2                 */: return DF_KEY_F2;                   /* 0x003C */
		case 0x7174B78BU /* F3                 */: return DF_KEY_F3;                   /* 0x003D */
		case 0x7174B78CU /* F4                 */: return DF_KEY_F4;                   /* 0x003E */
		case 0x7174B78DU /* F5                 */: return DF_KEY_F5;                   /* 0x003F */
		case 0x7174B78EU /* F6                 */: return DF_KEY_F6;                   /* 0x0040 */
		case 0x7174B78FU /* F7                 */: return DF_KEY_F7;                   /* 0x0041 */
		case 0x7174B780U /* F8                 */: return DF_KEY_F8;                   /* 0x0042 */
		case 0x7174B781U /* F9                 */: return DF_KEY_F9;                   /* 0x0043 */
		case 0x7B8E57B0U  /* F10                */: return DF_KEY_F10;                  /* 0x0044 */
		case 0xC925FCDFU /* Numpad7            */: return DF_KEY_7;             /* 0x0047 */
		case 0xC925FCD0U /* Numpad8            */: return DF_KEY_PAD8;             /* 0x0048 */
		case 0xC925FCD1U /* Numpad9            */: return DF_KEY_PAD9;             /* 0x0049 */
		case 0x5EA3E8A4U /* NumpadSubtract     */: return DF_KEY_MINUS;      /* 0x004A */
		case 0xC925FCDCU /* Numpad4            */: return DF_KEY_PAD4;             /* 0x004B */
		case 0xC925FCDDU /* Numpad5            */: return DF_KEY_PAD5;             /* 0x004C */
		case 0xC925FCDEU /* Numpad6            */: return DF_KEY_PAD6;             /* 0x004D */
		case 0xC925FCD9U /* Numpad1            */: return DF_KEY_PAD1;             /* 0x004F */
		case 0xC925FCDAU /* Numpad2            */: return DF_KEY_PAD2;             /* 0x0050 */
		case 0xC925FCDBU /* Numpad3            */: return DF_KEY_PAD3;             /* 0x0051 */
		case 0xC925FCD8U /* Numpad0            */: return DF_KEY_PAD0;             /* 0x0052 */
		case 0x95852DACU /* NumpadDecimal      */: return DF_KEY_PERIOD;       /* 0x0053 */
		case 0x7B8E57B1U  /* F11                */: return DF_KEY_F11;                  /* 0x0057 */
		case 0x7B8E57B2U  /* F12                */: return DF_KEY_F12;                  /* 0x0058 */
		case 0x7B8E57B3U /* F13                */: return DF_KEY_F13;                  /* 0x0064 */
		case 0x7B8E57B4U /* F14                */: return DF_KEY_F14;                  /* 0x0065 */
		case 0x7B8E57B5U /* F15                */: return DF_KEY_F15;                  /* 0x0066 */
		case 0x7B8E57B6U /* F16                */: return DF_KEY_F16;                  /* 0x0067 */
		case 0x7B8E57B7U /* F17                */: return DF_KEY_F17;                  /* 0x0068 */
		case 0x7B8E57B8U /* F18                */: return DF_KEY_F18;                  /* 0x0069 */
		case 0x7B8E57B9U /* F19                */: return DF_KEY_F19;                  /* 0x006A */
		case 0x7B8E57A8U /* F20                */: return DF_KEY_F20;                  /* 0x006B */
		case 0x7B8E57A9U /* F21                */: return DF_KEY_F21;                  /* 0x006C */
		case 0x7B8E57AAU /* F22                */: return DF_KEY_F22;                  /* 0x006D */
		case 0x7B8E57ABU /* F23                */: return DF_KEY_F23;                  /* 0x006E */
		case 0x7393FBACU /* NumpadEqual        */: return DF_KEY_PAD_RETURN;
		case 0xB88EBF7CU  /* AltRight           */: return DF_KEY_ALT_R;            /* 0xE038 */
		case 0xC925873BU /* NumLock            */: return DF_KEY_NUM_LOCK;             /* 0xE045 */
		case 0x2C595F45U /* Home               */: return DF_KEY_HOME;                 /* 0xE047 */
		case 0xC91BB690U /* ArrowUp            */: return DF_KEY_UP;             /* 0xE048 */
		case 0x672F9210U /* PageUp             */: return DF_KEY_PAGE_UP;              /* 0xE049 */
		case 0x3799258CU /* ArrowLeft          */: return DF_KEY_LEFT;           /* 0xE04B */
		case 0x4CE33F7CU /* ArrowRight         */: return DF_KEY_RIGHT;          /* 0xE04D */
		case 0x7B8E55DCU  /* End                */: return DF_KEY_END;                  /* 0xE04F */
		case 0x3799379EU /* ArrowDown          */: return DF_KEY_DOWN;           /* 0xE050 */
		case 0xBA90179EU /* PageDown           */: return DF_KEY_PAGE_DOWN;            /* 0xE051 */
		case 0x6723CB2CU /* Insert             */: return DF_KEY_INSERT;               /* 0xE052 */
		case 0x6725C50DU /* Delete             */: return DF_KEY_DELETE;               /* 0xE053 */
		case 0x6723658CU /* OSLeft             */: return DF_KEY_SUPER_L;              /* 0xE05B */
		case 0x39643F7CU /* MetaRight          */: return DF_KEY_SUPER_R;           /* 0xE05C */
		case 0x380B9C8CU /* NumpadAdd          */: return DF_KEY_PAD_PLUS;           /* 0x004E */
        case 0x92E08B35U /* Pause              */: return DF_KEY_PAUSE;                /* 0x0045 */
        case 0xCC1E198EU /* PrintScreen        */: return DF_KEY_PRINT_SCREEN;         /* 0x0054 */
        case 0xCDED173BU /* ScrollLock         */: return DF_KEY_SCROLL_LOCK;          /* 0x0046 */
        case 0x7393C5D2U /* NumpadEnter        */: return DF_KEY_PAD_RETURN;         /* 0xE01C */
        case 0xE00E97CDU /* ContextMenu        */: return DF_KEY_MENU;         /* 0xE05D */
        case 0x6CB5328DU /* NumpadDivide       */: return DF_KEY_PAD_SLASH;        /* 0xE035 */
 		case 0xC5A6BF7CU /* ShiftRight         */: return DF_KEY_SHIFT_R;          /* 0x0036 */
		default: return DOM_PK_UNKNOWN;
	}

	return 0;
}

DF_Monitor* df_window_get_monitor(DF_Window* win) {
	DF_UNUSED(win);
	return df_get_primary_monitor();
}

/* unsupported functions */
void df_poll_monitors(void) { }
void df_monitor_node_free(DF_MonitorNode* node) { DF_UNUSED(node); }
void df_window_focus(DF_Window* win) { DF_UNUSED(win); }
void df_window_raise(DF_Window* win) { DF_UNUSED(win); }
DF_Bool df_monitor_request_mode(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) { DF_UNUSED(mon); DF_UNUSED(mode); DF_UNUSED(request); return DF_FALSE; }
DF_Bool df_monitor_get_workarea(DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) { DF_UNUSED(monitor); DF_UNUSED(x); DF_UNUSED(width); DF_UNUSED(height); return DF_FALSE; }
size_t df_monitor_get_gamma_ramp_ptr(DF_Monitor* monitor, DF_GammaRamp* ramp) { DF_UNUSED(monitor); DF_UNUSED(ramp); return 0; }
DF_Bool df_monitor_set_gamma_ramp(DF_Monitor* monitor, DF_GammaRamp* ramp) { DF_UNUSED(monitor); DF_UNUSED(ramp); return DF_FALSE; }
size_t df_monitor_get_modes_ptr(DF_Monitor* mon, DF_MonitorMode** modes) { DF_UNUSED(mon); DF_UNUSED(modes); return 0; }
DF_Bool df_monitor_set_mode(DF_Monitor* mon, DF_MonitorMode* mode) { DF_UNUSED(mon); DF_UNUSED(mode); return DF_FALSE; }
void df_window_move_platform(DF_Window* win, i32 x, i32 y) { DF_UNUSED(win);  DF_UNUSED(x); DF_UNUSED(y);  }
void df_window_set_aspect_ratio(DF_Window* win, i32 w, i32 h) { DF_UNUSED(win);  DF_UNUSED(w); DF_UNUSED(h);  }
void df_window_set_min_size(DF_Window* win, i32 w, i32 h) { DF_UNUSED(win); DF_UNUSED(w); DF_UNUSED(h);  }
void df_window_set_max_size(DF_Window* win, i32 w, i32 h) { DF_UNUSED(win);  DF_UNUSED(w); DF_UNUSED(h);  }
void df_window_minimize_platform(DF_Window* win) { DF_UNUSED(win); }
void df_window_restore_platform(DF_Window* win) { DF_UNUSED(win); }
void df_window_set_floating(DF_Window* win, DF_Bool floating) { DF_UNUSED(win); DF_UNUSED(floating); }
void df_window_set_border(DF_Window* win, DF_Bool border) { DF_UNUSED(win); DF_UNUSED(border);  }
void df_window_update_chrome(DF_Window* win) { DF_UNUSED(win);  }
DF_Bool df_window_set_icon_ex(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, DF_Icon type) { DF_UNUSED(win); DF_UNUSED(data); DF_UNUSED(w); DF_UNUSED(h); DF_UNUSED(format);  DF_UNUSED(type); return DF_FALSE;  }
void df_window_hide(DF_Window* win) { DF_UNUSED(win); }
void df_window_show_platform(DF_Window* win) {DF_UNUSED(win); }
void df_window_flash(DF_Window* win, DF_FlashRequest request) { DF_UNUSED(win); DF_UNUSED(request); }
DF_Bool df_window_is_hidden(DF_Window* win) { DF_UNUSED(win); return DF_FALSE; }
DF_Bool df_window_is_minimized(DF_Window* win) { DF_UNUSED(win); return DF_FALSE; }
DF_Bool df_window_is_maximized(DF_Window* win) { DF_UNUSED(win); return DF_FALSE; }
DF_Bool df_window_is_floating(DF_Window* win) { DF_UNUSED(win); return DF_FALSE; }
void df_wait_for_event(i32 waitMS) { DF_UNUSED(waitMS); }
#endif

/* end of web asm defines */

/*
	* DF function pointer backend, made to allow you to compile for Wayland but fallback to X11
*/
#ifdef DF_DYNAMIC
typedef DF_Window* (*df_create_window_platform_ptr)(const char* name, DF_WindowFlags flags, DF_Window* win);
typedef DF_Bool (*df_get_mouse_ptr)(i32* x, i32* y);
typedef DF_Key (*df_physical_to_mapped_key_ptr)(DF_Key key);
typedef void (*df_poll_events_ptr)(void);
typedef DF_Bool (*df_window_fetch_size_ptr)(DF_Window* win, i32* w, i32* h);
typedef void (*df_poll_monitors_ptr)(void);
typedef void (*df_monitor_node_free_ptr)(DF_MonitorNode* node);
typedef void (*df_window_move_ptr)(DF_Window* win, i32 x, i32 y);
typedef void (*df_window_resize_ptr)(DF_Window* win, i32 w, i32 h);
typedef void (*df_window_set_aspect_ratio_ptr)(DF_Window* win, i32 w, i32 h);
typedef void (*df_window_set_min_size_ptr)(DF_Window* win, i32 w, i32 h);
typedef void (*df_window_set_max_size_ptr)(DF_Window* win, i32 w, i32 h);
typedef void (*df_window_maximize_ptr)(DF_Window* win);
typedef void (*df_window_focus_ptr)(DF_Window* win);
typedef void (*df_window_raise_ptr)(DF_Window* win);
typedef void (*df_window_set_fullscreen_platform_ptr)(DF_Window* win, DF_Bool fullscreen);
typedef void (*df_window_set_floating_ptr)(DF_Window* win, DF_Bool floating);
typedef void (*df_window_set_opacity_ptr)(DF_Window* win, u8 opacity);
typedef void (*df_window_minimize_ptr)(DF_Window* win);
typedef void (*df_window_restore_ptr)(DF_Window* win);
typedef DF_Bool (*df_window_is_floating_ptr)(DF_Window* win);
typedef void (*df_window_set_name_ptr)(DF_Window* win, const char* name);
typedef void (*df_window_set_mouse_passthrough_ptr)(DF_Window* win, DF_Bool passthrough);
typedef DF_Bool (*df_window_set_icon_ex_ptr)(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, u8 type);
typedef df_mouse* (*df_create_mouse_ptr)(u8* data, i32 w, i32 h, DF_Format format);
typedef df_mouse* (*df_create_mouse_standard_ptr)(DF_MouseIcon icons);
typedef DF_Bool (*df_window_set_mouse_platform_ptr)(DF_Window* win, df_mouse* mouse);
typedef void (*df_window_move_mouse_ptr)(DF_Window* win, i32 x, i32 y);
typedef void (*df_window_hide_ptr)(DF_Window* win);
typedef void (*df_window_show_ptr)(DF_Window* win);
typedef void (*df_window_flash_ptr)(DF_Window* win, DF_FlashRequest request);
typedef DF_Bool (*df_read_clipboard_ptr_ptr)(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data);
typedef DF_Bool (*df_write_clipboard_ptr)(const DF_DataTransfer* data);
typedef DF_Bool (*df_window_is_hidden_ptr)(DF_Window* win);
typedef DF_Bool (*df_window_is_minimized_ptr)(DF_Window* win);
typedef DF_Bool (*df_window_is_maximized_ptr)(DF_Window* win);
typedef DF_Bool (*df_monitor_request_mode_ptr)(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request);
typedef DF_Bool (*df_monitor_get_workarea_ptr)(DF_Monitor* mon, i32* x, i32* y, i32* w, i32* h);
typedef size_t (*df_monitor_get_modes_ptr_ptr)(DF_Monitor* mon, DF_MonitorMode** modes);
typedef size_t (*df_monitor_get_gamma_ramp_ptr_ptr) (DF_Monitor* monitor, DF_GammaRamp* ramp);
typedef DF_Bool (*df_monitor_set_gamma_ramp_ptr) (DF_Monitor* monitor, DF_GammaRamp* ramp);
typedef DF_Bool (*df_monitor_set_mode_ptr)(DF_Monitor* mon, DF_MonitorMode* mode);
typedef DF_Monitor* (*df_window_get_monitor_ptr)(DF_Window* win);
typedef void (*df_window_close_platform_ptr)(DF_Window* win);
typedef DF_Format (*df_native_format_ptr)(void);
typedef DF_Bool (*df_create_surface_ptr_ptr)(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface);
typedef void (*df_window_blit_surface_ptr)(DF_Window* win, DF_Surface* surface);
typedef void (*df_surface_free_ptr_ptr)(DF_Surface* surface);
typedef void (*df_free_mouse_ptr)(df_mouse* mouse);
typedef void (*df_window_set_border_ptr)(DF_Window* win, DF_Bool border);
typedef void (*df_window_update_chrome_ptr)(DF_Window* win);
typedef void (*df_window_capture_mouse_platform_ptr)(DF_Window* win, DF_Bool state);
typedef void (*df_window_set_raw_mouse_mode_platform_ptr)(DF_Window* win, DF_Bool state);
#ifdef DF_OPENGL
typedef void (*df_window_make_current_context_open_gl_ptr)(DF_Window* win);
typedef void* (*df_get_current_context_open_gl_ptr)(void);
typedef void* (*df_get_current_surface_open_gl_ptr)(void);
typedef void* (*df_window_get_surface_open_gl_ptr)(DF_Window*);
typedef void (*df_window_swap_buffers_open_gl_ptr)(DF_Window* win);
typedef void (*df_window_swap_interval_open_gl_ptr)(DF_Window* win, i32 swapInterval);
typedef DF_Bool (*df_extension_supported_platform_open_gl_ptr)(const char* extension, size_t len);
typedef df_proc (*df_get_proc_address_open_gl_ptr)(const char* procname);
typedef DF_Bool (*df_create_context_ptr_open_gl_ptr)(DF_GlContext* ctx, DF_GlHints* hints);
typedef DF_Bool (*df_window_set_context_open_gl_ptr)(DF_Window* win, DF_GlContext* ctx);
typedef void (*df_delete_context_ptr_open_gl_ptr)(DF_GlContext* ctx);
#endif
#ifdef DF_WEBGPU
typedef WGPUSurface (*df_window_create_surface_web_gpu_ptr)(DF_Window* window, WGPUInstance instance);
#endif

/* Structure to hold all function pointers */
typedef struct DF_FunctionPointers {
	df_native_format_ptr nativeFormat;
	df_create_surface_ptr_ptr createSurfacePtr;
    df_window_blit_surface_ptr window_blitSurface;
	df_surface_free_ptr_ptr surface_freePtr;
	df_free_mouse_ptr freeMouse;
    df_window_set_border_ptr window_setBorder;
    df_window_update_chrome_ptr window_updateChrome;
    df_window_capture_mouse_platform_ptr window_captureMousePlatform;
	df_window_set_raw_mouse_mode_platform_ptr window_setRawMouseModePlatform;
    df_create_window_platform_ptr createWindowPlatform;
    df_get_mouse_ptr getGlobalMouse;
	df_physical_to_mapped_key_ptr physicalToMappedKey;
    df_window_fetch_size_ptr window_fetchSize;
	df_poll_events_ptr pollEvents;
    df_poll_monitors_ptr pollMonitors;
	df_monitor_node_free_ptr monitorNode_free;
    df_window_move_ptr window_movePlatform;
    df_window_resize_ptr window_resizePlatform;
    df_window_set_aspect_ratio_ptr window_setAspectRatio;
    df_window_set_min_size_ptr window_setMinSize;
    df_window_set_max_size_ptr window_setMaxSize;
    df_window_maximize_ptr window_maximizePlatform;
    df_window_focus_ptr window_focus;
    df_window_raise_ptr window_raise;
    df_window_set_fullscreen_platform_ptr window_setFullscreenPlatform;
    df_window_set_floating_ptr window_setFloating;
    df_window_set_opacity_ptr window_setOpacity;
    df_window_minimize_ptr window_minimizePlatform;
    df_window_restore_ptr window_restorePlatform;
    df_window_is_floating_ptr window_isFloating;
    df_window_set_name_ptr window_setName;
    df_window_set_mouse_passthrough_ptr window_setMousePassthrough;
    df_window_set_icon_ex_ptr window_setIconEx;
    df_create_mouse_ptr createMouse;
    df_create_mouse_standard_ptr createMouseStandard;
    df_window_set_mouse_platform_ptr window_setMousePlatform;
    df_window_move_mouse_ptr window_moveMouse;
    df_window_hide_ptr window_hide;
    df_window_show_ptr window_show;
    df_window_flash_ptr window_flash;
    df_read_clipboard_ptr_ptr readClipboardPtr;
    df_write_clipboard_ptr writeClipboard;
    df_window_is_hidden_ptr window_isHidden;
    df_window_is_minimized_ptr window_isMinimized;
    df_window_is_maximized_ptr window_isMaximized;
    df_monitor_request_mode_ptr monitor_requestMode;
    df_monitor_get_workarea_ptr monitor_getWorkarea;
	df_monitor_get_modes_ptr_ptr monitor_getModesPtr;
	df_monitor_get_gamma_ramp_ptr_ptr monitor_getGammaRampPtr;
	df_monitor_set_gamma_ramp_ptr monitor_setGammaRamp;
	df_monitor_set_mode_ptr monitor_setMode;
    df_window_get_monitor_ptr window_getMonitor;
    df_window_close_platform_ptr window_closePlatform;
#ifdef DF_OPENGL
    df_extension_supported_platform_open_gl_ptr extensionSupportedPlatform_OpenGL;
    df_get_proc_address_open_gl_ptr getProcAddress_OpenGL;
    df_create_context_ptr_open_gl_ptr createContextPtr_OpenGL;
	df_window_set_context_open_gl_ptr window_setContext_OpenGL;
    df_delete_context_ptr_open_gl_ptr deleteContextPtr_OpenGL;
    df_window_make_current_context_open_gl_ptr window_makeCurrentContext_OpenGL;
    df_get_current_context_open_gl_ptr getCurrentContext_OpenGL;
    df_get_current_surface_open_gl_ptr getCurrentSurface_OpenGL;
	df_window_get_surface_open_gl_ptr window_getSurface_OpenGL;
    df_window_swap_buffers_open_gl_ptr window_swapBuffers_OpenGL;
    df_window_swap_interval_open_gl_ptr window_swapInterval_OpenGL;
#endif
#ifdef DF_WEBGPU
    df_window_create_surface_web_gpu_ptr window_createSurface_WebGPU;
#endif
} df_function_pointers;

df_function_pointers df_api;

DF_Format df_native_format(void) { return df_api.nativeFormat(); }
DF_Bool df_create_surface_ptr(u8* data, i32 w, i32 h, DF_Format format, DF_Surface* surface) { return df_api.createSurfacePtr(data, w, h, format, surface); }
void df_surface_free_ptr(DF_Surface* surface) { df_api.surface_freePtr(surface); }
void df_free_mouse(df_mouse* mouse) { df_api.freeMouse(mouse); }
void df_window_blit_surface(DF_Window* win, DF_Surface* surface) { df_api.window_blitSurface(win, surface); }
void df_window_set_border(DF_Window* win, DF_Bool border) { df_api.window_setBorder(win, border); }
void df_window_update_chrome(DF_Window* win) { df_api.window_updateChrome(win); }
void df_window_capture_mouse_platform(DF_Window* win, DF_Bool state) { df_api.window_captureMousePlatform(win, state); }
void df_window_set_raw_mouse_mode_platform(DF_Window* win, DF_Bool state) { df_api.window_setRawMouseModePlatform(win, state); }
DF_Window* df_create_window_platform(const char* name, DF_WindowFlags flags, DF_Window* win) { return df_api.createWindowPlatform(name, flags, win); }
DF_Bool df_get_global_mouse(i32* x, i32* y) { return df_api.getGlobalMouse(x, y); }
DF_Key df_physical_to_mapped_key(DF_Key key) { return df_api.physicalToMappedKey(key); }
void df_poll_events(void) { df_api.pollEvents(); }
DF_Bool df_window_fetch_size(DF_Window* win, i32* w, i32* h) { return df_api.window_fetchSize(win, w, h); }
void df_poll_monitors(void) { df_api.pollMonitors(); }
void df_monitor_node_free(DF_MonitorNode* node) { df_api.monitorNode_free(node); }
void df_window_move_platform(DF_Window* win, i32 x, i32 y) { df_api.window_movePlatform(win, x, y); }
void df_window_resize_platform(DF_Window* win, i32 w, i32 h) { df_api.window_resizePlatform(win, w, h); }
void df_window_set_aspect_ratio(DF_Window* win, i32 w, i32 h) { df_api.window_setAspectRatio(win, w, h); }
void df_window_set_min_size(DF_Window* win, i32 w, i32 h) { df_api.window_setMinSize(win, w, h); }
void df_window_set_max_size(DF_Window* win, i32 w, i32 h) { df_api.window_setMaxSize(win, w, h); }
void df_window_maximize_platform(DF_Window* win) { df_api.window_maximizePlatform(win); }
void df_window_focus(DF_Window* win) { df_api.window_focus(win); }
void df_window_raise(DF_Window* win) { df_api.window_raise(win); }
void df_window_set_fullscreen_platform(DF_Window* win, DF_Bool fullscreen) { df_api.window_setFullscreenPlatform(win, fullscreen); }
void df_window_set_floating(DF_Window* win, DF_Bool floating) { df_api.window_setFloating(win, floating); }
void df_window_set_opacity(DF_Window* win, u8 opacity) { df_api.window_setOpacity(win, opacity); }
void df_window_minimize_platform(DF_Window* win) { df_api.window_minimizePlatform(win); }
void df_window_restore_platform(DF_Window* win) { df_api.window_restorePlatform(win); }
DF_Bool df_window_is_floating(DF_Window* win) { return df_api.window_isFloating(win); }
void df_window_set_name(DF_Window* win, const char* name) { df_api.window_setName(win, name); }

#ifndef DF_NO_PASSTHROUGH
void df_window_set_mouse_passthrough(DF_Window* win, DF_Bool passthrough) { df_api.window_setMousePassthrough(win, passthrough); }
#endif

DF_Bool df_window_set_icon_ex(DF_Window* win, u8* data, i32 w, i32 h, DF_Format format, u8 type) { return df_api.window_setIconEx(win, data, w, h, format, type); }
df_mouse* df_create_mouse(u8* data, i32 w, i32 h, DF_Format format) { return df_api.createMouse(data, w, h, format); }
df_mouse* df_create_mouse_standard(DF_MouseIcon icon) { return df_api.createMouseStandard(icon); }
DF_Bool df_window_set_mouse_platform(DF_Window* win, df_mouse* mouse) { return df_api.window_setMousePlatform(win, mouse); }
void df_window_move_mouse(DF_Window* win, i32 x, i32 y) { df_api.window_moveMouse(win, x, y); }
void df_window_hide(DF_Window* win) { df_api.window_hide(win); }
void df_window_show_platform(DF_Window* win) { df_api.window_show(win); }
void df_window_flash(DF_Window* win, DF_FlashRequest request) { df_api.window_flash(win, request); }
DF_Bool df_read_clipboard_ptr(DF_DataTransferType requestedType, u8* buffer, size_t capacity, DF_DataTransfer* data) { return df_api.readClipboardPtr(requestedType, buffer, capacity, data); }
DF_Bool df_write_clipboard(const DF_DataTransfer* data) { return df_api.writeClipboard(data); }
DF_Bool df_window_is_hidden(DF_Window* win) { return df_api.window_isHidden(win); }
DF_Bool df_window_is_minimized(DF_Window* win) { return df_api.window_isMinimized(win); }
DF_Bool df_window_is_maximized(DF_Window* win) { return df_api.window_isMaximized(win); }
DF_Bool df_monitor_request_mode(DF_Monitor* mon, DF_MonitorMode* mode, DF_ModeRequest request) { return df_api.monitor_requestMode(mon, mode, request); }
DF_Bool df_monitor_get_workarea(DF_Monitor* monitor, i32* x, i32* y, i32* width, i32* height) { return  df_api.monitor_getWorkarea(monitor, x, y, width, height); }
size_t df_monitor_get_gamma_ramp_ptr(DF_Monitor* monitor, DF_GammaRamp* ramp) { return df_api.monitor_getGammaRampPtr(monitor, ramp); }
DF_Bool df_monitor_set_gamma_ramp(DF_Monitor* monitor, DF_GammaRamp* ramp) { return df_api.monitor_setGammaRamp(monitor, ramp); }
size_t df_monitor_get_modes_ptr(DF_Monitor* mon, DF_MonitorMode** modes) { return df_api.monitor_getModesPtr(mon, modes); }
DF_Bool df_monitor_set_mode(DF_Monitor* mon, DF_MonitorMode* mode) { return df_api.monitor_setMode(mon, mode); }
DF_Monitor* df_window_get_monitor(DF_Window* win) { return df_api.window_getMonitor(win); }
void df_window_close_platform(DF_Window* win) { df_api.window_closePlatform(win); }

#ifdef DF_OPENGL
DF_Bool df_extension_supported_platform_open_gl(const char* extension, size_t len) { return df_api.extensionSupportedPlatform_OpenGL(extension, len); }
df_proc df_get_proc_address_open_gl(const char* procname) { return df_api.getProcAddress_OpenGL(procname); }
DF_Bool df_create_context_ptr_open_gl(DF_GlContext* ctx, DF_GlHints* hints) { return df_api.createContextPtr_OpenGL(ctx, hints); }
DF_Bool df_window_set_context_open_gl(DF_Window* win, DF_GlContext* ctx) { return df_api.window_setContext_OpenGL(win, ctx); }
void df_delete_context_ptr_open_gl(DF_GlContext* ctx) { df_api.deleteContextPtr_OpenGL(ctx); }
void df_window_make_current_context_open_gl(DF_Window* win) { df_api.window_makeCurrentContext_OpenGL(win); }
void* df_get_current_context_open_gl(void) { return df_api.getCurrentContext_OpenGL(); }
void* df_get_current_surface_open_gl(void) { return df_api.getCurrentSurface_OpenGL(); }
void df_window_swap_buffers_open_gl(DF_Window* win) { df_api.window_swapBuffers_OpenGL(win); }
void df_window_swap_interval_open_gl(DF_Window* win, i32 swapInterval) { df_api.window_swapInterval_OpenGL(win, swapInterval); }
void* df_window_get_surface_open_gl(DF_Window* win) { return df_api.window_getSurface_OpenGL(win); }
#endif

#ifdef DF_WEBGPU
WGPUSurface df_window_create_surface_web_gpu(DF_Window* window, WGPUInstance instance) { return df_api.window_createSurface_WebGPU(window, instance); }
#endif
#endif  /* DF_DYNAMIC */

/*
 * start of X11 AND wayland defines
 * this allows a single executable to support x11 AND wayland
 * falling back to x11 if wayland fails to initalize
*/
#if defined(DF_WAYLAND) && defined(DF_X11)
DF_Bool df_using_wayland(void) { return df_plat->useWaylandBool; }

void df_load_x11(void) {
	df_api.nativeFormat = df_native_format_x11;
	df_api.createSurfacePtr = df_create_surface_ptr_x11;
    df_api.window_blitSurface = df_window_blit_surface_x11;
	df_api.surface_freePtr = df_surface_free_ptr_x11;
	df_api.freeMouse = df_free_mouse_x11;
    df_api.window_setBorder = df_window_set_border_x11;
    df_api.window_updateChrome = df_window_update_chrome_x11;
    df_api.window_captureMousePlatform = df_window_capture_mouse_platform_x11;
	df_api.window_setRawMouseModePlatform = df_window_set_raw_mouse_mode_platform_x11;
	df_api.createWindowPlatform = df_create_window_platform_x11;
    df_api.getGlobalMouse = df_get_global_mouse_x11;
    df_api.physicalToMappedKey = df_physical_to_mapped_key_x11;
    df_api.pollEvents = df_poll_events_x11;
    df_api.window_fetchSize = df_window_fetch_size_x11;
    df_api.pollMonitors = df_poll_monitors_x11;
    df_api.window_movePlatform = df_window_move_platform_x11;
    df_api.window_resizePlatform = df_window_resize_platform_x11;
    df_api.window_setAspectRatio = df_window_set_aspect_ratio_x11;
    df_api.window_setMinSize = df_window_set_min_size_x11;
    df_api.window_setMaxSize = df_window_set_max_size_x11;
    df_api.window_maximizePlatform = df_window_maximize_platform_x11;
    df_api.window_focus = df_window_focus_x11;
    df_api.window_raise = df_window_raise_x11;
    df_api.window_setFullscreenPlatform = df_window_set_fullscreen_platform_x11;
    df_api.window_setFloating = df_window_set_floating_x11;
    df_api.window_setOpacity = df_window_set_opacity_x11;
    df_api.window_minimizePlatform = df_window_minimize_platform_x11;
    df_api.window_restorePlatform = df_window_restore_platform_x11;
    df_api.window_isFloating = df_window_is_floating_x11;
    df_api.window_setName = df_window_set_name_x11;
#ifndef DF_NO_PASSTHROUGH
    df_api.window_setMousePassthrough = df_window_set_mouse_passthrough_x11;
#endif
    df_api.window_setIconEx = df_window_set_icon_ex_x11;
    df_api.createMouse = df_create_mouse_x11;
	df_api.createMouseStandard = df_create_mouse_standard_x11;
    df_api.window_setMousePlatform = df_window_set_mouse_platform_x11;
    df_api.window_moveMouse = df_window_move_mouse_x11;
    df_api.window_hide = df_window_hide_x11;
    df_api.window_show = df_window_show_platform_x11;
    df_api.window_flash = df_window_flash_x11;
    df_api.readClipboardPtr = df_read_clipboard_ptr_x11;
    df_api.writeClipboard = df_write_clipboard_x11;
    df_api.window_isHidden = df_window_is_hidden_x11;
    df_api.window_isMinimized = df_window_is_minimized_x11;
    df_api.window_isMaximized = df_window_is_maximized_x11;
    df_api.monitor_requestMode = df_monitor_request_mode_x11;
    df_api.monitor_getModesPtr = df_monitor_get_modes_ptr_x11;
    df_api.monitor_setGammaRamp = df_monitor_set_gamma_ramp_x11;
    df_api.monitor_getGammaRampPtr = df_monitor_get_gamma_ramp_ptr_x11;
	df_api.window_setRawMouseModePlatform = df_window_set_raw_mouse_mode_platform_wayland;
    df_api.createWindowPlatform = df_create_window_platform_wayland;
    df_api.getGlobalMouse = df_get_global_mouse_wayland;
    df_api.physicalToMappedKey = df_physical_to_mapped_key_wayland;
    df_api.pollEvents = df_poll_events_wayland;
    df_api.window_fetchSize = df_window_fetch_size_wayland;
    df_api.pollMonitors = df_poll_monitors_wayland;
    df_api.window_movePlatform = df_window_move_platform_wayland;
    df_api.window_resizePlatform = df_window_resize_platform_wayland;
    df_api.window_setAspectRatio = df_window_set_aspect_ratio_wayland;
    df_api.window_setMinSize = df_window_set_min_size_wayland;
    df_api.window_setMaxSize = df_window_set_max_size_wayland;
    df_api.window_maximizePlatform = df_window_maximize_platform_wayland;
    df_api.window_focus = df_window_focus_wayland;
    df_api.window_raise = df_window_raise_wayland;
    df_api.window_setFullscreenPlatform = df_window_set_fullscreen_platform_wayland;
    df_api.window_setFloating = df_window_set_floating_wayland;
    df_api.window_setOpacity = df_window_set_opacity_wayland;
    df_api.window_minimizePlatform = df_window_minimize_platform_wayland;
    df_api.window_restorePlatform = df_window_restore_platform_wayland;
    df_api.window_isFloating = df_window_is_floating_wayland;
    df_api.window_setName = df_window_set_name_wayland;df_api.monitor_setMode = df_monitor_set_mode_x11;
    df_api.window_getMonitor = df_window_get_monitor_x11;
    df_api.window_closePlatform = df_window_close_platform_x11;
#ifdef DF_OPENGL
    df_api.extensionSupportedPlatform_OpenGL = df_extension_supported_platform_open_gl_x11;
    df_api.getProcAddress_OpenGL = df_get_proc_address_open_gl_x11;
	df_api.createContextPtr_OpenGL = df_create_context_ptr_open_gl_x11;
    df_api.deleteContextPtr_OpenGL = df_delete_context_ptr_open_gl_x11;
	df_api.window_makeCurrentContext_OpenGL = df_window_make_current_context_open_gl_x11;
    df_api.getCurrentContext_OpenGL = df_get_current_context_open_gl_x11;
    df_api.getCurrentSurface_OpenGL = df_get_current_surface_open_gl_x11;
    df_api.window_swapBuffers_OpenGL = df_window_swap_buffers_open_gl_x11;
	df_api.window_setContext_OpenGL = df_window_set_context_open_gl_x11;
    df_api.window_swapInterval_OpenGL = df_window_swap_interval_open_gl_x11;
    df_api.window_getSurface_OpenGL = df_window_get_surface_open_gl_x11;
#endif
#ifdef DF_WEBGPU
    df_api.window_createSurface_WebGPU = df_window_create_surface_web_gpu_x11;
#endif
}

void df_load_wayland(void) {
	df_api.nativeFormat = df_native_format_wayland;
	df_api.createSurfacePtr = df_create_surface_ptr_wayland;
	df_api.window_blitSurface = df_window_blit_surface_wayland;
    df_api.surface_freePtr = df_surface_free_ptr_wayland;
	df_api.freeMouse = df_free_mouse_wayland;
	df_api.window_setBorder = df_window_set_border_wayland;
	df_api.window_updateChrome = df_window_update_chrome_wayland;
    df_api.window_captureMousePlatform = df_window_capture_mouse_platform_wayland;
#ifndef DF_NO_PASSTHROUGH
    df_api.window_setMousePassthrough = df_window_set_mouse_passthrough_wayland;
#endif
    df_api.window_setIconEx = df_window_set_icon_ex_wayland;
    df_api.createMouse = df_create_mouse_wayland;
	df_api.createMouseStandard = df_create_mouse_standard_wayland;
    df_api.window_setMousePlatform = df_window_set_mouse_platform_wayland;
    df_api.window_moveMouse = df_window_move_mouse_wayland;
    df_api.window_hide = df_window_hide_wayland;
    df_api.window_show = df_window_show_platform_wayland;
    df_api.window_flash = df_window_flash_x11;
    df_api.readClipboardPtr = df_read_clipboard_ptr_wayland;
    df_api.writeClipboard = df_write_clipboard_wayland;
    df_api.window_isHidden = df_window_is_hidden_wayland;
    df_api.window_isMinimized = df_window_is_minimized_wayland;
    df_api.window_isMaximized = df_window_is_maximized_wayland;
    df_api.monitor_requestMode = df_monitor_request_mode_wayland;
    df_api.monitor_getModesPtr = df_monitor_get_modes_ptr_wayland;
    df_api.monitor_setGammaRamp = df_monitor_set_gamma_ramp_wayland;
    df_api.monitor_getGammaRampPtr = df_monitor_get_gamma_ramp_ptr_wayland;
	df_api.monitor_setMode = df_monitor_set_mode_wayland;
    df_api.window_getMonitor = df_window_get_monitor_wayland;
    df_api.window_closePlatform = df_window_close_platform_wayland;
#ifdef DF_OPENGL
    df_api.extensionSupportedPlatform_OpenGL = df_extension_supported_platform_open_gl_wayland;
    df_api.getProcAddress_OpenGL = df_get_proc_address_open_gl_wayland;
	df_api.createContextPtr_OpenGL = df_create_context_ptr_open_gl_wayland;
    df_api.deleteContextPtr_OpenGL = df_delete_context_ptr_open_gl_wayland;
	df_api.window_makeCurrentContext_OpenGL = df_window_make_current_context_open_gl_wayland;
    df_api.getCurrentContext_OpenGL = df_get_current_context_open_gl_wayland;
    df_api.window_getSurface_OpenGL = df_window_get_surface_open_gl_wayland;
    df_api.getCurrentSurface_OpenGL = df_get_current_surface_open_gl_wayland;
	df_api.window_setContext_OpenGL = df_window_set_context_open_gl_wayland;
    df_api.window_swapBuffers_OpenGL = df_window_swap_buffers_open_gl_wayland;
    df_api.window_swapInterval_OpenGL = df_window_swap_interval_open_gl_wayland;
#endif
#ifdef DF_WEBGPU
    df_api.window_createSurface_WebGPU = df_window_create_surface_web_gpu_wayland;
#endif
}
#endif /* wayland AND x11 */
/* end of X11 AND wayland defines */

#endif /* DF_IMPLEMENTATION */

#if defined(__cplusplus) && !defined(__EMSCRIPTEN__)
}
#endif

#if _MSC_VER
	#pragma warning( pop )
#endif




/* ================= OpenGL text renderer =================
   Folded from gl_render.c. GL entry points are resolved through
   df_get_proc_address_open_gl; if init fails the caller falls back to
   the software rasterizer. APIENTRY stays empty (cdecl) as before. */

#ifdef APIENTRY
#undef APIENTRY
#endif
#define APIENTRY

/* ---- minimal GL types/constants (core profile 3.3) ---- */

typedef unsigned int   GLenum;
typedef int            GLint;
typedef unsigned int   GLuint;
typedef int            GLsizei;
typedef unsigned char  GLboolean;
typedef char           GLchar;
typedef float          GLfloat;
typedef unsigned int   GLbitfield;
typedef ptrdiff_t      GLsizeiptr;
typedef ptrdiff_t      GLintptr;
typedef void           GLvoid;

#define GL_RED                0x1903
#define GL_RGB                0x1907
#define GL_RGBA               0x1908
#define GL_UNSIGNED_BYTE      0x1401
#define GL_TEXTURE_2D         0x0DE1
#define GL_TEXTURE0           0x84C0
#define GL_TEXTURE1           0x84C1
#define GL_TEXTURE2           0x84C2
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S     0x2802
#define GL_TEXTURE_WRAP_T     0x2803
#define GL_NEAREST            0x2600
#define GL_CLAMP_TO_EDGE      0x812F
#define GL_UNPACK_ALIGNMENT   0x0CF5
#define GL_UNPACK_ROW_LENGTH  0x0CF2
#define GL_VERTEX_SHADER      0x8B31
#define GL_FRAGMENT_SHADER    0x8B30
#define GL_COMPILE_STATUS     0x8B81
#define GL_LINK_STATUS        0x8B82
#define GL_INFO_LOG_LENGTH    0x8B84
#define GL_TRIANGLES          0x0004
#define GL_FRAMEBUFFER        0x8D40
#define GL_DITHER             0x0D34

/* ---- GL entry points ---- */

typedef void  (APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei, GLuint *);
typedef void  (APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei, GLuint *);
typedef void  (APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum, GLuint);
typedef void  (APIENTRY *PFNGLTEXIMAGE2DPROC)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *);
typedef void  (APIENTRY *PFNGLTEXSUBIMAGE2DPROC)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *);
typedef void  (APIENTRY *PFNGLTEXPARAMETERIPROC)(GLenum, GLenum, GLint);
typedef void  (APIENTRY *PFNGLPIXELSTOREIPROC)(GLenum, GLint);
typedef void  (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef GLuint(APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void  (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint, GLsizei, const GLchar *const *, const GLint *);
typedef void  (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint, GLenum, GLint *);
typedef void  (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef GLuint(APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void  (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint, GLuint);
typedef void  (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint, GLenum, GLint *);
typedef void  (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void  (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef GLint (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint, const GLchar *);
typedef void  (APIENTRY *PFNGLUNIFORM1IPROC)(GLint, GLint);
typedef void  (APIENTRY *PFNGLUNIFORM1FPROC)(GLint, GLfloat);
typedef void  (APIENTRY *PFNGLUNIFORM2FPROC)(GLint, GLfloat, GLfloat);
typedef void  (APIENTRY *PFNGLUNIFORM3FVPROC)(GLint, GLsizei, const GLfloat *);
typedef void  (APIENTRY *PFNGLUNIFORM4IVPROC)(GLint, GLsizei, const GLint *);
typedef void  (APIENTRY *PFNGLVIEWPORTPROC)(GLint, GLint, GLsizei, GLsizei);
typedef void  (APIENTRY *PFNGLCLEARCOLORPROC)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void  (APIENTRY *PFNGLCLEARPROC)(GLbitfield);
typedef void  (APIENTRY *PFNGLDRAWAREARRAYSPROC)(GLenum, GLint, GLsizei);
typedef GLenum(APIENTRY *PFNGLGETERRORPROC)(void);
typedef void  (APIENTRY *PFNGLDISABLEPROC)(GLenum);
typedef void  (APIENTRY *PFNGLENABLEPROC)(GLenum);

static struct {
	PFNGLGENVERTEXARRAYSPROC     GenVertexArrays;
	PFNGLBINDVERTEXARRAYPROC     BindVertexArray;
	PFNGLGENTEXTURESPROC         GenTextures;
	PFNGLBINDTEXTUREPROC         BindTexture;
	PFNGLTEXIMAGE2DPROC          TexImage2D;
	PFNGLTEXSUBIMAGE2DPROC       TexSubImage2D;
	PFNGLTEXPARAMETERIPROC       TexParameteri;
	PFNGLPIXELSTOREIPROC         PixelStorei;
	PFNGLACTIVETEXTUREPROC       ActiveTexture;
	PFNGLCREATESHADERPROC        CreateShader;
	PFNGLSHADERSOURCEPROC        ShaderSource;
	PFNGLCOMPILESHADERPROC       CompileShader;
	PFNGLGETSHADERIVPROC         GetShaderiv;
	PFNGLGETSHADERINFOLOGPROC    GetShaderInfoLog;
	PFNGLCREATEPROGRAMPROC       CreateProgram;
	PFNGLATTACHSHADERPROC        AttachShader;
	PFNGLLINKPROGRAMPROC         LinkProgram;
	PFNGLGETPROGRAMIVPROC        GetProgramiv;
	PFNGLGETPROGRAMINFOLOGPROC   GetProgramInfoLog;
	PFNGLUSEPROGRAMPROC          UseProgram;
	PFNGLGETUNIFORMLOCATIONPROC  GetUniformLocation;
	PFNGLUNIFORM1IPROC           Uniform1i;
	PFNGLUNIFORM1FPROC           Uniform1f;
	PFNGLUNIFORM2FPROC           Uniform2f;
	PFNGLUNIFORM3FVPROC          Uniform3fv;
	PFNGLUNIFORM4IVPROC          Uniform4iv;
	PFNGLVIEWPORTPROC            Viewport;
	PFNGLCLEARCOLORPROC          ClearColor;
	PFNGLCLEARPROC               Clear;
	PFNGLDRAWAREARRAYSPROC       DrawArrays;
	PFNGLGETERRORPROC            GetError;
	PFNGLDISABLEPROC             Disable;
	PFNGLENABLEPROC              Enable;
} gl;

static DF_Window *gl_window;
static GLuint gl_program, gl_vao;
static GLuint gl_cell_tex, gl_atlas_tex, gl_pal_tex;
static GLsizei gl_tex_w, gl_tex_h;      /* allocated cell-texture size */
static uint8_t *gl_pack;                /* cols*rows*4 staging buffer */
static size_t   gl_pack_cap;
static bool     gl_ready;

/* uniform locations */
static GLint u_cellTex, u_atlasTex, u_palTex;
static GLint u_gridSize, u_cellPx, u_origin, u_viewSize;
static GLint u_cursor, u_cursorRect;

static void *glproc(const char *name)
{
	return (void *)df_get_proc_address_open_gl(name);
}

#define LOAD_PROC(field, name) do { \
	gl.field = (__typeof__(gl.field))glproc(name); \
	if (!gl.field) return false; \
} while (0)

static bool load_procs(void)
{
	LOAD_PROC(GenVertexArrays,     "glGenVertexArrays");
	LOAD_PROC(BindVertexArray,     "glBindVertexArray");
	LOAD_PROC(GenTextures,         "glGenTextures");
	LOAD_PROC(BindTexture,         "glBindTexture");
	LOAD_PROC(TexImage2D,          "glTexImage2D");
	LOAD_PROC(TexSubImage2D,       "glTexSubImage2D");
	LOAD_PROC(TexParameteri,       "glTexParameteri");
	LOAD_PROC(PixelStorei,         "glPixelStorei");
	LOAD_PROC(ActiveTexture,       "glActiveTexture");
	LOAD_PROC(CreateShader,        "glCreateShader");
	LOAD_PROC(ShaderSource,        "glShaderSource");
	LOAD_PROC(CompileShader,       "glCompileShader");
	LOAD_PROC(GetShaderiv,         "glGetShaderiv");
	LOAD_PROC(GetShaderInfoLog,    "glGetShaderInfoLog");
	LOAD_PROC(CreateProgram,       "glCreateProgram");
	LOAD_PROC(AttachShader,        "glAttachShader");
	LOAD_PROC(LinkProgram,         "glLinkProgram");
	LOAD_PROC(GetProgramiv,        "glGetProgramiv");
	LOAD_PROC(GetProgramInfoLog,   "glGetProgramInfoLog");
	LOAD_PROC(UseProgram,          "glUseProgram");
	LOAD_PROC(GetUniformLocation,  "glGetUniformLocation");
	LOAD_PROC(Uniform1i,           "glUniform1i");
	LOAD_PROC(Uniform1f,           "glUniform1f");
	LOAD_PROC(Uniform2f,           "glUniform2f");
	LOAD_PROC(Uniform3fv,          "glUniform3fv");
	LOAD_PROC(Uniform4iv,          "glUniform4iv");
	LOAD_PROC(Viewport,            "glViewport");
	LOAD_PROC(ClearColor,          "glClearColor");
	LOAD_PROC(Clear,               "glClear");
	LOAD_PROC(DrawArrays,          "glDrawArrays");
	LOAD_PROC(GetError,            "glGetError");
	LOAD_PROC(Disable,             "glDisable");
	LOAD_PROC(Enable,              "glEnable");
	return true;
}

/* ---- shaders ---- */

static const char *VS_SRC =
	"#version 330 core\n"
	"void main() {\n"
	"	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
	"}\n";

static const char *FS_SRC =
	"#version 330 core\n"
	"uniform sampler2D cellTex;\n"
	"uniform sampler2D atlasTex;\n"
	"uniform sampler2D palTex;\n"
	"uniform vec2   gridSize;\n"
	"uniform vec2   cellPx;\n"
	"uniform vec2   origin;\n"
	"uniform vec2   viewSize;\n"
	"uniform ivec4  cursor;\n"          /* row, col, visible, blink-on */
	"uniform ivec4  cursorRect;\n"      /* shape rect in font px */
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

static GLuint compile_shader(GLenum type, const char *src, const char *tag)
{
	GLuint sh = gl.CreateShader(type);
	const GLchar *p = src;
	GLint len = (GLint)strlen(src);
	if (!sh) return 0;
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

static bool build_program(void)
{
	GLuint vs = compile_shader(GL_VERTEX_SHADER, VS_SRC, "vertex");
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, FS_SRC, "fragment");
	if (!vs || !fs) return false;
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
	u_cellTex   = gl.GetUniformLocation(gl_program, "cellTex");
	u_atlasTex  = gl.GetUniformLocation(gl_program, "atlasTex");
	u_palTex    = gl.GetUniformLocation(gl_program, "palTex");
	u_gridSize  = gl.GetUniformLocation(gl_program, "gridSize");
	u_cellPx    = gl.GetUniformLocation(gl_program, "cellPx");
	u_origin    = gl.GetUniformLocation(gl_program, "origin");
	u_viewSize  = gl.GetUniformLocation(gl_program, "viewSize");
	u_cursor    = gl.GetUniformLocation(gl_program, "cursor");
	u_cursorRect = gl.GetUniformLocation(gl_program, "cursorRect");
	gl.Uniform1i(u_cellTex,  0);
	gl.Uniform1i(u_atlasTex, 1);
	gl.Uniform1i(u_palTex,   2);
	return true;
}

/* Build the 128x256 R8 glyph atlas from the embedded 8x16 VGA font. */
static bool build_atlas(const uint8_t *font)
{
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

static bool build_palette_tex(const uint8_t rgb[16][3])
{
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

static bool gl_render_init(DF_Window *win)
{
	if (gl_ready) return true;
	if (!win || !df_window_get_context_open_gl(win)) return false;

	gl_window = win;
	df_window_make_current_context_open_gl(win);

	if (!load_procs()) return false;

	gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
	gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	gl.Disable(GL_DITHER);

	if (!build_program()) return false;
	if (!build_atlas(df_screen_font_data())) return false;
	{
		uint8_t pal[16][3];
		df_screen_palette_rgb(pal);
		if (!build_palette_tex(pal)) return false;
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

static void ensure_cell_texture(GLsizei w, GLsizei h)
{
	if (w == gl_tex_w && h == gl_tex_h) return;
	gl_tex_w = w; gl_tex_h = h;
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
}

static bool pack_cells(const DF_TextMode *vga)
{
	uint16_t w = vga->width, h = vga->height;
	size_t need = (size_t)w * h * 4;
	if (need > gl_pack_cap) {
		uint8_t *nb = realloc(gl_pack, need);
		if (!nb) return false;
		gl_pack = nb; gl_pack_cap = need;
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

static void gl_render_frame(const DF_Renderer *r)
{
	if (!gl_ready || !r) return;
	const DF_TextMode *vga = &r->df_screen_state;
	if (!vga->buffer) return;

	i32 pw = 0, ph = 0;
	df_window_get_size_in_pixels(gl_window, &pw, &ph);
	if (pw <= 0 || ph <= 0) return;

	/* integer cell scale that keeps glyph pixels square (same rule as
	   update_render_metrics, but in device pixels for HiDPI); the
	   layout cell pitch is 8*zoom x 16*zoom and zoom folds into the
	   effective scale, mirroring render_scale on the CPU side */
	int z = r->zoom;
	if (z < 1) z = 1;
	int sx = pw / (vga->width * 8 * z);
	int sy = ph / (vga->height * 16 * z);
	int sb = sx < sy ? sx : sy;
	if (sb < 1) sb = 1;
	int s = sb * z;
	int grid_w = vga->width * 8 * s;
	int grid_h = vga->height * 16 * s;
	float ox = (pw - grid_w) * 0.5f;
	float oy = (ph - grid_h) * 0.5f;
	float cw = 8.0f * s, chh = 16.0f * s;

	if (!pack_cells(vga)) return;
	ensure_cell_texture((GLsizei)vga->width, (GLsizei)vga->height);
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	gl.ActiveTexture(GL_TEXTURE0);
	gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)vga->width, (GLsizei)vga->height,
	                 GL_RGBA, GL_UNSIGNED_BYTE, gl_pack);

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
		GLint cur[4] = {
			(GLint)vga->cursor_row,
			(GLint)vga->cursor_col,
			vga->cursor_visible ? 1 : 0,
			(vga->cursor_visible && vga->cursor_blink) ? 1 : 0
		};
		GLint crect[4] = {
			(GLint)vga->cursor_x0, (GLint)vga->cursor_x1,
			(GLint)vga->cursor_y0, (GLint)vga->cursor_y1
		};
		gl.Uniform4iv(u_cursor, 1, cur);
		gl.Uniform4iv(u_cursorRect, 1, crect);
	}
	gl.BindVertexArray(gl_vao);
	gl.DrawArrays(GL_TRIANGLES, 0, 3);

	df_window_swap_buffers_open_gl(gl_window);
}

static void gl_render_shutdown(void)
{
	if (!gl_ready) return;
	free(gl_pack);
	gl_pack = NULL; gl_pack_cap = 0;
	gl_ready = false;
	gl_window = NULL;
	gl_tex_w = gl_tex_h = 0;
	/* GL objects are released implicitly with the context */
}

static bool gl_render_active(void)
{
	return gl_ready;
}

static void gl_palette_update(int idx, uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t rgb[3];
	if (!gl_ready || gl_pal_tex == 0 || idx < 0 || idx >= 16)
		return;
	rgb[0] = r; rgb[1] = g; rgb[2] = b;
	gl.ActiveTexture(GL_TEXTURE2);
	gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
	gl.TexSubImage2D(GL_TEXTURE_2D, 0, idx, 0, 1, 1, GL_RGB,
	                 GL_UNSIGNED_BYTE, rgb);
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
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x81, 0xA5, 0x81, 0x81, 0xA5,
    0x99, 0x81, 0x81, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0xFF,
    0xDB, 0xFF, 0xFF, 0xDB, 0xE7, 0xFF, 0xFF, 0x7E, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x6C, 0xFE, 0xFE, 0xFE, 0xFE, 0x7C, 0x38, 0x10,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x7C, 0xFE,
    0x7C, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18,
    0x3C, 0x3C, 0xE7, 0xE7, 0xE7, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0x7E, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C,
    0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xE7, 0xC3, 0xC3, 0xE7, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0x42, 0x42, 0x66, 0x3C, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3, 0x99, 0xBD,
    0xBD, 0x99, 0xC3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x1E, 0x06,
    0x0E, 0x1A, 0x78, 0xCC, 0xCC, 0xCC, 0xCC, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x33, 0x3F, 0x30, 0x30, 0x30,
    0x30, 0x70, 0xF0, 0xE0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7F, 0x63,
    0x7F, 0x63, 0x63, 0x63, 0x63, 0x67, 0xE7, 0xE6, 0xC0, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x18, 0x18, 0xDB, 0x3C, 0xE7, 0x3C, 0xDB, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFE, 0xF8,
    0xF0, 0xE0, 0xC0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x06, 0x0E,
    0x1E, 0x3E, 0xFE, 0x3E, 0x1E, 0x0E, 0x06, 0x02, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x00, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7F, 0xDB,
    0xDB, 0xDB, 0x7B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x7C, 0xC6, 0x60, 0x38, 0x6C, 0xC6, 0xC6, 0x6C, 0x38, 0x0C, 0xC6,
    0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFE, 0xFE, 0xFE, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C,
    0x7E, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x7E, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x18, 0x0C, 0xFE, 0x0C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x60, 0xFE, 0x60, 0x30, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xC0,
    0xC0, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x28, 0x6C, 0xFE, 0x6C, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x38, 0x7C, 0x7C, 0xFE, 0xFE, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xFE, 0x7C, 0x7C,
    0x38, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x18, 0x3C, 0x3C, 0x3C, 0x18, 0x18, 0x18, 0x00, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x24, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x6C,
    0x6C, 0xFE, 0x6C, 0x6C, 0x6C, 0xFE, 0x6C, 0x6C, 0x00, 0x00, 0x00, 0x00,
    0x18, 0x18, 0x7C, 0xC6, 0xC2, 0xC0, 0x7C, 0x06, 0x06, 0x86, 0xC6, 0x7C,
    0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC2, 0xC6, 0x0C, 0x18,
    0x30, 0x60, 0xC6, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C,
    0x6C, 0x38, 0x76, 0xDC, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x30, 0x30, 0x30, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x30,
    0x30, 0x30, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x18,
    0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x7E,
    0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x30, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x80, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xD6, 0xD6, 0xC6, 0xC6, 0x6C, 0x38,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x38, 0x78, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6,
    0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7C, 0xC6, 0x06, 0x06, 0x3C, 0x06, 0x06, 0x06, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x1C, 0x3C, 0x6C, 0xCC, 0xFE,
    0x0C, 0x0C, 0x0C, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC0,
    0xC0, 0xC0, 0xFC, 0x06, 0x06, 0x06, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x60, 0xC0, 0xC0, 0xFC, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6, 0x06, 0x06, 0x0C, 0x18,
    0x30, 0x30, 0x30, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6,
    0xC6, 0xC6, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x06, 0x06, 0x0C, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00,
    0x00, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x18, 0x18, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x06,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x00, 0x00,
    0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60,
    0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7C, 0xC6, 0xC6, 0x0C, 0x18, 0x18, 0x18, 0x00, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xDE, 0xDE,
    0xDE, 0xDC, 0xC0, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38,
    0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFC, 0x66, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x66, 0x66, 0xFC,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0,
    0xC0, 0xC2, 0x66, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x6C,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x6C, 0xF8, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFE, 0x66, 0x62, 0x68, 0x78, 0x68, 0x60, 0x62, 0x66, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x66, 0x62, 0x68, 0x78, 0x68,
    0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66,
    0xC2, 0xC0, 0xC0, 0xDE, 0xC6, 0xC6, 0x66, 0x3A, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x0C,
    0x0C, 0x0C, 0x0C, 0x0C, 0xCC, 0xCC, 0xCC, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xE6, 0x66, 0x66, 0x6C, 0x78, 0x78, 0x6C, 0x66, 0x66, 0xE6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x62, 0x66, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xEE,
    0xFE, 0xFE, 0xD6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xC6, 0xE6, 0xF6, 0xFE, 0xDE, 0xCE, 0xC6, 0xC6, 0xC6, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x66,
    0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xD6, 0xDE, 0x7C,
    0x0C, 0x0E, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x66, 0x66, 0x66, 0x7C, 0x6C,
    0x66, 0x66, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6,
    0xC6, 0x60, 0x38, 0x0C, 0x06, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7E, 0x7E, 0x5A, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xD6, 0xD6, 0xD6, 0xFE, 0xEE, 0x6C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0x6C, 0x7C, 0x38, 0x38,
    0x7C, 0x6C, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66,
    0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFE, 0xC6, 0x86, 0x0C, 0x18, 0x30, 0x60, 0xC2, 0xC6, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x30, 0x30, 0x30, 0x30, 0x30,
    0x30, 0x30, 0x30, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
    0xC0, 0xE0, 0x70, 0x38, 0x1C, 0x0E, 0x06, 0x02, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00,
    0x30, 0x30, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x0C, 0x7C,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x60,
    0x60, 0x78, 0x6C, 0x66, 0x66, 0x66, 0x66, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC0, 0xC0, 0xC0, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1C, 0x0C, 0x0C, 0x3C, 0x6C, 0xCC,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x6C, 0x64, 0x60, 0xF0, 0x60, 0x60, 0x60, 0x60, 0xF0,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0x7C, 0x0C, 0xCC, 0x78, 0x00, 0x00, 0x00, 0xE0, 0x60,
    0x60, 0x6C, 0x76, 0x66, 0x66, 0x66, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x18, 0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06, 0x00, 0x0E, 0x06, 0x06,
    0x06, 0x06, 0x06, 0x06, 0x66, 0x66, 0x3C, 0x00, 0x00, 0x00, 0xE0, 0x60,
    0x60, 0x66, 0x6C, 0x78, 0x78, 0x6C, 0x66, 0xE6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0xFE, 0xD6,
    0xD6, 0xD6, 0xD6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xDC, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x7C, 0x60, 0x60, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x76, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x7C, 0x0C, 0x0C, 0x1E, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xDC, 0x76, 0x66, 0x60, 0x60, 0x60, 0xF0,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC6, 0x60,
    0x38, 0x0C, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x30,
    0x30, 0xFC, 0x30, 0x30, 0x30, 0x30, 0x36, 0x1C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xC6, 0xC6, 0xD6, 0xD6, 0xD6, 0xFE, 0x6C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x6C, 0x38, 0x38, 0x38, 0x6C, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x0C, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xFE, 0xCC, 0x18, 0x30, 0x60, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x0E, 0x18, 0x18, 0x18, 0x70, 0x18, 0x18, 0x18, 0x18, 0x0E,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x70, 0x18,
    0x18, 0x18, 0x0E, 0x18, 0x18, 0x18, 0x18, 0x70, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6,
    0xC6, 0xC6, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x66,
    0xC2, 0xC0, 0xC0, 0xC0, 0xC2, 0x66, 0x3C, 0x0C, 0x06, 0x7C, 0x00, 0x00,
    0x00, 0x00, 0xCC, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x00, 0x7C, 0xC6, 0xFE,
    0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C,
    0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xCC, 0x00, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18, 0x00, 0x78, 0x0C, 0x7C,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x38,
    0x00, 0x78, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x3C, 0x66, 0x60, 0x60, 0x66, 0x3C, 0x0C, 0x06,
    0x3C, 0x00, 0x00, 0x00, 0x00, 0x10, 0x38, 0x6C, 0x00, 0x7C, 0xC6, 0xFE,
    0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00,
    0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x60, 0x30, 0x18, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0xC0, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x38, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3C, 0x66,
    0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x60, 0x30, 0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6,
    0xFE, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x38, 0x00,
    0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x18, 0x30, 0x60, 0x00, 0xFE, 0x66, 0x60, 0x7C, 0x60, 0x60, 0x66, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x76, 0x36,
    0x7E, 0xD8, 0xD8, 0x6E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3E, 0x6C,
    0xCC, 0xCC, 0xFE, 0xCC, 0xCC, 0xCC, 0xCC, 0xCE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x10, 0x38, 0x6C, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0x00, 0x7C, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18,
    0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x30, 0x78, 0xCC, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x76,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x30, 0x18, 0x00, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00,
    0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x0C, 0x78, 0x00,
    0x00, 0xC6, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0xC6, 0xC6, 0xC6, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x3C,
    0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x38, 0x6C, 0x64, 0x60, 0xF0, 0x60, 0x60, 0x60, 0x60, 0xE6, 0xFC,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x18,
    0x7E, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0xCC, 0xCC,
    0xF8, 0xC4, 0xCC, 0xDE, 0xCC, 0xCC, 0xCC, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x0E, 0x1B, 0x18, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18,
    0xD8, 0x70, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0x78, 0x0C, 0x7C,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x18, 0x30,
    0x00, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x18, 0x30, 0x60, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x30, 0x60, 0x00, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0x76, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC,
    0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00,
    0x76, 0xDC, 0x00, 0xC6, 0xE6, 0xF6, 0xFE, 0xDE, 0xCE, 0xC6, 0xC6, 0xC6,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x6C, 0x6C, 0x3E, 0x00, 0x7E, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x6C,
    0x38, 0x00, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x60, 0xC0, 0xC6, 0xC6, 0x7C,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC0,
    0xC0, 0xC0, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFE, 0x06, 0x06, 0x06, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xC0, 0xC0, 0xC2, 0xC6, 0xCC, 0x18, 0x30, 0x60, 0xDC, 0x86, 0x0C,
    0x18, 0x3E, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0xC2, 0xC6, 0xCC, 0x18, 0x30,
    0x66, 0xCE, 0x9E, 0x3E, 0x06, 0x06, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18,
    0x00, 0x18, 0x18, 0x18, 0x3C, 0x3C, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x6C, 0xD8, 0x6C, 0x36, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xD8, 0x6C, 0x36,
    0x6C, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x44, 0x11, 0x44,
    0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44,
    0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA,
    0x55, 0xAA, 0x55, 0xAA, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77,
    0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8, 0x18, 0xF8,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0xF6, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x18, 0xF8,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x36, 0x36, 0x36, 0x36,
    0x36, 0xF6, 0x06, 0xF6, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x06, 0xF6,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0xF6, 0x06, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xFE, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8, 0x18, 0xF8,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xF8, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x1F, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x37,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x37, 0x30, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x30, 0x37, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xF7, 0x00, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xFF, 0x00, 0xF7, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x37, 0x30, 0x37, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x36, 0x36, 0x36,
    0x36, 0xF7, 0x00, 0xF7, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x18, 0x18, 0x18, 0x18, 0x18, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xFF, 0x00, 0xFF, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x3F,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x1F, 0x18, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x18, 0x1F, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3F,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0xFF, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x18, 0x18, 0x18, 0x18, 0x18, 0xFF, 0x18, 0xFF, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xF8,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x1F, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF0, 0xF0, 0xF0, 0xF0,
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
    0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
    0x0F, 0x0F, 0x0F, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x76, 0xDC, 0xD8, 0xD8, 0xD8, 0xDC, 0x76, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x78, 0xCC, 0xCC, 0xCC, 0xD8, 0xCC, 0xC6, 0xC6, 0xC6, 0xCC,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xC6, 0xC6, 0xC0, 0xC0, 0xC0,
    0xC0, 0xC0, 0xC0, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFE, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xFE, 0xC6, 0x60, 0x30, 0x18, 0x30, 0x60, 0xC6, 0xFE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0xD8, 0xD8,
    0xD8, 0xD8, 0xD8, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x7C, 0x60, 0x60, 0xC0, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x18, 0x3C, 0x66, 0x66,
    0x66, 0x3C, 0x18, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38,
    0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0x6C, 0x38, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x38, 0x6C, 0xC6, 0xC6, 0xC6, 0x6C, 0x6C, 0x6C, 0x6C, 0xEE,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x30, 0x18, 0x0C, 0x3E, 0x66,
    0x66, 0x66, 0x66, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x7E, 0xDB, 0xDB, 0xDB, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x03, 0x06, 0x7E, 0xDB, 0xDB, 0xF3, 0x7E, 0x60, 0xC0,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1C, 0x30, 0x60, 0x60, 0x7C, 0x60,
    0x60, 0x60, 0x30, 0x1C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00, 0xFE, 0x00, 0x00, 0xFE, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x7E, 0x18,
    0x18, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30,
    0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x00, 0x7E,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x1B, 0x1B, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0xD8, 0xD8, 0xD8, 0x70, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x7E, 0x00, 0x18, 0x18, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0xDC, 0x00,
    0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0x6C, 0x6C,
    0x38, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x0C, 0x0C,
    0x0C, 0x0C, 0x0C, 0xEC, 0x6C, 0x6C, 0x3C, 0x1C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xD8, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x70, 0xD8, 0x30, 0x60, 0xC8, 0xF8, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00};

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

/* Shared accessors for the GL backend (gl_render.c) */
const uint8_t *df_screen_font_data(void) { return df_font_8x16; }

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
  if (g_df_screen)
    g_df_screen->frame_dirty = true;
  if (gl_render_active())
    gl_palette_update(idx, r, g, b);
}

/* Global renderer instance */
DF_Renderer *g_df_screen = NULL;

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

static void key_queue_grow(void)
{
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

static void key_queue_push(uint16_t key)
{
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
static uint8_t rgfw_mods_to_df(DF_Keymod mod)
{
    uint8_t m = 0;
    if (mod & DF_MOD_SHIFT)      m |= (LEFTSHIFT | RIGHTSHIFT);
    if (mod & DF_MOD_CONTROL)    m |= CTRLKEY;
    if (mod & DF_MOD_ALT)        m |= ALTKEY;
    if (mod & DF_MOD_CAPS_LOCK)   m |= CAPSLOCK;
    if (mod & DF_MOD_NUM_LOCK)    m |= NUMLOCK;
    if (mod & DF_MOD_SCROLL_LOCK) m |= SCROLLLOCK;
    return m;
}

/* ALT_<key> codes in the same order as altconvert[] in console.c */
static const uint16_t alt_key_codes[] = {
    ALT_A, ALT_B, ALT_C, ALT_D, ALT_E, ALT_F, ALT_G, ALT_H,
    ALT_I, ALT_J, ALT_K, ALT_L, ALT_M, ALT_N, ALT_O, ALT_P,
    ALT_Q, ALT_R, ALT_S, ALT_T, ALT_U, ALT_V, ALT_W, ALT_X,
    ALT_Y, ALT_Z,
    ALT_1, ALT_2, ALT_3, ALT_4, ALT_5,
    ALT_6, ALT_7, ALT_8, ALT_9, ALT_0
};

/* Map an Alt+<char> to its D-Flat ALT_x code, or 0 */
static uint16_t map_alt_key(DF_Key k)
{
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
static uint16_t df_map_dos_key(DF_Key k)
{
    /* Alt+F1..F10 produce the D-Flat ALT_Fx codes (Alt+F4 closes,
       Alt+F6 cycles document windows) */
    if (df_mods & ALTKEY)    {
        switch (k) {
            case DF_KEY_F1:  return ALT_F1;  case DF_KEY_F2:  return ALT_F2;
            case DF_KEY_F3:  return ALT_F3;  case DF_KEY_F4:  return ALT_F4;
            case DF_KEY_F5:  return ALT_F5;  case DF_KEY_F6:  return ALT_F6;
            case DF_KEY_F7:  return ALT_F7;  case DF_KEY_F8:  return ALT_F8;
            case DF_KEY_F9:  return ALT_F9;  case DF_KEY_F10: return ALT_F10;
            case DF_KEY_BACK_SPACE: return ALT_BS;
            case DF_KEY_DELETE:    return ALT_DEL;
            default: break;
        }
    }
    /* Ctrl+Insert produces CTRL_INS (these combos were previously
       detected via the BIOS keyboard port, which no longer exists) */
    if (df_mods & CTRLKEY)    {
        if (k == DF_KEY_INSERT)
            return CTRL_INS;
    }
    switch (k) {
        case DF_KEY_UP:        return UP;
        case DF_KEY_DOWN:      return DN;
        case DF_KEY_LEFT:      return BS;
        case DF_KEY_RIGHT:     return FWD;
        case DF_KEY_HOME:      return HOME;
        case DF_KEY_END:       return END;
        case DF_KEY_PAGE_UP:    return PGUP;
        case DF_KEY_PAGE_DOWN:  return PGDN;
        case DF_KEY_INSERT:    return INS;
        case DF_KEY_DELETE:    return DEL;
        case DF_KEY_BACK_SPACE: return RUBOUT;
        case DF_KEY_RETURN:    return '\r';
        case DF_KEY_TAB:       return '\t';
        case DF_KEY_ESCAPE:    return ESC;
        case DF_KEY_F1:  return F1;   case DF_KEY_F2:  return F2;
        case DF_KEY_F3:  return F3;   case DF_KEY_F4:  return F4;
        case DF_KEY_F5:  return F5;   case DF_KEY_F6:  return F6;
        case DF_KEY_F7:  return F7;   case DF_KEY_F8:  return F8;
        case DF_KEY_F9:  return F9;   case DF_KEY_F10: return F10;
        case DF_KEY_PAD1:       return '1';
        case DF_KEY_PAD2:       return '2';
        case DF_KEY_PAD3:       return '3';
        case DF_KEY_PAD4:       return '4';
        case DF_KEY_PAD5:       return '5';
        case DF_KEY_PAD6:       return '6';
        case DF_KEY_PAD7:       return '7';
        case DF_KEY_PAD8:       return '8';
        case DF_KEY_PAD9:       return '9';
        case DF_KEY_PAD0:       return '0';
        case DF_KEY_PAD_PERIOD:  return '.';
        case DF_KEY_PAD_RETURN:  return '\r';
        case DF_KEY_PAD_MINUS:   return '-';
        case DF_KEY_PAD_PLUS:    return '+';
        case DF_KEY_PAD_MULTIPLY:return '*';
        case DF_KEY_PAD_SLASH:   return '/';
        case DF_KEY_PAD_EQUAL:   return '=';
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
static uint16_t map_mouse_button(DF_MouseButton b)
{
    switch (b) {
        case DF_MOUSE_LEFT:   return 1;
        case DF_MOUSE_RIGHT:  return 2;
        case DF_MOUSE_MIDDLE: return 4;
        default:               return 8;
    }
}

/* Compute the integer scale and centering offset used to draw the
   text grid into the pixel buffer. Cells have a layout pitch of
   8*zoom x 16*zoom; render_scale (device px per font pixel) folds the
   zoom in, so all downstream consumers (mouse mapping, rasterizers,
   cursor) scale automatically. */
static void update_render_metrics(void)
{
    if (!g_df_screen)
        return;
    int z = g_df_screen->zoom;
    if (z < 1)
        z = 1;
    int cell_w = g_df_screen->df_screen_state.width * 8 * z;
    int cell_h = g_df_screen->df_screen_state.height * 16 * z;
    int sx = g_df_screen->screen_width / cell_w;
    int sy = g_df_screen->screen_height / cell_h;
    int s = sx < sy ? sx : sy;
    if (s < 1)
        s = 1;
    g_df_screen->render_scale = s * z;
    g_df_screen->render_ox =
        (g_df_screen->screen_width -
         g_df_screen->df_screen_state.width * 8 * g_df_screen->render_scale) / 2;
    g_df_screen->render_oy =
        (g_df_screen->screen_height -
         g_df_screen->df_screen_state.height * 16 * g_df_screen->render_scale) / 2;
    /* scale/offset changes repaint the whole grid even when the
       cell contents are identical */
    g_df_screen->frame_dirty = true;
}

/* Initialization */
bool df_screen_init(const char *title) {
#ifdef DFLAT_HEADLESS
  (void)title;
#endif
  /* Create global renderer instance */
  g_df_screen = malloc(sizeof(DF_Renderer));
  if (!g_df_screen)
    return false;
  memset(g_df_screen, 0, sizeof(DF_Renderer));

#ifndef DFLAT_HEADLESS
  /* Initialize DF */
  if (df_init("D-Flat", 0) < 0) {
    free(g_df_screen);
    g_df_screen = NULL;
    return false;
  }
#endif

  /* Initialize VGA state */
  g_df_screen->df_screen_state.width = DF_TEXT_WIDTH;
  g_df_screen->df_screen_state.height = DF_TEXT_HEIGHT;
  g_df_screen->df_screen_state.cursor_row = 0;
  g_df_screen->df_screen_state.cursor_col = 0;
  g_df_screen->df_screen_state.cursor_visible = true;
  g_df_screen->df_screen_state.cursor_blink = true;
  g_df_screen->df_screen_state.blink_enabled = true;
  g_df_screen->df_screen_state.cursor_x0 = 0;
  g_df_screen->df_screen_state.cursor_x1 = 8;
  g_df_screen->df_screen_state.cursor_y0 = 0;
  g_df_screen->df_screen_state.cursor_y1 = 16;
  g_df_screen->df_screen_state.current_attr = DF_ATTR(DF_LIGHTGRAY, DF_BLACK);

  /* Allocate text buffer */
  g_df_screen->df_screen_state.buffer =
      malloc(g_df_screen->df_screen_state.width *
             g_df_screen->df_screen_state.height * sizeof(DF_Cell));
  if (!g_df_screen->df_screen_state.buffer) {
    free(g_df_screen);
    g_df_screen = NULL;
    return false;
  }

  /* Clear buffer */
  memset(g_df_screen->df_screen_state.buffer, 0,
         g_df_screen->df_screen_state.width * g_df_screen->df_screen_state.height *
             sizeof(DF_Cell));

  /* Set screen dimensions */
  g_df_screen->screen_width = 640;
  g_df_screen->screen_height = 400;

#ifndef DFLAT_HEADLESS
  /* Request an OpenGL 3.3 core context; if context creation fails the
     window is still usable through the software rasterizer. The hints
     struct must outlive window creation (DF stores the pointer). */
  static DF_GlHints df_screen_gl_hints = {
      .profile = DF_GL_CORE, .major = 3, .minor = 3,
      .doubleBuffer = DF_TRUE, .depth = 0, .stencil = 0,
      .samples = 0, .sRGB = DF_FALSE, .robustness = DF_FALSE,
      .debug = DF_FALSE, .noError = DF_FALSE,
      .releaseBehavior = DF_GL_RELEASE_NONE, .renderer = DF_GL_ACCELERATED
  };
  df_set_global_hints_open_gl(&df_screen_gl_hints);

  /* Load the GL function tables before context creation: GLX/WGL/CGL
     procs on native platforms, EGL procs under Wayland. Failure here
     just means no GL context — the software path still works. */
#ifdef DF_WAYLAND
  if (df_using_wayland())
    df_load_egl();
  else
#endif
    df_load_gl();

  /* Create DF window */
  g_df_screen->window =
      df_window_create(title, 0, 0, g_df_screen->screen_width,
                        g_df_screen->screen_height,
                        DF_WINDOW_NO_POSITION | DF_WINDOW_OPEN_GL);
  if (!g_df_screen->window) {
    free(g_df_screen->df_screen_state.buffer);
    free(g_df_screen);
    g_df_screen = NULL;
    return false;
  }

  /* Try the OpenGL renderer; on any failure fall back to the
     software rasterizer (pixel buffer + surface + blitSurface). */
  gl_render_init(g_df_screen->window);

  if (!gl_render_active()) {
  /* Allocate pixel buffer */
  g_df_screen->pixel_buffer =
      malloc(g_df_screen->screen_width * g_df_screen->screen_height * 3);
  if (!g_df_screen->pixel_buffer) {
    free(g_df_screen->df_screen_state.buffer);
    df_window_close(g_df_screen->window);
    free(g_df_screen);
    g_df_screen = NULL;
    return false;
  }

  /* Clear pixel buffer */
  memset(g_df_screen->pixel_buffer, 0,
         g_df_screen->screen_width * g_df_screen->screen_height * 3);

  /* Create software surface */
  g_df_screen->surface = df_window_create_surface(
      g_df_screen->window, g_df_screen->pixel_buffer,
      g_df_screen->screen_width, g_df_screen->screen_height,
      DF_FORMAT_RGB8);
  if (!g_df_screen->surface) {
    free(g_df_screen->pixel_buffer);
    free(g_df_screen->df_screen_state.buffer);
    df_window_close(g_df_screen->window);
    free(g_df_screen);
    g_df_screen = NULL;
    return false;
  }
  }

  /* Enable events */
  df_window_set_enabled_events(
      g_df_screen->window,
      DF_EVENT_KEY_EVENTS_FLAG | DF_EVENT_MOUSE_EVENTS_FLAG | DF_EVENT_WINDOW_EVENTS_FLAG |
          DF_EVENT_WINDOW_FOCUS_EVENTS_FLAG | DF_EVENT_WINDOW_CLOSE_FLAG);

  /* Don't allow shrinking below one text cell grid */
  df_window_set_min_size(g_df_screen->window,
                         DF_TEXT_WIDTH * 8, DF_TEXT_HEIGHT * 16);

  /* Repaint immediately on resize events: on Windows WM_SIZE arrives
     inside the modal move/size loop where the main loop is blocked,
     so without this the display would only update on mouse release */
  df_set_event_callback(DF_EVENT_WINDOW_RESIZED, df_screen_on_window_resized);
#endif

  /* Initialize other state */
  g_df_screen->zoom = 1;
  g_df_screen->blink_counter = 0;
  g_df_screen->blink_state = -1; /* no blink phase rendered yet */
  g_df_screen->frame_dirty = true; /* first frame must render */
  g_df_screen->should_close = false;
  key_q_head = 0;
  key_q_count = 0;
  g_df_screen->mouse_buttons = 0;
  g_df_screen->mouse_row = 0;
  g_df_screen->mouse_col = 0;
  g_df_screen->resize_callback = NULL;
  g_df_screen->close_callback = NULL;

  update_render_metrics();

  return true;
}

/* Shutdown */
void df_screen_shutdown(void) {
  if (!g_df_screen)
    return;

  gl_render_shutdown();

  if (g_df_screen->surface) {
    df_surface_free(g_df_screen->surface);
    g_df_screen->surface = NULL;
  }

  if (g_df_screen->pixel_buffer) {
    free(g_df_screen->pixel_buffer);
    g_df_screen->pixel_buffer = NULL;
  }

  if (g_df_screen->window) {
    df_window_close(g_df_screen->window);
    g_df_screen->window = NULL;
  }

  if (g_df_screen->df_screen_state.buffer) {
    free(g_df_screen->df_screen_state.buffer);
    g_df_screen->df_screen_state.buffer = NULL;
  }

  free(g_df_screen);
  g_df_screen = NULL;
}

/* Clear screen */
void df_screen_clear_screen(void) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer)
    return;

  DF_Cell empty_cell = {' ', g_df_screen->df_screen_state.current_attr};
  for (int i = 0;
       i < g_df_screen->df_screen_state.width * g_df_screen->df_screen_state.height;
       i++) {
    g_df_screen->df_screen_state.buffer[i] = empty_cell;
  }
  g_df_screen->frame_dirty = true;
}

/* Clear window */
void df_screen_clear_window(uint16_t row1, uint16_t col1, uint16_t row2,
                      uint16_t col2) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer)
    return;

  DF_Cell empty_cell = {' ', g_df_screen->df_screen_state.current_attr};

  for (uint16_t row = row1;
       row <= row2 && row < g_df_screen->df_screen_state.height; row++) {
    for (uint16_t col = col1;
         col <= col2 && col < g_df_screen->df_screen_state.width; col++) {
      g_df_screen->df_screen_state
          .buffer[row * g_df_screen->df_screen_state.width + col] = empty_cell;
    }
  }
  g_df_screen->frame_dirty = true;
}

/* Write character */
void df_screen_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer)
    return;
  if (row >= g_df_screen->df_screen_state.height ||
      col >= g_df_screen->df_screen_state.width)
    return;

  g_df_screen->df_screen_state.buffer[row * g_df_screen->df_screen_state.width + col]
      .character = ch;
  g_df_screen->df_screen_state.buffer[row * g_df_screen->df_screen_state.width + col]
      .attribute = attr;
  g_df_screen->frame_dirty = true;
}

/* Write string */
void df_screen_write_string(const char *str, uint16_t row, uint16_t col,
                      uint8_t attr) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer || !str)
    return;
  if (row >= g_df_screen->df_screen_state.height)
    return;

  uint16_t len = strlen(str);
  for (uint16_t i = 0; i < len && col + i < g_df_screen->df_screen_state.width;
       i++) {
    g_df_screen->df_screen_state
        .buffer[row * g_df_screen->df_screen_state.width + col + i]
        .character = (uint8_t)str[i];
    g_df_screen->df_screen_state
        .buffer[row * g_df_screen->df_screen_state.width + col + i]
        .attribute = attr;
  }
  g_df_screen->frame_dirty = true;
}

/* Read character */
uint16_t df_screen_read_char(uint16_t row, uint16_t col) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer)
    return 0;
  if (row >= g_df_screen->df_screen_state.height ||
      col >= g_df_screen->df_screen_state.width)
    return 0;

  DF_Cell cell = g_df_screen->df_screen_state
                      .buffer[row * g_df_screen->df_screen_state.width + col];
  return cell.character | (cell.attribute << 8);
}

/* Read rectangle */
void df_screen_read_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2,
                   void *buffer) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer || !buffer)
    return;

  uint16_t *dest = (uint16_t *)buffer;
  for (uint16_t row = row1;
       row <= row2 && row < g_df_screen->df_screen_state.height; row++) {
    for (uint16_t col = col1;
         col <= col2 && col < g_df_screen->df_screen_state.width; col++) {
      DF_Cell cell = g_df_screen->df_screen_state
                          .buffer[row * g_df_screen->df_screen_state.width + col];
      *dest++ = cell.character | (cell.attribute << 8);
    }
  }
}

/* Write rectangle */
void df_screen_write_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2,
                    const void *buffer) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer || !buffer)
    return;

  const uint16_t *src = (const uint16_t *)buffer;
  for (uint16_t row = row1;
       row <= row2 && row < g_df_screen->df_screen_state.height; row++) {
    for (uint16_t col = col1;
         col <= col2 && col < g_df_screen->df_screen_state.width; col++) {
      uint16_t val = *src++;
      g_df_screen->df_screen_state
          .buffer[row * g_df_screen->df_screen_state.width + col]
          .character = val & 0xFF;
      g_df_screen->df_screen_state
          .buffer[row * g_df_screen->df_screen_state.width + col]
          .attribute = (val >> 8) & 0xFF;
    }
  }
  g_df_screen->frame_dirty = true;
}

/* Set cursor */
void df_screen_set_cursor(uint16_t row, uint16_t col) {
  if (!g_df_screen)
    return;
  if (row < g_df_screen->df_screen_state.height)
    g_df_screen->df_screen_state.cursor_row = row;
  if (col < g_df_screen->df_screen_state.width)
    g_df_screen->df_screen_state.cursor_col = col;
  g_df_screen->frame_dirty = true;
}

/* Set cursor visible */
void df_screen_set_cursor_visible(bool visible) {
  if (!g_df_screen)
    return;
  g_df_screen->df_screen_state.cursor_visible = visible;
  g_df_screen->frame_dirty = true;
}

/* Get cursor */
void df_screen_get_cursor(uint16_t *row, uint16_t *col) {
  if (!g_df_screen)
    return;
  if (row)
    *row = g_df_screen->df_screen_state.cursor_row;
  if (col)
    *col = g_df_screen->df_screen_state.cursor_col;
}

/* Set the cursor shape. The VGA hardware cursor is a full-width
   scan-line band, so both shapes are horizontal strips: BLOCK fills
   the cell (overwrite mode), LINE is a bottom underscore band
   (insert mode) */
void df_screen_set_cursor_shape(int shape) {
  if (!g_df_screen)
    return;
  if (shape == DF_CURSOR_LINE) {
    g_df_screen->df_screen_state.cursor_x0 = 0;
    g_df_screen->df_screen_state.cursor_x1 = 8;
    g_df_screen->df_screen_state.cursor_y0 = 13;
    g_df_screen->df_screen_state.cursor_y1 = 16;
  } else {
    g_df_screen->df_screen_state.cursor_x0 = 0;
    g_df_screen->df_screen_state.cursor_x1 = 8;
    g_df_screen->df_screen_state.cursor_y0 = 0;
    g_df_screen->df_screen_state.cursor_y1 = 16;
  }
  g_df_screen->frame_dirty = true;
}

/* Current blink phase; updated once per df_screen_render_display call */
bool df_screen_cursor_blink_on(void) {
  return g_df_screen ? g_df_screen->df_screen_state.cursor_blink
                        : false;
}

/* Apply a new window size (in window pixels): grow/shrink the RGB
   pixel buffer and recreate the surface against it in software mode
   (RGB8 = 3 bytes/px); the GL renderer needs no pixel buffer. Then
   adapt the text grid to the new size and recompute render metrics. */
static void apply_window_size(int w, int h) {
  if (!g_df_screen || w <= 0 || h <= 0)
    return;

  bool size_ok = gl_render_active();
  if (size_ok) {
    g_df_screen->screen_width = (uint16_t)w;
    g_df_screen->screen_height = (uint16_t)h;
  } else {
    uint8_t *nb = (uint8_t *)malloc((size_t)w * h * 3);
    if (nb) {
      DF_Surface *ns = df_window_create_surface(
          g_df_screen->window, nb, w, h, DF_FORMAT_RGB8);
      if (ns) {
        if (g_df_screen->surface)
          df_surface_free(g_df_screen->surface);
        free(g_df_screen->pixel_buffer);
        g_df_screen->surface = ns;
        g_df_screen->pixel_buffer = nb;
        g_df_screen->screen_width = (uint16_t)w;
        g_df_screen->screen_height = (uint16_t)h;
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
  int z = g_df_screen->zoom;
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
  if (g_df_screen->resize_callback)
    g_df_screen->resize_callback((uint16_t)w, (uint16_t)h);
}

#ifndef DFLAT_HEADLESS
/* DF event callback invoked inside the platform event source. On
   Windows WM_SIZE is dispatched inside the modal move/size loop, so
   the main loop cannot drain the queued event until the drag ends;
   applying the size and repainting here makes the client area track
   the drag live. The queued event is still processed afterwards and
   re-applies the same values, so this is idempotent. */
static void df_screen_on_window_resized(const DF_Event *e) {
  if (!g_df_screen || !g_df_screen->window)
    return;
  apply_window_size(e->update.w, e->update.h);
  df_screen_render_display();
}
#endif

/* Process events */
void df_screen_process_events(void) {
  if (!g_df_screen || !g_df_screen->window)
    return;

  df_poll_events();

  /* Process DF events */
  DF_Event event;
  while (df_window_check_event(g_df_screen->window, &event) == DF_TRUE) {
    /* Handle mouse motion: convert pixel coords to text cells,
       accounting for letterbox offset and integer scale */
    if (event.type == DF_EVENT_MOUSE_MOTION) {
      int s = g_df_screen->render_scale;
      int mx = event.mouse.x - g_df_screen->render_ox;
      int my = event.mouse.y - g_df_screen->render_oy;
      int col = mx / (8 * s);
      int row = my / (16 * s);
      if (col < 0) col = 0;
      if (row < 0) row = 0;
      if (col >= g_df_screen->df_screen_state.width)
        col = g_df_screen->df_screen_state.width - 1;
      if (row >= g_df_screen->df_screen_state.height)
        row = g_df_screen->df_screen_state.height - 1;
      g_df_screen->mouse_row = (uint16_t)row;
      g_df_screen->mouse_col = (uint16_t)col;
    }

    /* Handle mouse button press */
    if (event.type == DF_EVENT_MOUSE_BUTTON_PRESSED) {
      g_df_screen->mouse_buttons |=
          map_mouse_button(event.button.value);
    }

    /* Handle mouse button release */
    if (event.type == DF_EVENT_MOUSE_BUTTON_RELEASED) {
      g_df_screen->mouse_buttons &=
          (uint16_t)~map_mouse_button(event.button.value);
    }

    /* Handle keyboard key press/release: track modifiers and
       translate non-text keys to D-Flat key codes */
    if (event.type == DF_EVENT_KEY_PRESSED || event.type == DF_EVENT_KEY_RELEASED) {
      df_mods = rgfw_mods_to_df(event.key.mod);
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
      if (!g_df_screen->close_callback ||
          !g_df_screen->close_callback())
        g_df_screen->should_close = true;
    }

    /* Handle window resize: in software mode grow/shrink the RGB pixel
       buffer and recreate the surface against it (RGB8 = 3 bytes/px);
       the GL renderer needs no pixel buffer and picks up the new size
       from df_window_get_size_in_pixels each frame */
    if (event.type == DF_EVENT_WINDOW_RESIZED) {
      apply_window_size(event.update.w, event.update.h);
    }
  }
}

/* Reconcile renderer state with the window's actual size. Called from
   the DF_EVENT_WINDOW_RESIZED event, and directly after programmatic
   df_window_resize calls: on Windows a resize issued while the
   window is still hidden produces no WM_SIZE, so the event never
   arrives and screen dims/metrics would stay stale. */
static void sync_window_size(void) {
  if (!g_df_screen || !g_df_screen->window)
    return;
  i32 w = 0, h = 0;
  if (!df_window_fetch_size(g_df_screen->window, &w, &h))
    return;
  if (w == g_df_screen->screen_width &&
      h == g_df_screen->screen_height)
    return;
  apply_window_size(w, h);
}

/* Pump pending DF events once, then block up to wait_ms for the
   next one. Used by waitformouse() so the button-release event is
   actually seen while D-Flat waits. */
void df_screen_pump_events(int wait_ms) {
#ifdef DFLAT_HEADLESS
  (void)wait_ms;
#endif
  if (g_df_screen == NULL)
    return;
  df_screen_process_events();
  /* render so transient states (e.g. a pushed button while
     waitformouse blocks) become visible while waiting */
  df_screen_render_display();
#ifndef DFLAT_HEADLESS
  df_wait_for_event(wait_ms);
#endif
}

/* Register the OS-window-close callback */
void df_screen_set_close_callback(bool (*callback)(void)) {
  if (g_df_screen)
    g_df_screen->close_callback = callback;
}

/* Register the screen-resize callback (grid size changed) */
void df_screen_set_resize_callback(void (*callback)(uint16_t, uint16_t)) {
  if (g_df_screen)
    g_df_screen->resize_callback = callback;
}

/* Set the native OS window title */
void df_screen_set_window_title(const char *title) {
  if (g_df_screen && g_df_screen->window && title)
    df_window_set_name(g_df_screen->window, title);
}

/* Apply the full native window chrome mask (DF_DECOR_* bits, which
   mirror the DF chrome bit positions). No-op headless. */
void df_screen_set_window_chrome(unsigned decor) {
  if (g_df_screen && g_df_screen->window)
    df_window_set_chrome((DF_Window *)g_df_screen->window,
                          (DF_Chrome)decor);
}

/* Lock or unlock interactive window resizing via DF_WINDOW_NO_RESIZE.
   Locking pins min==max to the current window size; unlocking restores
   the one-cell minimum (zoom-aware) and clears the maximum. */
void df_screen_set_window_resizable(bool resizable) {
  if (!g_df_screen || !g_df_screen->window)
    return;
  DF_Window *w = (DF_Window *)g_df_screen->window;
  u32 flags = df_window_get_flags(w);
  if (resizable) {
    if (flags & DF_WINDOW_NO_RESIZE)
      return;
    flags &= ~DF_WINDOW_NO_RESIZE;
    df_window_set_flags(w, (DF_WindowFlags)flags);
    /* setFlags cleared min==max back to 0,0; restore the cell minimum */
    int z = g_df_screen->zoom;
    if (z < 1)
      z = 1;
    df_window_set_min_size(w, DF_TEXT_WIDTH * 8 * z,
                           DF_TEXT_HEIGHT * 16 * z);
  } else {
    if (flags & DF_WINDOW_NO_RESIZE)
      return;
    flags |= DF_WINDOW_NO_RESIZE;
    df_window_set_flags(w, (DF_WindowFlags)flags);
  }
}

/* Should close */
bool df_screen_should_close(void) {
  if (!g_df_screen)
    return true;
  return g_df_screen->should_close;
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
  if (!g_df_screen)
    return 0;
  return g_df_screen->mouse_buttons;
}

/* Test hook: inject mouse state so collect_events sees real
   button/position transitions (primarily for headless tests;
   harmless in GUI builds where DF events overwrite it). */
void df_screen_test_mouse(uint16_t buttons, uint16_t row, uint16_t col) {
  if (!g_df_screen)
    return;
  g_df_screen->mouse_buttons = buttons;
  g_df_screen->mouse_row = row;
  g_df_screen->mouse_col = col;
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
  if (!g_df_screen)
    return;
  if (row)
    *row = g_df_screen->mouse_row;
  if (col)
    *col = g_df_screen->mouse_col;
}

/* Get width */
uint16_t df_screen_get_width(void) {
  if (!g_df_screen)
    return 0;
  return g_df_screen->df_screen_state.width;
}

/* Get height */
uint16_t df_screen_get_height(void) {
  if (!g_df_screen)
    return 0;
  return g_df_screen->df_screen_state.height;
}

/* Change the text grid dimensions. The top-left overlapping
   region of the cell buffer is preserved (terminal-style
   resize); new cells are cleared to blanks. */
bool df_screen_set_size(uint16_t cols, uint16_t rows) {
  if (!g_df_screen || cols == 0 || rows == 0)
    return false;
  if (cols == g_df_screen->df_screen_state.width &&
      rows == g_df_screen->df_screen_state.height)
    return true;

  DF_Cell *nb = (DF_Cell *)malloc((size_t)cols * rows * sizeof(DF_Cell));
  if (!nb)
    return false;

  /* fill with blank cells using the current attribute */
  for (size_t i = 0; i < (size_t)cols * rows; i++) {
    nb[i].character = ' ';
    nb[i].attribute = g_df_screen->df_screen_state.current_attr;
  }

  /* copy the overlapping top-left region */
  uint16_t cc = cols < g_df_screen->df_screen_state.width
                    ? cols
                    : g_df_screen->df_screen_state.width;
  uint16_t cr = rows < g_df_screen->df_screen_state.height
                    ? rows
                    : g_df_screen->df_screen_state.height;
  for (uint16_t r = 0; r < cr; r++) {
    memcpy(&nb[(size_t)r * cols],
           &g_df_screen->df_screen_state.buffer[(size_t)r *
                                              g_df_screen->df_screen_state.width],
           cc * sizeof(DF_Cell));
  }

  free(g_df_screen->df_screen_state.buffer);
  g_df_screen->df_screen_state.buffer = nb;
  g_df_screen->df_screen_state.width = cols;
  g_df_screen->df_screen_state.height = rows;

  /* keep the cursor inside the new grid */
  if (g_df_screen->df_screen_state.cursor_row >= rows)
    g_df_screen->df_screen_state.cursor_row = rows - 1;
  if (g_df_screen->df_screen_state.cursor_col >= cols)
    g_df_screen->df_screen_state.cursor_col = cols - 1;
  g_df_screen->frame_dirty = true;
  return true;
}

/* Set the text grid dimensions and resize the OS window so the
   requested cell count fits. Values below the 80x25 minimum are
   clamped up; if the window manager grants less than requested, the
   ensuing resize event derives the final grid size. */
bool df_screen_set_cell_size(uint16_t cols, uint16_t rows) {
  if (!g_df_screen)
    return false;
  if (cols < DF_TEXT_WIDTH)
    cols = DF_TEXT_WIDTH;
  if (rows < DF_TEXT_HEIGHT)
    rows = DF_TEXT_HEIGHT;

  if (!df_screen_set_size(cols, rows))
    return false;
  update_render_metrics();

  if (g_df_screen->window) {
    int z = g_df_screen->zoom;
    if (z < 1)
      z = 1;
    df_window_resize(g_df_screen->window, cols * 8 * z,
                       rows * 16 * z);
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
  if (!g_df_screen || z < 1 || z > 16)
    return false;
  if (z == g_df_screen->zoom)
    return true;

  int cols = g_df_screen->df_screen_state.width;
  int rows = g_df_screen->df_screen_state.height;
  g_df_screen->zoom = z;
  update_render_metrics();

  if (g_df_screen->window) {
    /* keep at least the 80x25-cell minimum visible at this zoom;
       a resize-locked window already has min==max pinned */
    if (!(df_window_get_flags((DF_Window *)g_df_screen->window) &
          DF_WINDOW_NO_RESIZE))
      df_window_set_min_size(g_df_screen->window,
                             DF_TEXT_WIDTH * 8 * z, DF_TEXT_HEIGHT * 16 * z);
    /* resize so the same grid fills the window (s_base is ~1 in
       practice; any remainder becomes letterbox) */
    df_window_resize(g_df_screen->window, cols * 8 * z, rows * 16 * z);
    /* Same hidden-window caveat as df_screen_set_cell_size: reconcile now in
       case no resize event is generated. */
    sync_window_size();
  }
  return true;
}

int df_screen_get_zoom(void) {
  return g_df_screen ? g_df_screen->zoom : 1;
}

/* Render text buffer to pixel buffer using VGA palette and font.
   The 80x25 text grid is drawn at native 8x16 font resolution
   scaled by render_scale, centered with black letterbox borders. */
static void df_screen_render(void) {
  if (!g_df_screen || !g_df_screen->df_screen_state.buffer ||
      !g_df_screen->pixel_buffer)
    return;

  int sw = g_df_screen->screen_width;
  int sh = g_df_screen->screen_height;
  int s = g_df_screen->render_scale;
  int ox = g_df_screen->render_ox;
  int oy = g_df_screen->render_oy;

  /* Clear pixel buffer with black background (letterbox) */
  memset(g_df_screen->pixel_buffer, 0, (size_t)sw * sh * 3);

  /* Render each character */
  for (uint16_t row = 0; row < g_df_screen->df_screen_state.height; row++) {
    for (uint16_t col = 0; col < g_df_screen->df_screen_state.width; col++) {
      DF_Cell cell = g_df_screen->df_screen_state.buffer[
          row * g_df_screen->df_screen_state.width + col];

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
              g_df_screen->pixel_buffer[offset] = c.r;
              g_df_screen->pixel_buffer[offset + 1] = c.g;
              g_df_screen->pixel_buffer[offset + 2] = c.b;
            }
          }
        }
      }
    }
  }

  /* Update and blit surface */
  if (g_df_screen->surface && g_df_screen->window) {
    df_window_blit_surface(g_df_screen->window, g_df_screen->surface);
  }

  /* Render cursor if visible and in the "on" blink phase: fill the
     cursor shape rect (font pixels) inside the cursor's cell */
  if (g_df_screen->df_screen_state.cursor_visible &&
      g_df_screen->df_screen_state.cursor_blink) {
    int cursor_row = g_df_screen->df_screen_state.cursor_row;
    int cursor_col = g_df_screen->df_screen_state.cursor_col;

    if (cursor_row < g_df_screen->df_screen_state.height &&
        cursor_col < g_df_screen->df_screen_state.width) {
      int cx = ox + (cursor_col * 8 +
                     g_df_screen->df_screen_state.cursor_x0) * s;
      int cy = oy + (cursor_row * 16 +
                     g_df_screen->df_screen_state.cursor_y0) * s;
      int cw = (g_df_screen->df_screen_state.cursor_x1 -
                g_df_screen->df_screen_state.cursor_x0) * s;
      int chh = (g_df_screen->df_screen_state.cursor_y1 -
                 g_df_screen->df_screen_state.cursor_y0) * s;

      for (int y = cy; y < cy + chh; y++) {
        for (int x = cx; x < cx + cw; x++) {
          if (x < 0 || x >= sw || y < 0 || y >= sh)
            continue;
          int offset = (y * sw + x) * 3;
          g_df_screen->pixel_buffer[offset] = 255;     /* R */
          g_df_screen->pixel_buffer[offset + 1] = 255; /* G */
          g_df_screen->pixel_buffer[offset + 2] = 255; /* B */
        }
      }

      /* Re-blit surface with cursor */
      df_window_blit_surface(g_df_screen->window, g_df_screen->surface);
    }
  }
}

/* Render and display. The full-grid rasterize/upload only runs when
   something actually changed (frame_dirty) or the cursor blink phase
   flipped; the phase itself is still refreshed every call so
   df_screen_cursor_blink_on() stays accurate. */
void df_screen_render_display(void) {
  /* Advance the cursor blink phase from the monotonic clock. Runs
     every dispatch_message pass (and inside df_screen_pump_events waits),
     so no OS timer is needed; headless builds update it too. */
  if (g_df_screen) {
    DF_TextMode *st = &g_df_screen->df_screen_state;
    st->cursor_blink = st->blink_enabled
        ? ((df_screen_time_ms() / DF_CURSOR_BLINK_MS) & 1) == 0
        : true;
    if ((int)st->cursor_blink != g_df_screen->blink_state) {
      g_df_screen->blink_state = (int)st->cursor_blink;
      if (st->cursor_visible)
        g_df_screen->frame_dirty = true;
    }
    if (!g_df_screen->frame_dirty)
      return;
    g_df_screen->frame_dirty = false;
  }
  if (gl_render_active()) {
    gl_render_frame(g_df_screen);
    return;
  }
  df_screen_render();
  /* Software surfaces are updated automatically via df_surface_update */
}

/* Block up to timeout_ms for OS input. No-op in headless builds and
   before the window exists; dispatch_message bounds the timeout by
   the nearest software deadline so timers still fire on time. */
void df_screen_idle_wait(int timeout_ms) {
#ifndef DFLAT_HEADLESS
  if (g_df_screen && g_df_screen->window) {
    /* A dirty frame must reach the screen promptly: message dispatch
       can mark the screen dirty after this pass's df_screen_render_display
       already ran, so sleeping here would stall the repaint until
       the next OS event or timer deadline. Returning lets the next
       dispatch_message pass render immediately. */
    if (g_df_screen->frame_dirty)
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
