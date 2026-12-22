/* ---------------- msgbox.h ---------------- */
/* Interface for src/msgbox.c — declarations match its definitions. */
#ifndef MSGBOX_H
#define MSGBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_msgbox_yesno_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
int df_msgbox_error_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
bool df_msgbox_input(WINDOW wnd, char *ttl, char *msg, char *text, int len, int wd);
bool df_msgbox_generic(WINDOW wnd, char *ttl, char *msg, int buttonct, int (*wndproc)(struct window *, enum messages, PARAM, PARAM), char *b1, char *b2, int c1,
                       int c2, int isModal);
WINDOW df_msgbox_momentary(char *msg);
int df_msgbox_height(char *msg);
int df_msgbox_width(char *msg);
bool df_msgbox_test_error(char *msg);
bool df_msgbox_error(char *msg);
bool df_msgbox_show(char *ttl, char *msg);
bool df_msgbox_yes_no(char *msg);
bool df_msgbox_cancel(WINDOW wnd, char *msg);


#ifdef __cplusplus
}
#endif

#endif /* MSGBOX_H */
