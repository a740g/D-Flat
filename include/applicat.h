/* ---------------- applicat.h ---------------- */
/* Interface for src/applicat.c — declarations match its definitions. */
#ifndef APPLICAT_H
#define APPLICAT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

DF_AppState *df_app_state(void);
int df_application_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_app_prep_window_menu(void *w, struct Menu *mnu);
int df_app_classify_args(int argc, char *argv[], char **fileargs, char **optargs);
void PrepFileMenu(void *w, struct Menu *mnu);
void PrepEditMenu(void *w, struct Menu *mnu);
void PrepSearchMenu(void *w, struct Menu *mnu);


#ifdef __cplusplus
}
#endif

#endif /* APPLICAT_H */
