/* ---------------- statbar.h ---------------- */
/* Interface for src/statbar.c — declarations match its definitions. */
#ifndef STATBAR_H
#define STATBAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_statusbar_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);


#ifdef __cplusplus
}
#endif

#endif /* STATBAR_H */
