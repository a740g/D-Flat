/* --------- helpbox.h ----------- */

#ifndef HELPBOX_H
#define HELPBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

/* --------- linked list of help text collections -------- */
struct helps {
    char *hname;
    char *comment;
    long hptr;
    int bit;
    int hheight;
    int hwidth;
    int nexthlp;
    int prevhlp;
    void *hwnd;
    char *PrevName;
    char *NextName;
    struct helps *NextHelp;
};

/* ---- helpbox.c interface ---- */
int df_helpbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
int df_help_text_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_help_load(char *fname);
void df_help_unload(void);
bool df_help_display(WINDOW wnd, char *Help);
char *df_help_comment(char *Help);

char **df_class_names(void);


#ifdef __cplusplus
}
#endif

#endif
