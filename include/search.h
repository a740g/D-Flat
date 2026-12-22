/* ---------------- search.h ---------------- */
/* Interface for src/search.c — declarations match its definitions. */
#ifndef SEARCH_H
#define SEARCH_H

#include "df_types.h"

    void df_search_replace(WINDOW wnd);
    void df_search_text(WINDOW wnd);
    void df_search_next(WINDOW wnd);

#endif /* SEARCH_H */
