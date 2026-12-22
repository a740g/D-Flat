/* ---------------- text.h ---------------- */
/* Interface for src/text.c — declarations match its definitions. */
#ifndef TEXT_H
#define TEXT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_text_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);


#ifdef __cplusplus
}
#endif

#endif /* TEXT_H */
