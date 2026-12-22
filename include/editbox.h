/* ---------------- editbox.h ---------------- */
/* Interface for src/editbox.c — declarations match its definitions. */
#ifndef EDITBOX_H
#define EDITBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_editbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_editbox_upcase_marked(WINDOW wnd);
void df_editbox_downcase_marked(WINDOW wnd);
void df_editbox_stats_for_marked(WINDOW wnd, unsigned *bytes, unsigned *words, unsigned *lines);

DF_EditBoxState *df_editbox_state(void);


#ifdef __cplusplus
}
#endif

#endif /* EDITBOX_H */
