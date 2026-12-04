/* vga_emu.c - Pure C VGA Emulation Implementation
 * Adapted from NTUI's C++ VGA emulation to pure C
 */

#include "vga_emu.h"
#include "RGFW.h"
#include <string.h>
#include <stdlib.h>

/* VGA RGB color structure */
typedef struct {
    uint8_t r, g, b;
} VGA_RGB;

/* VGA 8x16 font data (from NTUI vga.cpp) - abbreviated for now */
/* Full font data will be added in a separate step */
/* Temporarily disabled to debug initialization issue */
/*
static const unsigned char vga8x16[16 * 256] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
};
*/

/* VGA RGB color palette (CGA/EGA/VGA standard) */
/* Temporarily disabled to debug initialization issue */
/*
static VGA_RGB vga_palette[16] = {
    {0, 0, 0},       {0, 0, 170},     {0, 170, 0},     {0, 170, 170},
    {170, 0, 0},     {170, 0, 170},   {170, 85, 0},    {170, 170, 170},
    {85, 85, 85},    {85, 85, 255},   {85, 255, 85},   {85, 255, 255},
    {255, 85, 85},   {255, 85, 255},  {255, 255, 85},  {255, 255, 255}
};
*/

/* Helper macros */
#define VGA_GET_FG(attr) ((attr) & 0x0F)
#define VGA_GET_BG(attr) (((attr) >> 4) & 0x07)
#define VGA_GET_BLINK(attr) (((attr) >> 7) & 0x01)

/* Global renderer instance */
VGA_Renderer* g_vga_renderer = NULL;

/* Initialization */
bool vga_init(const char* title) {
    /* Create global renderer instance */
    g_vga_renderer = malloc(sizeof(VGA_Renderer));
    if (!g_vga_renderer) return false;

    /* Initialize RGFW */
    if (RGFW_init("D-Flat", 0) < 0) {
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    /* Initialize VGA state */
    g_vga_renderer->vga_state.width = VGA_TEXT_WIDTH;
    g_vga_renderer->vga_state.height = VGA_TEXT_HEIGHT;
    g_vga_renderer->vga_state.cursor_row = 0;
    g_vga_renderer->vga_state.cursor_col = 0;
    g_vga_renderer->vga_state.cursor_visible = true;
    g_vga_renderer->vga_state.cursor_blink = true;
    g_vga_renderer->vga_state.blink_enabled = true;
    g_vga_renderer->vga_state.current_attr = VGA_ATTR(VGA_LIGHTGRAY, VGA_BLACK);

    /* Allocate text buffer */
    g_vga_renderer->vga_state.buffer = malloc(
        g_vga_renderer->vga_state.width * g_vga_renderer->vga_state.height * sizeof(VGA_Cell)
    );
    if (!g_vga_renderer->vga_state.buffer) {
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    /* Clear buffer */
    memset(g_vga_renderer->vga_state.buffer, 0,
           g_vga_renderer->vga_state.width * g_vga_renderer->vga_state.height * sizeof(VGA_Cell));

    /* Set screen dimensions */
    g_vga_renderer->screen_width = 640;
    g_vga_renderer->screen_height = 400;

    /* Create RGFW window */
    g_vga_renderer->window = RGFW_createWindow(title, 100, 100,
                                              g_vga_renderer->screen_width,
                                              g_vga_renderer->screen_height,
                                              RGFW_windowCenter);
    if (!g_vga_renderer->window) {
        free(g_vga_renderer->vga_state.buffer);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    /* Allocate pixel buffer */
    g_vga_renderer->pixel_buffer = malloc(
        g_vga_renderer->screen_width * g_vga_renderer->screen_height * 3
    );
    if (!g_vga_renderer->pixel_buffer) {
        free(g_vga_renderer->vga_state.buffer);
        RGFW_window_close(g_vga_renderer->window);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    /* Clear pixel buffer */
    memset(g_vga_renderer->pixel_buffer, 0,
           g_vga_renderer->screen_width * g_vga_renderer->screen_height * 3);

    /* Create software surface */
    g_vga_renderer->surface = RGFW_window_createSurface(g_vga_renderer->window,
                                                       g_vga_renderer->pixel_buffer,
                                                       g_vga_renderer->screen_width,
                                                       g_vga_renderer->screen_height,
                                                       RGFW_formatRGB8);
    if (!g_vga_renderer->surface) {
        free(g_vga_renderer->pixel_buffer);
        free(g_vga_renderer->vga_state.buffer);
        RGFW_window_close(g_vga_renderer->window);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    /* Enable events */
    RGFW_window_setEnabledEvents(g_vga_renderer->window,
                                 RGFW_keyEventsFlag |
                                 RGFW_mouseEventsFlag |
                                 RGFW_windowResizedFlag);

    /* Initialize other state */
    g_vga_renderer->blink_counter = 0;
    g_vga_renderer->blink_state = 0;
    g_vga_renderer->should_close = false;
    g_vga_renderer->last_key = 0;
    g_vga_renderer->mouse_buttons = 0;
    g_vga_renderer->mouse_row = 0;
    g_vga_renderer->mouse_col = 0;
    g_vga_renderer->resize_callback = NULL;

    return true;
}

/* Shutdown */
void vga_shutdown(void) {
    if (!g_vga_renderer) return;

    if (g_vga_renderer->surface) {
        RGFW_surface_free(g_vga_renderer->surface);
        g_vga_renderer->surface = NULL;
    }

    if (g_vga_renderer->pixel_buffer) {
        free(g_vga_renderer->pixel_buffer);
        g_vga_renderer->pixel_buffer = NULL;
    }

    if (g_vga_renderer->window) {
        RGFW_window_close(g_vga_renderer->window);
        g_vga_renderer->window = NULL;
    }

    if (g_vga_renderer->vga_state.buffer) {
        free(g_vga_renderer->vga_state.buffer);
        g_vga_renderer->vga_state.buffer = NULL;
    }

    free(g_vga_renderer);
    g_vga_renderer = NULL;
}

/* Clear screen */
void vga_clear_screen(void) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer) return;

    VGA_Cell empty_cell = {' ', g_vga_renderer->vga_state.current_attr};
    for (int i = 0; i < g_vga_renderer->vga_state.width * g_vga_renderer->vga_state.height; i++) {
        g_vga_renderer->vga_state.buffer[i] = empty_cell;
    }
}

/* Clear window */
void vga_clear_window(uint16_t row1, uint16_t col1,
                      uint16_t row2, uint16_t col2) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer) return;

    VGA_Cell empty_cell = {' ', g_vga_renderer->vga_state.current_attr};

    for (uint16_t row = row1; row <= row2 && row < g_vga_renderer->vga_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < g_vga_renderer->vga_state.width; col++) {
            g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col] = empty_cell;
        }
    }
}

