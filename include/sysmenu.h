/* ---------------- sysmenu.h ---------------- */
/* Interface for src/sysmenu.c — declarations match its definitions. */
#ifndef SYSMENU_H
#define SYSMENU_H

#include "df_types.h"

    int df_menu_system_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
    void df_menu_build_system(WINDOW wnd);

#endif /* SYSMENU_H */
