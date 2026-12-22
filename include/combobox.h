/* ---------------- combobox.h ---------------- */
/* Interface for src/combobox.c — declarations match its definitions. */
#ifndef COMBOBOX_H
#define COMBOBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_combobox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_combobox_put_list_text(WINDOW wnd, int cmd, char *text);


#ifdef __cplusplus
}
#endif

#endif /* COMBOBOX_H */
