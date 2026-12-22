/* ---------------- textbox.h ---------------- */
/* Interface for src/textbox.c — declarations match its definitions. */
#ifndef TEXTBOX_H
#define TEXTBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

int df_textbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_textbox_write_line(WINDOW wnd, RECT *rcc, int y, bool reverse);
void df_textbox_mark_block(WINDOW wnd, int BegLine, int BegCol, int EndLine, int EndCol);
void df_textbox_build_pointers(WINDOW wnd);
int df_textbox_line_number(WINDOW wnd, char *lp);

DF_TextBoxState *df_textbox_state(void);


#ifdef __cplusplus
}
#endif

#endif /* TEXTBOX_H */
