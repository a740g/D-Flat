/* ---------------- window.h ---------------- */
/* Interface for src/window.c — declarations match its definitions. */
#ifndef WINDOW_H
#define WINDOW_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

WINDOW df_window_create(CLASS Class, /* class of this window */ const char *ttl, /* title or NULL */ int left, int top, /* upper left coordinates */ int height,
                        int width, /* dimensions */ void *extension, /* pointer to additional data */ WINDOW parent,
                        /* parent of this window */ int (*wndproc)(struct window *, enum messages, PARAM, PARAM), int attrib);
void df_window_add_title(WINDOW wnd, const char *ttl);
void df_window_write_line(WINDOW wnd, char *str, int x, int y, bool pad);
RECT df_window_adjust_rectangle(WINDOW wnd, RECT rc);
void df_window_display_title(WINDOW wnd, RECT *rcc);
void df_window_paint_shadow(WINDOW wnd);
void df_window_repaint_border(WINDOW wnd, RECT *rcc);
void df_window_clear(WINDOW wnd, RECT *rcc, int clrchar);
int df_window_line_length(char *ln);
void df_window_init_colors(WINDOW wnd);
void df_window_put_char(WINDOW wnd, int c, int x, int y);
void df_window_put_line(WINDOW wnd, void *s, int x, int y);

DF_WindowState *df_window_state(void);


#ifdef __cplusplus
}
#endif

#endif /* WINDOW_H */
