/* ---------------- log.h ---------------- */
/* Interface for src/log.c — declarations match its definitions. */
#ifndef LOG_H
#define LOG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_log_messages(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_log_open(WINDOW wnd);


#ifdef __cplusplus
}
#endif

#endif /* LOG_H */
