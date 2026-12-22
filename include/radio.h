/* ---------------- radio.h ---------------- */
/* Interface for src/radio.c — declarations match its definitions. */
#ifndef RADIO_H
#define RADIO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_radiobutton_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_radio_set(DBOX *db, CTLWINDOW *ct);
void df_radio_push(DBOX *db, int cmd);
bool df_radio_setting(DBOX *db, int cmd);


#ifdef __cplusplus
}
#endif

#endif /* RADIO_H */
