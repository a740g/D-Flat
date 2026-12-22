/* ---------------- lists.h ---------------- */
/* Interface for src/lists.c — declarations match its definitions. */
#ifndef LISTS_H
#define LISTS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_list_set_next_focus(void);
void df_list_set_prev_focus(void);
void df_list_refocus(WINDOW wnd);
void df_list_remove_window(WINDOW wnd);
void df_list_append_window(WINDOW wnd);
void df_list_skip_app_controls(void);


#ifdef __cplusplus
}
#endif

#endif /* LISTS_H */
