/* ---------------- listbox.h ---------------- */
/* Interface for src/listbox.c — declarations match its definitions. */
#ifndef LISTBOX_H
#define LISTBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_listbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
bool df_listbox_item_selected(WINDOW wnd, int sel);


#ifdef __cplusplus
}
#endif

#endif /* LISTBOX_H */
