/* df_screen.h - Pure C VGA Emulation Layer
 * Adapted from NTUI's C++ VGA emulation to pure C
 */

#ifndef DF_SCREEN_H
#define DF_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* VGA cell structure */
typedef struct {
    uint8_t character;
    uint8_t attribute;
} DF_Cell;

/* VGA text mode state */
typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t cursor_row;
    uint16_t cursor_col;
    bool cursor_visible;
    /* set when the cursor position is occluded (e.g. over an
       application bar): suppresses drawing without disturbing the
       saved visible flag */
    bool cursor_blocked;
    bool cursor_blink;
    bool blink_enabled;
    /* cursor shape as a rect in font pixels: x in 0..8, y in 0..16 */
    uint8_t cursor_x0;
    uint8_t cursor_x1;
    uint8_t cursor_y0;
    uint8_t cursor_y1;
    uint8_t current_attr;
    DF_Cell *buffer;
} DF_TextMode;

/* VGA renderer state */
typedef struct {
    void *window; /* DF_Window* */
    uint16_t screen_width;
    uint16_t screen_height;
    int blink_counter;
    int blink_state;
    bool should_close;
    int render_scale; /* device px per font pixel (includes zoom) */
    int render_ox;    /* letterbox offset X */
    int render_oy;    /* letterbox offset Y */
    int zoom;         /* integer display zoom: cell pitch is 8*zoom x 16*zoom px */
    bool frame_dirty; /* cell grid / palette / cursor changed since last render */
    DF_TextMode df_screen_state;
    uint16_t mouse_buttons;
    uint16_t mouse_row;
    uint16_t mouse_col;
    float scroll_accum_v; /* fractional vertical wheel lines pending */
    float scroll_accum_h; /* fractional horizontal wheel lines pending */
    void (*resize_callback)(uint16_t, uint16_t);
    bool (*close_callback)(void);
    void (*drop_callback)(const char *path);
    /* saved text-cursor positions (row<<16 | col), LIFO stack */
    uint32_t cursor_stack[64];
    uint8_t cursor_sp;
} DF_Renderer;

/* Global renderer instance */
DF_Renderer *df_screen_context(void);

/* Initialization and shutdown */
bool df_screen_init(const char *title);
void df_screen_shutdown(void);

/* Screen operations */
void df_screen_clear_screen(void);
void df_screen_clear_window(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2);

/* Character operations */
void df_screen_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr);
void df_screen_write_string(const char *str, uint16_t row, uint16_t col, uint8_t attr);
uint16_t df_screen_read_char(uint16_t row, uint16_t col);

/* Block operations (for df_video_read_rect/df_video_store_rect) */
void df_screen_read_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2, void *buffer);
void df_screen_write_rect(uint16_t row1, uint16_t col1, uint16_t row2, uint16_t col2, const void *buffer);

/* Cursor operations */
void df_screen_set_cursor(uint16_t row, uint16_t col);
void df_screen_set_cursor_visible(bool visible);
/* Suppress cursor drawing while the position is occluded; the
   visible flag is preserved so the cursor returns when cleared */
void df_screen_set_cursor_blocked(bool blocked);
bool df_screen_cursor_blocked(void);
bool df_screen_cursor_visible(void);
void df_screen_get_cursor(uint16_t *row, uint16_t *col);
/* Save/restore the text cursor position on a small LIFO stack
   (df_screen_save_cursor is a no-op when full, restore when empty) */
void df_screen_save_cursor(void);
void df_screen_restore_cursor(void);
/* Cursor shapes (rect in font pixels inside the cell) */
#define DF_CURSOR_BLOCK 0 /* full 8x16 cell - overwrite mode  */
#define DF_CURSOR_LINE 1  /* bottom scan-line band - insert   */
void df_screen_set_cursor_shape(int shape);
/* Current blink phase (updated once per df_screen_render_display) */
bool df_screen_cursor_blink_on(void);

/* Event processing */
void df_screen_process_events(void);
/* Pump platform events once, then sleep up to wait_ms milliseconds */
void df_screen_pump_events(int wait_ms);
/* Block up to timeout_ms waiting for OS input (no-op headless).
   Used by df_msg_dispatch to sleep while the queues are empty;
   timeout bounds the wait to the nearest software deadline. */
void df_screen_idle_wait(int timeout_ms);
bool df_screen_should_close(void);
/* Register a callback invoked when the OS window close is requested
   (titlebar X, Alt+F4, taskbar close). The callback should route the
   request into the D-Flat message system (e.g. CLOSE_WINDOW) so app
   shutdown logic such as save prompts still runs. It returns true if
   it took responsibility for the close; otherwise should_close is
   still set as a fallback. */
void df_screen_set_close_callback(bool (*callback)(void));
void df_screen_set_resize_callback(void (*callback)(uint16_t, uint16_t));
/* Register a callback invoked once per file dropped onto the OS
   window (native drag-and-drop). The argument is the dropped file's
   path. Requires DF_WINDOW_ALLOW_DND, enabled by df_screen_init. */
void df_screen_set_drop_callback(void (*callback)(const char *path));
/* Set the native OS window title (df_os_window_set_name). */
void df_screen_set_window_title(const char *title);

