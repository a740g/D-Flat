/* ---------------- pictbox.h ---------------- */
/* Interface for src/pictbox.c — declarations match its definitions. */
#ifndef PICTBOX_H
#define PICTBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_picturebox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_pictbox_draw_vector(WINDOW wnd, int x, int y, int len, int hv);
void df_pictbox_draw_box(WINDOW wnd, int x, int y, int ht, int wd);

/* ---- types of vectors that can be in a picture box ------- */
enum VectTypes { VECTOR, SOLIDBAR, HEAVYBAR, CROSSBAR, LIGHTBAR };

void df_pictbox_draw_bar(WINDOW wnd, enum VectTypes vt, int x, int y, int len, int hv);


#ifdef __cplusplus
}
#endif

#endif /* PICTBOX_H */