/* Write character */
void vga_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer) return;
    if (row >= g_vga_renderer->vga_state.height || col >= g_vga_renderer->vga_state.width) return;

    g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].character = ch;
    g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].attribute = attr;
}

/* Write string */
void vga_write_string(const char* str, uint16_t row, uint16_t col, uint8_t attr) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer || !str) return;

    uint16_t len = strlen(str);
    for (uint16_t i = 0; i < len && col + i < g_vga_renderer->vga_state.width; i++) {
        g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col + i].character = (uint8_t)str[i];
        g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col + i].attribute = attr;
    }
}

/* Read character */
uint16_t vga_read_char(uint16_t row, uint16_t col) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer) return 0;
    if (row >= g_vga_renderer->vga_state.height || col >= g_vga_renderer->vga_state.width) return 0;

    VGA_Cell cell = g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col];
    return cell.character | (cell.attribute << 8);
}

/* Read rectangle */
void vga_read_rect(uint16_t row1, uint16_t col1,
                   uint16_t row2, uint16_t col2,
                   void* buffer) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer || !buffer) return;

    uint16_t* dest = (uint16_t*)buffer;
    for (uint16_t row = row1; row <= row2 && row < g_vga_renderer->vga_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < g_vga_renderer->vga_state.width; col++) {
            VGA_Cell cell = g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col];
            *dest++ = cell.character | (cell.attribute << 8);
        }
    }
}

/* Write rectangle */
void vga_write_rect(uint16_t row1, uint16_t col1,
                    uint16_t row2, uint16_t col2,
                    const void* buffer) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer || !buffer) return;

    const uint16_t* src = (const uint16_t*)buffer;
    for (uint16_t row = row1; row <= row2 && row < g_vga_renderer->vga_state.height; row++) {
        for (uint16_t col = col1; col <= col2 && col < g_vga_renderer->vga_state.width; col++) {
            uint16_t val = *src++;
            g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].character = val & 0xFF;
            g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].attribute = (val >> 8) & 0xFF;
        }
    }
}

