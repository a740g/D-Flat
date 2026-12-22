/* ----------------- dialbox.h ---------------- */

#ifndef DIALOG_H
#define DIALOG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

#include <stdio.h>

#define OFF false
#define ON true

/* (dialog types live in df_types.h — needed by struct window) */

/* -------- macros for dialog box resource compile -------- */
#define DIALOGBOX(db) DBOX db = {(char *)#db,
#define DB_TITLE(ttl, x, y, h, w) {(char *)(ttl), x, y, h, w}, (CTLWINDOW[]) {
#define CONTROL(ty, tx, x, y, h, w, c)                                                                                                                         \
    {{(char *)NULL, x, y, h, w},                                                                                                                               \
     ty,                                                                                                                                                       \
     (ty == EDITBOX || ty == COMBOBOX || ty == VALUEBOX ? (char *)NULL : (char *)(tx)),                                                                        \
     c,                                                                                                                                                        \
     (char *)#c,                                                                                                                                               \
     (ty == BUTTON ? ON : OFF),                                                                                                                                \
     OFF,                                                                                                                                                      \
     (void *)NULL},

#define ENDDB                                                                                                                                                  \
    {                                                                                                                                                          \
        {(char *)NULL, 0, 0, 0, 0}, (CLASS)0, (char *)NULL, 0, (char *)NULL, false, false, (void *)NULL                                                        \
    }                                                                                                                                                          \
    }                                                                                                                                                          \
    }                                                                                                                                                          \
    ;

#define Cancel " Cancel "
#define Ok "   OK   "
#define Yes "  Yes   "
#define No "   No   "

/* ---- dialbox.c interface ---- */
void df_dial_clear(void);
int df_dialog_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
bool df_dial_dialog(WINDOW wnd, DBOX *db, bool Modal, int (*wndproc)(struct window *, enum messages, PARAM, PARAM));
WINDOW df_dial_control_window(const DBOX *db, int cmd);
void df_dial_control_setting(DBOX *db, int cmd, int Class, int setting);
bool df_dial_is_control_on(DBOX *db, int cmd, int Class);
void df_dial_set_text(DBOX *db, int cmd, char *text, CLASS Class);
void df_dial_put_text(WINDOW wnd, int cmd, char *text);
void df_dial_get_text(WINDOW wnd, int cmd, char *text, int len);
void df_dial_get_list_text(WINDOW wnd, char *text, int cmd);
void df_dial_put_range(WINDOW wnd, int cmd, const VALUERANGE *range);
bool df_dial_get_range(WINDOW wnd, int cmd, VALUERANGE *range);
bool df_dial_put_value(WINDOW wnd, int cmd, double value);
bool df_dial_get_value(WINDOW wnd, int cmd, double *out);
bool df_dial_check_value(WINDOW wnd, int cmd);
void df_dial_set_focus_cursor(WINDOW wnd);
char *df_dial_get_text_string(DBOX *, int, CLASS);
CTLWINDOW *df_dial_find_command(DBOX *, int, int);
CTLWINDOW *df_dial_window_control(DBOX *, WINDOW);

DF_DialState *df_dial_state(void);

/* ---- dialog convenience accessors ---- */
static inline CTLWINDOW *df_dial_control(WINDOW wnd) {
    return wnd->ct;
}

static inline char *df_dial_editbox_text(DBOX *db, int cmd) {
    return df_dial_get_text_string(db, cmd, EDITBOX);
}

static inline void df_dial_set_check_box(DBOX *db, int cmd) {
    df_dial_control_setting(db, cmd, CHECKBOX, ON);
}

static inline void df_dial_clear_check_box(DBOX *db, int cmd) {
    df_dial_control_setting(db, cmd, CHECKBOX, OFF);
}

static inline void df_dial_enable_button(DBOX *db, int cmd) {
    df_dial_control_setting(db, cmd, BUTTON, ON);
}

static inline void df_dial_disable_button(DBOX *db, int cmd) {
    df_dial_control_setting(db, cmd, BUTTON, OFF);
}

DBOX *df_search_dialog(void);
DBOX *df_replace_dialog(void);
DBOX *df_msg_dialog(void);
DBOX *df_input_dialog(void);
DBOX *df_slider_dialog(void);
DBOX *df_display_dialog(void);
DBOX *df_windows_dialog(void);
DBOX *df_log_dialog(void);
DBOX *df_help_dialog(void);


#ifdef __cplusplus
}
#endif

#endif
