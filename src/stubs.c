/* Stub functions for disabled components */
#include "dflat.h"

char DFlatApplication[] = "D-Flat";

void LoadHelpFile(char *appname) {
    (void)appname;
}

BOOL DisplayHelp(WINDOW wnd, char *topic) {
    (void)wnd;
    (void)topic;
    return FALSE;
}

void UnLoadHelpFile(void) {
}

void PrepWindowMenu(void *w, struct Menu *mnu) {
    (void)w;
    (void)mnu;
}

char *ClassNames[] = {
    "APPLICATION",
    "DIALOG",
    "EDITBOX",
    "LISTBOX",
    "TEXTBOX",
    "BUTTON",
    "CHECKBOX",
    "RADIO",
    "COMBOBOX",
    "Unknown"
};

int HelpBoxProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    (void)wnd;
    (void)msg;
    (void)p1;
    (void)p2;
    return 0;
}
