/* ---------------- mouse.h ---------------- */
/* Interface for src/mouse.c — declarations match its definitions. */
#ifndef MOUSE_H
#define MOUSE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_mouse_reset(void);
bool df_mouse_installed(void);
int df_mouse_buttons(void);
void df_mouse_get_position(int *x, int *y);
void df_mouse_set_position(int x, int y);
void df_mouse_show_cursor(void);
void df_mouse_hide_cursor(void);
int df_mouse_button_releases(void);
void df_mouse_wait(void);
void df_mouse_set_travel(int minx, int maxx, int miny, int maxy);

static inline bool df_mouse_left_button(void) {
    return (df_mouse_buttons() & 1) != 0;
}

static inline bool df_mouse_right_button(void) {
    return (df_mouse_buttons() & 2) != 0;
}


#ifdef __cplusplus
}
#endif

#endif /* MOUSE_H */
