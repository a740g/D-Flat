/* ---------------- config.h -------------- */

#ifndef CONFIG_H
#define CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"
#include "version.h"

/* ----------- configuration parameters ----------- */
typedef struct config {
    char version[sizeof DFLAT_VERSION];
    char mono;                           /* 0=color, 1=mono, 2=reverse mono    */
    bool InsertMode;                     /* Editor insert mode                 */
    int Tabs;                            /* Editor tab stops                   */
    bool WordWrap;                       /* True to word wrap editor           */
    bool ReadOnly;                       /* True to force all editors read-only */
    bool Border;                         /* True for application window border */
    bool Title;                          /* True for application window title  */
    bool Resizable;                      /* True to allow OS window resizing   */
    bool StatusBar;                      /* True for appl'n window status bar  */
    bool Texture;                        /* True for textured appl window      */
    unsigned char clr[CLASSCOUNT][4][2]; /* Colors         */
    int Zoom;                            /* Display zoom (1-16)                */
    int CellsX;                          /* Last grid width in cells (0=unset) */
    int CellsY;                          /* Last grid height in cells           */
} CONFIG;

CONFIG *df_config(void);
unsigned char (*df_color_table(void))[4][2];
unsigned char (*df_mono_table(void))[4][2];
unsigned char (*df_reverse_table(void))[4][2];

bool df_config_load(void);
void df_config_save(void);

/* ---- config.c interface ---- */
void df_config_build_filename(char *path, const char *fn, const char *ext);
bool df_config_load(void);
void df_config_save(void);
void df_config_set_standard(WINDOW wnd);
void df_config_set_reverse(WINDOW wnd);

#ifdef __cplusplus
}
#endif

#endif