/* Set cursor */
void vga_set_cursor(uint16_t row, uint16_t col) {
    if (!g_vga_renderer) return;
    if (row < g_vga_renderer->vga_state.height)
        g_vga_renderer->vga_state.cursor_row = (uint8_t)row;
    if (col < g_vga_renderer->vga_state.width)
        g_vga_renderer->vga_state.cursor_col = (uint8_t)col;
}

/* Set cursor visible */
void vga_set_cursor_visible(bool visible) {
    if (!g_vga_renderer) return;
    g_vga_renderer->vga_state.cursor_visible = visible;
}

/* Get cursor */
void vga_get_cursor(uint16_t* row, uint16_t* col) {
    if (!g_vga_renderer) return;
    if (row) *row = g_vga_renderer->vga_state.cursor_row;
    if (col) *col = g_vga_renderer->vga_state.cursor_col;
}

/* Process events */
void vga_process_events(void) {
    if (!g_vga_renderer || !g_vga_renderer->window) return;

    RGFW_pollEvents();

    /* Reset last key each frame */
    g_vga_renderer->last_key = 0;

    /* Process RGFW events */
    RGFW_event event;
    while (RGFW_window_checkEvent(g_vga_renderer->window, &event) == RGFW_TRUE) {
        /* Handle mouse motion */
        if (event.type == RGFW_mouseMotion) {
            g_vga_renderer->mouse_row = (uint16_t)(event.mouse.y / 16);
            g_vga_renderer->mouse_col = (uint16_t)(event.mouse.x / 8);
        }

        /* Handle mouse button press */
        if (event.type == RGFW_mouseButtonPressed) {
            g_vga_renderer->mouse_buttons = (uint16_t)event.button.value;
        }

        /* Handle mouse button release */
        if (event.type == RGFW_mouseButtonReleased) {
            g_vga_renderer->mouse_buttons = 0;
        }

        /* Handle keyboard key press */
        if (event.type == RGFW_keyPressed) {
            g_vga_renderer->last_key = (uint16_t)event.key.value;
        }

        /* Handle keyboard character input */
        if (event.type == RGFW_keyChar) {
            uint16_t dos_key = (uint16_t)event.keyChar.value;
            if (dos_key >= 32 && dos_key <= 126) {
                g_vga_renderer->last_key = dos_key;
            }
        }

        /* Handle window close */
        if (event.type == RGFW_windowClose) {
            g_vga_renderer->should_close = true;
        }

        /* Handle window resize */
        if (event.type == RGFW_windowResized) {
            /* Reallocate pixel buffer for new size */
            if (g_vga_renderer->pixel_buffer) {
                free(g_vga_renderer->pixel_buffer);
            }
            g_vga_renderer->screen_width = event.update.w;
            g_vga_renderer->screen_height = event.update.h;
            g_vga_renderer->pixel_buffer = (uint8_t*)malloc(
                g_vga_renderer->screen_width * g_vga_renderer->screen_height * 4
            );
            if (g_vga_renderer->pixel_buffer) {
                memset(g_vga_renderer->pixel_buffer, 0,
                    g_vga_renderer->screen_width * g_vga_renderer->screen_height * 4);
            }
        }
    }
}

/* Should close */
bool vga_should_close(void) {
    if (!g_vga_renderer) return true;
    return g_vga_renderer->should_close;
}

/* Get key */
uint16_t vga_get_key(void) {
    if (!g_vga_renderer) return 0;
    return g_vga_renderer->last_key;
}

/* Get mouse buttons */
uint16_t vga_get_mouse_buttons(void) {
    if (!g_vga_renderer) return 0;
    return g_vga_renderer->mouse_buttons;
}

/* Get mouse position */
void vga_get_mouse_position(uint16_t* row, uint16_t* col) {
    if (!g_vga_renderer) return;
    if (row) *row = g_vga_renderer->mouse_row;
    if (col) *col = g_vga_renderer->mouse_col;
}

/* Get width */
uint16_t vga_get_width(void) {
    if (!g_vga_renderer) return 0;
    return g_vga_renderer->vga_state.width;
}

/* Get height */
uint16_t vga_get_height(void) {
    if (!g_vga_renderer) return 0;
    return g_vga_renderer->vga_state.height;
}
