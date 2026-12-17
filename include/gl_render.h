#ifndef GL_RENDER_H
#define GL_RENDER_H

#include <stdbool.h>
#include "vga_emu.h"

struct RGFW_window;

/* Initialize the OpenGL renderer on an already-created RGFW window.
   Returns true when the GL backend is usable; false means the caller
   must keep the software rasterizer. Safe to call once per window. */
bool gl_render_init(struct RGFW_window *win);

/* Upload the cell grid and draw one frame. */
void gl_render_frame(const VGA_Renderer *r);

/* Release GL objects (context itself is owned by RGFW). */
void gl_render_shutdown(void);

bool gl_render_active(void);

/* Push a single palette entry (idx 0-15) into palTex; no-op when the
   GL backend is not active. */
void gl_palette_update(int idx, uint8_t r, uint8_t g, uint8_t b);

#endif
