/* ---------------- normal.h ---------------- */
/* Interface for src/normal.c — declarations match its definitions. */
#ifndef NORMAL_H
#define NORMAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_window_invalidate_video_saves(RECT rc, WINDOW skip);
int df_normal_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
bool df_window_is_derived_from(WINDOW wnd, CLASS Class);
bool df_window_is_visible(WINDOW wnd);
bool df_window_is_ancestor(WINDOW wnd, WINDOW awnd);


#ifdef __cplusplus
}
#endif

#endif /* NORMAL_H */