/* Native OS window chrome (decorations). Bit values mirror the platform
   chrome mask; pass the full desired mask to df_screen_set_window_chrome. */
#define DF_DECOR_FRAME 0x01    /* sizing border / thick frame    */
#define DF_DECOR_TITLE 0x02    /* title bar                      */
#define DF_DECOR_MINIMIZE 0x04 /* minimize button                */
#define DF_DECOR_MAXIMIZE 0x08 /* maximize button                */
#define DF_DECOR_CLOSE 0x10    /* close button (system menu / X) */
#define DF_DECOR_TASKBAR 0x20  /* taskbar button                 */
#define DF_DECOR_ALL 0x3F

/* Apply the full native window chrome mask (DF_DECOR_* bits).
   No-op in headless builds or before df_screen_init. */
void df_screen_set_window_chrome(unsigned decor);

/* Lock or unlock interactive window resizing. Locking pins the OS
   window to its current pixel size (platforms may also hide the
   sizing frame and maximize button); unlocking restores the minimum
   one-cell grid with no maximum. */
void df_screen_set_window_resizable(bool resizable);
/* Monotonic millisecond clock for D-Flat's tick timers. */
uint64_t df_screen_time_ms(void);

/* Input */
uint16_t df_screen_get_key(void);
bool df_screen_keyhit(void);
/* Drain accumulated mouse-wheel deltas as whole lines scrolled
   (+v = down, +h = right); fractional remainders carry over.
   Platform deltas are scaled by DF_MOUSE_WHEEL_LINES as they arrive. */
void df_screen_get_scroll_delta(int *vlines, int *hlines);
#define DF_MOUSE_WHEEL_LINES 3 /* text lines scrolled per wheel notch */
uint16_t df_screen_get_mouse_buttons(void);
/* Test hook: inject mouse button state and position so
   collect_events produces real mouse events. buttons is the
   platform-style bitmask (bit0=left, bit1=right, bit2=middle). In GUI
   builds real platform events overwrite the injected state. */
void df_screen_test_mouse(uint16_t buttons, uint16_t row, uint16_t col);
/* Test hook: inject wheel deltas (platform units: one notch = 1.0)
   so collect_events produces MOUSE_SCROLL messages. In GUI builds
   real platform events overwrite the injected state. */
void df_screen_test_scroll(float dv, float dh);
/* Test hook: clear pending wheel deltas and fractional remainders. */
void df_screen_test_scroll_reset(void);
/* True while any platform-tracked mouse button is held. Unlike
   df_screen_get_mouse_buttons (which reflects consumed events), this reads
   platform's synchronous button state -- safe to poll while pumping. */
bool df_screen_any_mouse_button_down(void);
uint8_t df_screen_get_mods(void);
void df_screen_get_mouse_position(uint16_t *row, uint16_t *col);
/* Map an ALT_<key> key code (keys.h) to its character equivalent
   ('a'..'z' or '0'..'9' for ALT_0..ALT_9); returns 0 for non-ALT codes */
int df_screen_alt_convert(int key);

/* Screen dimensions */
uint16_t df_screen_get_width(void);
uint16_t df_screen_get_height(void);

/* Change the text grid dimensions (cols x rows). The top-left
   overlapping region of the cell buffer is preserved. */
bool df_screen_set_size(uint16_t cols, uint16_t rows);

/* Set the grid dimensions and resize the OS window so the cells fit
   (values below 80x25 are clamped up). The window-resize event
   reconciles the grid with the size the window manager actually
   grants. */
bool df_screen_set_cell_size(uint16_t cols, uint16_t rows);

/* Integer display zoom. Zoom scales the rendered cell size and resizes
   the OS window to match, keeping the visible cell count constant:
   zoom 2 doubles the pixel framebuffer (window w/h double). */
bool df_screen_set_zoom(int z);
int df_screen_get_zoom(void);

/* Rendering */
void df_screen_render_display(void);

/* Shared render resources for the GL backend */
const uint8_t *df_screen_font_data(void);                                   /* 256 glyphs x 16 rows of 8 bits */
void df_screen_palette_rgb(uint8_t rgb[16][3]);                             /* VGA palette as RGB triplets */
void df_screen_set_palette_color(int idx, uint8_t r, uint8_t g, uint8_t b); /* set one palette entry (0-15) */

/* Color helpers */
#define DF_ATTR(fg, bg) ((bg << 4) | (fg & 0x0F))

/* Color constants (matching D-Flat) */
#define DF_BLACK 0
#define DF_BLUE 1
#define DF_GREEN 2
#define DF_CYAN 3
#define DF_RED 4
#define DF_MAGENTA 5
#define DF_BROWN 6
#define DF_LIGHTGRAY 7
#define DF_DARKGRAY 8
#define DF_LIGHTBLUE 9
#define DF_LIGHTGREEN 10
#define DF_LIGHTCYAN 11
#define DF_LIGHTRED 12
#define DF_LIGHTMAGENTA 13
#define DF_YELLOW 14
#define DF_WHITE 15

/* Screen dimensions */
#define DF_TEXT_WIDTH 80
#define DF_TEXT_HEIGHT 25

#ifdef __cplusplus
}
#endif

#endif // DF_SCREEN_H
