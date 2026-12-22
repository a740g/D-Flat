/* ---------------- menubar.h ---------------- */
/* Interface for src/menubar.c — declarations match its definitions. */
#ifndef MENUBAR_H
#define MENUBAR_H

#include "df_types.h"

    int df_menubar_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
    WINDOW df_menu_get_doc_focus(void);

#endif /* MENUBAR_H */
