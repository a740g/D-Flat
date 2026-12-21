/* vga_emu.h - Pure C VGA Emulation Layer
 * Adapted from NTUI's C++ VGA emulation to pure C
 */

#ifndef VGA_EMU_H
#define VGA_EMU_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* VGA cell structure */
typedef struct {
    uint8_t character;
    uint8_t attribute;
} VGA_Cell;

/* VGA text mode state */
typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t cursor_row;
    uint16_t cursor_col;
    bool cursor_visible;
    bool cursor_blink;
    bool blink_enabled;
    /* cursor shape as a rect in font pixels: x in 0..8, y in 0..16 */
    uint8_t cursor_x0;
    uint8_t cursor_x1;
    uint8_t cursor_y0;
    uint8_t cursor_y1;
    uint8_t current_attr;
    VGA_Cell* buffer;
} VGA_TextMode;

/* VGA renderer state */
typedef struct {
    void* window;           /* RGFW_window* */
    void* surface;         /* RGFW_surface* */
    uint8_t* pixel_buffer; /* RGB pixel buffer */
    uint16_t screen_width;
    uint16_t screen_height;
    int blink_counter;
    int blink_state;
    bool should_close;
    int render_scale;   /* device px per font pixel (includes zoom) */
    int render_ox;      /* letterbox offset X */
    int render_oy;      /* letterbox offset Y */
    int zoom;           /* integer display zoom: cell pitch is 8*zoom x 16*zoom px */
    bool frame_dirty;   /* cell grid / palette / cursor changed since last render */
    VGA_TextMode vga_state;
    uint16_t last_key; /* unused: keys go through the pending queue */
    uint16_t mouse_buttons;
    uint16_t mouse_row;
    uint16_t mouse_col;
    void (*resize_callback)(uint16_t, uint16_t);
    bool (*close_callback)(void);
} VGA_Renderer;

/* Global renderer instance */
extern VGA_Renderer* g_vga_renderer;

/* Initialization and shutdown */
bool vga_init(const char* title);
void vga_shutdown(void);

/* Screen operations */
void vga_clear_screen(void);
void vga_clear_window(uint16_t row1, uint16_t col1,
                      uint16_t row2, uint16_t col2);

/* Character operations */
void vga_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr);
void vga_write_string(const char* str, uint16_t row, uint16_t col, uint8_t attr);
uint16_t vga_read_char(uint16_t row, uint16_t col);

/* Block operations (for getvideo/storevideo) */
void vga_read_rect(uint16_t row1, uint16_t col1,
                   uint16_t row2, uint16_t col2,
                   void* buffer);
void vga_write_rect(uint16_t row1, uint16_t col1,
                    uint16_t row2, uint16_t col2,
                    const void* buffer);

/* Cursor operations */
void vga_set_cursor(uint16_t row, uint16_t col);
void vga_set_cursor_visible(bool visible);
void vga_get_cursor(uint16_t* row, uint16_t* col);
/* Cursor shapes (rect in font pixels inside the cell) */
#define VGA_CURSOR_BLOCK 0   /* full 8x16 cell - overwrite mode  */
#define VGA_CURSOR_LINE  1   /* bottom scan-line band - insert   */
void vga_set_cursor_shape(int shape);
/* Current blink phase (updated once per vga_render_display) */
bool vga_cursor_blink_on(void);

/* Event processing */
void vga_process_events(void);
/* Pump RGFW events once, then sleep up to wait_ms milliseconds */
void vga_pump_events(int wait_ms);
/* Block up to timeout_ms waiting for OS input (no-op headless).
   Used by dispatch_message to sleep while the queues are empty;
   timeout bounds the wait to the nearest software deadline. */
void vga_idle_wait(int timeout_ms);
bool vga_should_close(void);
/* Register a callback invoked when the OS window close is requested
   (titlebar X, Alt+F4, taskbar close). The callback should route the
   request into the D-Flat message system (e.g. CLOSE_WINDOW) so app
   shutdown logic such as save prompts still runs. It returns TRUE if
   it took responsibility for the close; otherwise should_close is
   still set as a fallback. */
void vga_set_close_callback(bool (*callback)(void));
void vga_set_resize_callback(void (*callback)(uint16_t, uint16_t));
/* Set the native OS window title (RGFW_window_setName). */
void vga_set_window_title(const char* title);

