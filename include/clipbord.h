/* ---------------- clipbord.h ---------------- */
/* Interface for src/clipbord.c — declarations match its definitions. */
#ifndef CLIPBORD_H
#define CLIPBORD_H

#include "df_types.h"

    bool df_clipboard_has_text(void);
    void df_clipboard_copy(WINDOW wnd);
    void df_clipboard_copy_text(const char *text);
    bool df_clipboard_paste(WINDOW wnd);
    bool df_clipboard_paste_text(WINDOW wnd, char *SaveTo, unsigned len);

#endif /* CLIPBORD_H */
