/* ---------------- box.h ---------------- */
/* Interface for src/box.c — declarations match its definitions. */
#ifndef BOX_H
#define BOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_box_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);


#ifdef __cplusplus
}
#endif

#endif /* BOX_H */
