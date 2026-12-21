/* ---------------- config.h -------------- */

#ifndef CONFIG_H
#define CONFIG_H

enum colortypes {
	STD_COLOR,
	SELECT_COLOR,
	FRAME_COLOR,
	HILITE_COLOR
};

enum grounds { FG, BG };

/* ----------- configuration parameters ----------- */
typedef struct config {
    char version[sizeof VERSION];
    char mono;         /* 0=color, 1=mono, 2=reverse mono    */
    BOOL InsertMode;   /* Editor insert mode                 */
    int Tabs;          /* Editor tab stops                   */
    BOOL WordWrap;     /* True to word wrap editor           */
    BOOL ReadOnly;     /* True to force all editors read-only */
    BOOL Border;       /* True for application window border */
    BOOL Title;        /* True for application window title  */
    BOOL Resizable;    /* True to allow OS window resizing   */
	BOOL StatusBar;    /* True for appl'n window status bar  */
    BOOL Texture;      /* True for textured appl window      */
    unsigned char clr[CLASSCOUNT] [4] [2]; /* Colors         */
    int Zoom;          /* Display zoom (1-16)                */
    int CellsX;        /* Last grid width in cells (0=unset) */
    int CellsY;        /* Last grid height in cells           */
} CONFIG;

extern CONFIG cfg;
extern unsigned char color[CLASSCOUNT] [4] [2];
extern unsigned char bw[CLASSCOUNT] [4] [2];
extern unsigned char reverse[CLASSCOUNT] [4] [2];

BOOL LoadConfig(void);
void SaveConfig(void);
FILE *OpenConfig(char *);

#endif
