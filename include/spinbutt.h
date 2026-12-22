/* ---------------- spinbutt.h ---------------- */
/* Interface for src/spinbutt.c — declarations match its definitions. */
#ifndef SPINBUTT_H
#define SPINBUTT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_spinbutton_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);


#ifdef __cplusplus
}
#endif

#endif /* SPINBUTT_H */
