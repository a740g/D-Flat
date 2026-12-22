/* ---------------- search.h ---------------- */
/* Interface for src/search.c — declarations match its definitions. */
#ifndef SEARCH_H
#define SEARCH_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_search_replace(WINDOW wnd);
void df_search_text(WINDOW wnd);
void df_search_next(WINDOW wnd);


#ifdef __cplusplus
}
#endif

#endif /* SEARCH_H */
