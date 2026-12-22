/* ---------------- button.h ---------------- */
/* Interface for src/button.c — declarations match its definitions. */
#ifndef BUTTON_H
#define BUTTON_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_button_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);


#ifdef __cplusplus
}
#endif

#endif /* BUTTON_H */
