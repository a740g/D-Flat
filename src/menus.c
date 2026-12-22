/* -------------- menus.c ------------- */
/* Library-provided menus. The application menu bar (MainMenu)
   is defined by each application - see examples/memopad/menus.c
   and examples/edit/edit.c. Only the generic SystemMenu lives
   here; sysmenu.c builds it for every NORMAL window. */

#include "dflat.h"

/* ------------- the System Menu --------------------- */
static DEFMENU(SystemMenu)
    POPDOWN("System Menu", NULL, NULL)
        SELECTION("~Restore",  ID_SYSRESTORE,  0,         0 )
        SELECTION("~Move",     ID_SYSMOVE,     0,         0 )
        SELECTION("~Size",     ID_SYSSIZE,     0,         0 )
        SELECTION("Mi~nimize", ID_SYSMINIMIZE, 0,         0 )
        SELECTION("Ma~ximize", ID_SYSMAXIMIZE, 0,         0 )
        SEPARATOR
        SELECTION("~Close",    ID_SYSCLOSE,    CTRL_F4,   0 )
    ENDPOPDOWN
ENDMENU

MBAR *df_system_menu(void)
{
    return &SystemMenu;
}
