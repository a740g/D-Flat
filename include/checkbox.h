/* ---------------- checkbox.h ---------------- */
/* Interface for src/checkbox.c — declarations match its definitions. */
#ifndef CHECKBOX_H
#define CHECKBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_checkbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
bool df_checkbox_setting(DBOX *db, int cmd);


#ifdef __cplusplus
}
#endif

#endif /* CHECKBOX_H */