/* Native OS window chrome (decorations). Bit values mirror the RGFW
   chrome mask; pass the full desired mask to vga_set_window_chrome. */
#define VGA_DECOR_FRAME     0x01   /* sizing border / thick frame    */
#define VGA_DECOR_TITLE     0x02   /* title bar                      */
#define VGA_DECOR_MINIMIZE  0x04   /* minimize button                */
#define VGA_DECOR_MAXIMIZE  0x08   /* maximize button                */
#define VGA_DECOR_CLOSE     0x10   /* close button (system menu / X) */
#define VGA_DECOR_TASKBAR   0x20   /* taskbar button                 */
#define VGA_DECOR_ALL       0x3F

/* Apply the full native window chrome mask (VGA_DECOR_* bits).
   No-op in headless builds or before vga_init. */
void vga_set_window_chrome(unsigned decor);

/* Lock or unlock interactive window resizing. Locking pins the OS
   window to its current pixel size (platforms may also hide the
   sizing frame and maximize button); unlocking restores the minimum
   one-cell grid with no maximum. */
void vga_set_window_resizable(bool resizable);
/* Monotonic millisecond clock for D-Flat's tick timers. */
uint64_t vga_time_ms(void);

/* Input */
uint16_t vga_get_key(void);
bool vga_keyhit(void);
uint16_t vga_get_mouse_buttons(void);
/* Test hook: inject mouse button state and position so
   collect_events produces real mouse events. buttons is the
   RGFW-style bitmask (bit0=left, bit1=right, bit2=middle). In GUI
   builds real RGFW events overwrite the injected state. */
void vga_test_mouse(uint16_t buttons, uint16_t row, uint16_t col);
/* True while any RGFW-tracked mouse button is held. Unlike
   vga_get_mouse_buttons (which reflects consumed events), this reads
   RGFW's synchronous button state -- safe to poll while pumping. */
bool vga_any_mouse_button_down(void);
uint8_t vga_get_mods(void);
void vga_get_mouse_position(uint16_t* row, uint16_t* col);

/* Screen dimensions */
uint16_t vga_get_width(void);
uint16_t vga_get_height(void);

/* Change the text grid dimensions (cols x rows). The top-left
   overlapping region of the cell buffer is preserved. */
bool vga_set_size(uint16_t cols, uint16_t rows);

/* Set the grid dimensions and resize the OS window so the cells fit
   (values below 80x25 are clamped up). The window-resize event
   reconciles the grid with the size the window manager actually
   grants. */
bool vga_set_cell_size(uint16_t cols, uint16_t rows);

/* Integer display zoom. Zoom scales the rendered cell size and resizes
   the OS window to match, keeping the visible cell count constant:
   zoom 2 doubles the pixel framebuffer (window w/h double). */
bool vga_set_zoom(int z);
int vga_get_zoom(void);

/* Rendering */
void vga_render_display(void);

/* Shared render resources for the GL backend (gl_render.c) */
const uint8_t *vga_font_data(void);       /* 256 glyphs x 16 rows of 8 bits */
void vga_palette_rgb(uint8_t rgb[16][3]); /* VGA palette as RGB triplets */
void vga_set_palette_color(int idx, uint8_t r, uint8_t g, uint8_t b); /* set one palette entry (0-15) */

/* Color helpers */
#define VGA_ATTR(fg, bg) ((bg << 4) | (fg & 0x0F))

/* Color constants (matching D-Flat) */
#define VGA_BLACK     0
#define VGA_BLUE      1
#define VGA_GREEN     2
#define VGA_CYAN      3
#define VGA_RED       4
#define VGA_MAGENTA   5
#define VGA_BROWN     6
#define VGA_LIGHTGRAY 7
#define VGA_DARKGRAY  8
#define VGA_LIGHTBLUE 9
#define VGA_LIGHTGREEN 10
#define VGA_LIGHTCYAN  11
#define VGA_LIGHTRED   12
#define VGA_LIGHTMAGENTA 13
#define VGA_YELLOW     14
#define VGA_WHITE      15

/* Screen dimensions */
#define VGA_TEXT_WIDTH  80
#define VGA_TEXT_HEIGHT 25

#ifdef __cplusplus
}
#endif

#endif // VGA_EMU_H
