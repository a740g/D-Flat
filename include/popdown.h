/* ---------------- popdown.h ---------------- */
/* Interface for src/popdown.c — declarations match its definitions. */
#ifndef POPDOWN_H
#define POPDOWN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_popdown_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
int df_menu_height(struct PopDown *pd);
int df_menu_width(struct PopDown *pd);
int df_menu_copy_command(char *dest, char *src, int skipcolor, int bg);


#ifdef __cplusplus
}
#endif

#endif /* POPDOWN_H */
