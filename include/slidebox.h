/* ---------------- slidebox.h ---------------- */
/* Interface for src/slidebox.c — declarations match its definitions. */
#ifndef SLIDEBOX_H
#define SLIDEBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

WINDOW df_slidebox_open(int len, char *ttl, char *msg);


#ifdef __cplusplus
}
#endif

#endif /* SLIDEBOX_H */
