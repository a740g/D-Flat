/* ---------------- df_types.h ----------------
 * Core D-Flat types: WINDOW/PARAM/MESSAGE/CLASS, shared constants,
 * globals and the accessor functions every module needs.
 * Module interfaces live in <module>.h; dflat.h is the umbrella. */
#ifndef DF_TYPES_H
#define DF_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

/* WindowColors[slot][ground] indices */
enum colortypes { STD_COLOR, SELECT_COLOR, FRAME_COLOR, HILITE_COLOR };

enum grounds { FG, BG };

static inline int df_min(int a, int b) {
    return a < b ? a : b;
}

static inline int df_max(int a, int b) {
    return a > b ? a : b;
}

static inline void df_swap(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

#include "df_screen.h"
#include "rect.h"

/* ----------- timer helpers (message.c) ----------- */
static inline bool df_timer_timed_out(int t) {
    return t == 0;
}

static inline void df_timer_set(volatile int *t, int secs) {
    *t = secs * 182 / 10 + 1;
}

static inline void df_timer_disable(volatile int *t) {
    *t = -1;
}

static inline bool df_timer_running(int t) {
    return t > 0;
}

static inline void df_timer_countdown(volatile int *t) {
    --*t;
}

static inline bool df_timer_disabled(int t) {
    return t == -1;
}

/* Path buffer sizes */
#define MAXPATH 4096
#define MAXDRIVE 3
#define MAXDIR 4096
#define MAXFILE 4096
#define MAXEXT 256

/* ============= Color Macros ============ */
#define BLACK 0
#define BLUE 1
#define GREEN 2
#define CYAN 3
#define RED 4
#define MAGENTA 5
#define BROWN 6
#define LIGHTGRAY 7
#define DARKGRAY 8
#define LIGHTBLUE 9
#define LIGHTGREEN 10
#define LIGHTCYAN 11
#define LIGHTRED 12
#define LIGHTMAGENTA 13
#define YELLOW 14
#define WHITE 15

typedef enum messages {

#undef DFlatMsg
#define DFlatMsg(m) m,
#include "dflatmsg.h"
    MESSAGECOUNT
} MESSAGE;

typedef enum window_class {

#define ClassDef(c, b, p, a) c,
#include "classes.h"
    CLASSCOUNT
} CLASS;

/* ------ integer type for message parameters -----
   Must be pointer-sized: PARAM carries pointers on LLP64
   platforms (Windows) where long is only 32 bits. */
typedef intptr_t PARAM;

struct window;

/* -------- registered window class (normal.c) -------- */
typedef struct classdefs {
    CLASS base; /* base window class */
    int (*wndproc)(struct window *, enum messages, PARAM, PARAM);
    int attrib;
} CLASSDEFS;

CLASSDEFS *df_class_defs(void);

#include "commands.h"
#include "keys.h"
#include "menu.h"

/* -------- window attribute flags (attrib field) -------- */
#define SHADOW 0x0001
#define MOVEABLE 0x0002
#define SIZEABLE 0x0004
#define HASMENUBAR 0x0008
#define VSCROLLBAR 0x0010
#define HSCROLLBAR 0x0020
#define VISIBLE 0x0040
#define SAVESELF 0x0080
#define HASTITLEBAR 0x0100
#define CONTROLBOX 0x0200
#define MINMAXBOX 0x0400
#define NOCLIP 0x0800
#define READONLY 0x1000
#define MULTILINE 0x2000
#define HASBORDER 0x4000
#define HASSTATUSBAR 0x8000
/* exclude individual min/max capabilities from MINMAXBOX;
   use MINMAXBOX|NOMAXIMIZE for minimize-only windows etc. */
#define NOMAXIMIZE 0x10000
#define NOMINIMIZE 0x20000
/* window keeps a one-column margin outside its side borders
   (Turbo Vision style menu boxes) */
#define INSETFRAME 0x40000

#define DELAYTICKS 1
#define FIRSTDELAY 7
#define DOUBLETICKS 5

#define EDITLEN 1024  /* starting length for multiliner */
#define ENTRYLEN 256  /* starting length for one-liner  */
#define GROWLENGTH 64 /* minimum text-buffer growth chunk  */

enum Condition { ISRESTORED, ISMINIMIZED, ISMAXIMIZED, ISCLOSING };

/* -------- numeric constraints for VALUEBOX controls -------- */
typedef struct valuerange {
    double Min;   /* minimum allowed value          */
    double Max;   /* maximum allowed value          */
    double Step;  /* Up/Dn increment               */
    bool Integer; /* true = whole numbers only     */
} VALUERANGE;

/* -------- dialog box and control window structures (from dialbox.h) -------- */
typedef struct {
    char *title; /* window title         */
    int x, y;    /* relative coordinates */
    int h, w;    /* size                 */
} DIALOGWINDOW;

/* ------ one of these for each control window ------- */
typedef struct {
    DIALOGWINDOW dwnd;
    CLASS Class;   /* LISTBOX, BUTTON, etc */
    char *itext;   /* initialized text     */
    int command;   /* command code         */
    char *help;    /* help mnemonic        */
    bool isetting; /* initially ON or OFF  */
    bool setting;  /* ON or OFF            */
    void *wnd;     /* window handle        */
} CTLWINDOW;

/* --------- one of these for each dialog box ------- */
typedef struct {
    char *HelpName;
    DIALOGWINDOW dwnd;
    CTLWINDOW *ctl; /* sentinel-terminated list    */
} DBOX;

/* -------- macros for dialog box resource compile --------
   The (char*)/(CLASS) casts keep these initializers valid in both
   C and C++ (string literals are const in C++). */

typedef struct window {
    CLASS Class; /* window class                  */
    char *title; /* window title                  */
    int (*wndproc)(struct window *, enum messages, PARAM, PARAM);
    /* ---------------- window dimensions ----------------- */
    RECT rc;         /* window coordinates
                                      (0/0 to 79/24)  */
    int ht, wd;      /* window height and width       */
    RECT RestoredRC; /* restored condition rect       */
    /* ----------------- window colors -------------------- */
    char WindowColors[4][2];
    /* -------------- linked list pointers ---------------- */
    struct window *parent;      /* parent window                 */
    struct window *firstchild;  /* first child this parent  */
    struct window *lastchild;   /* last child this parent   */
    struct window *nextsibling; /* next sibling             */
    struct window *prevsibling; /* previous sibling         */

    struct window *childfocus;   /* child that ha(s/d) focus */
    int attrib;                  /* Window attributes        */
    char *videosave;             /* video save buffer        */
    RECT videosave_rc;           /* screen rect the buffer was
                                    captured from             */
    int videosave_w;             /* df_screen_get_width() when captured */
    int videosave_h;             /* df_screen_get_height() when captured*/
    enum Condition condition;    /* Restored, Maximized,
                                    Minimized, Closing       */
    enum Condition oldcondition; /* previous condition       */
    bool wasCleared;
    int restored_attrib;         /* attributes when restored */
    void *extension;             /* menus, dialogs, documents, etc */
    void *wrapper;               /* used by C++ wrapper class */
    struct window *PrevMouse;    /* previous mouse capture   */
    struct window *PrevKeyboard; /* previous keyboard capture*/
    struct window *PrevClock;    /* previous clock capture   */
    struct window *MenuBarWnd;   /* menu bar                   */
    struct window *StatusBar;    /* status bar                 */
    int isHelping;               /* > 0 when help is being displayed */
    /* ----------------- text box fields ------------------ */
    int wlines;                 /* number of lines of text              */
    int wtop;                   /* text line that is on the top display */
    char *text;                 /* window text                     */
    unsigned int textlen;       /* text length                   */
    int wleft;                  /* left position in window viewport     */
    int textwidth;              /* width of longest line in textbox     */
    int BlkBegLine;             /* beginning line of marked block       */
    int BlkBegCol;              /* beginning column of marked block     */
    int BlkEndLine;             /* ending line of marked block          */
    int BlkEndCol;              /* ending column of marked block        */
    int HScrollBox;             /* position of horizontal scroll box    */
    int VScrollBox;             /* position of vertical scroll box      */
    unsigned int *TextPointers; /* -> list of line offsets	*/
    int TextPointerCap;         /* allocated capacity of TextPointers  */
    /* ----------------- list box fields ------------------ */
    int selection;   /* current selection                    */
    bool AddMode;    /* adding extended selections mode      */
    int AnchorPoint; /* anchor point for extended selections */
    int SelectCount; /* count of selected items              */
    /* ----------------- edit box fields ------------------ */
    int CurrCol;                /* Current column                     */
    int CurrLine;               /* Current line                       */
    int WndRow;                 /* Current window row                 */
    int GoalCol;                /* goal column for consecutive vertical
                                   cursor moves (-1 = none)          */
    bool TextChanged;           /* true if text has changed           */
    bool protect;               /* true to display '*'                */
    char *DeletedText;          /* for undo                 */
    unsigned DeletedLength;     /* Length of deleted field      */
    bool InsertMode;            /* true or false for text insert     */
    bool WordWrapMode;          /* true or false for word wrap       */
    unsigned int MaxTextLength; /* maximum text length      */
    VALUERANGE *valuerange;     /* numeric constraints (VALUEBOX) */
    /* ---------------- dialog box fields ----------------- */
    int ReturnCode;        /* return code from a dialog box */
    bool Modal;            /* True if a modeless dialog box */
    CTLWINDOW *ct;         /* control structure             */
    struct window *dfocus; /* control window that has focus */
    /* -------------- popdownmenu fields ------------------ */
    MENU *mnu;      /* points to menu structure             */
    MBAR *holdmenu; /* previous active menu                 */
    struct window *oldFocus;
    /* -------------- status bar fields ------------------- */
    bool TimePosted; /* True if time has been posted        */
    /* ------------- picture box fields ------------------- */
    int VectorCount;  /* number of vectors in vector list   */
    void *VectorList; /* list of picture box vectors        */
} *WINDOW;

/* ------- window accessors ----------- */
#define ICONHEIGHT 3
#define ICONWIDTH 10

static inline int df_window_height(WINDOW w) {
    return w->ht;
}

static inline int df_window_width(WINDOW w) {
    return w->wd;
}

static inline int df_window_attrib(WINDOW w) {
    return w->attrib;
}

static inline void df_window_add_attrib(WINDOW w, int a) {
    w->attrib |= a;
}

static inline void df_window_clear_attrib(WINDOW w, int a) {
    w->attrib &= ~a;
}

static inline int df_window_test_attrib(WINDOW w, int a) {
    return w->attrib & a;
}

static inline bool df_window_is_hidden(WINDOW w) {
    return !(w->attrib & VISIBLE);
}

static inline void df_window_set_visible(WINDOW w) {
    w->attrib |= VISIBLE;
}

static inline void df_window_clear_visible(WINDOW w) {
    w->attrib &= ~VISIBLE;
}

static inline int df_window_border_adj(WINDOW w) {
    return df_window_test_attrib(w, HASBORDER) ? (df_window_test_attrib(w, INSETFRAME) ? 2 : 1) : 0;
}

static inline int df_window_bottom_border_adj(WINDOW w) {
    return df_window_test_attrib(w, HASSTATUSBAR | HASBORDER) ? 1 : 0;
}

static inline int df_window_top_border_adj(WINDOW w) {
    if (df_window_test_attrib(w, HASTITLEBAR) && df_window_test_attrib(w, HASMENUBAR))
        return 2;
    return df_window_test_attrib(w, HASTITLEBAR | HASMENUBAR | HASBORDER) ? 1 : 0;
}

static inline int df_window_client_width(WINDOW w) {
    return df_window_width(w) - df_window_border_adj(w) * 2;
}

static inline int df_window_client_height(WINDOW w) {
    return df_window_height(w) - df_window_top_border_adj(w) - df_window_bottom_border_adj(w);
}

static inline RECT df_window_rect(WINDOW w) {
    return w->rc;
}

static inline int df_window_top(WINDOW w) {
    return df_rect_top(w->rc);
}

static inline int df_window_bottom(WINDOW w) {
    return df_rect_bottom(w->rc);
}

static inline int df_window_left(WINDOW w) {
    return df_rect_left(w->rc);
}

static inline int df_window_right(WINDOW w) {
    return df_rect_right(w->rc);
}

static inline int df_window_client_top(WINDOW w) {
    return df_window_top(w) + df_window_top_border_adj(w);
}

static inline int df_window_client_bottom(WINDOW w) {
    return df_window_bottom(w) - df_window_bottom_border_adj(w);
}

static inline int df_window_client_left(WINDOW w) {
    return df_window_left(w) + df_window_border_adj(w);
}

static inline int df_window_client_right(WINDOW w) {
    return df_window_right(w) - df_window_border_adj(w);
}

static inline char *df_window_title(WINDOW w) {
    return w->title;
}

static inline WINDOW df_window_parent(WINDOW w) {
    return w->parent;
}

static inline WINDOW df_window_first_child(WINDOW w) {
    return w->firstchild;
}

static inline WINDOW df_window_last_child(WINDOW w) {
    return w->lastchild;
}

static inline WINDOW df_window_next_sibling(WINDOW w) {
    return w->nextsibling;
}

static inline WINDOW df_window_prev_sibling(WINDOW w) {
    return w->prevsibling;
}

static inline WINDOW df_window_child_focus(WINDOW w) {
    return w->childfocus;
}

static inline void df_window_set_first_child(WINDOW w, WINDOW c) {
    w->firstchild = c;
}

static inline void df_window_set_last_child(WINDOW w, WINDOW c) {
    w->lastchild = c;
}

static inline void df_window_set_next_sibling(WINDOW w, WINDOW s) {
    w->nextsibling = s;
}

static inline void df_window_set_prev_sibling(WINDOW w, WINDOW s) {
    w->prevsibling = s;
}

static inline void df_window_set_child_focus(WINDOW w, WINDOW c) {
    w->childfocus = c;
}

static inline CLASS df_window_class(WINDOW w) {
    return w->Class;
}

static inline void df_window_set_class(WINDOW w, CLASS c) {
    w->Class = c;
}

/* ---- window color accessors ---- */
static inline int df_window_std_fg(WINDOW w) {
    return w->WindowColors[STD_COLOR][FG];
}

static inline int df_window_std_bg(WINDOW w) {
    return w->WindowColors[STD_COLOR][BG];
}

static inline int df_window_select_fg(WINDOW w) {
    return w->WindowColors[SELECT_COLOR][FG];
}

static inline int df_window_select_bg(WINDOW w) {
    return w->WindowColors[SELECT_COLOR][BG];
}

static inline int df_window_frame_fg(WINDOW w) {
    return w->WindowColors[FRAME_COLOR][FG];
}

static inline int df_window_frame_bg(WINDOW w) {
    return w->WindowColors[FRAME_COLOR][BG];
}

static inline int df_window_hilite_fg(WINDOW w) {
    return w->WindowColors[HILITE_COLOR][FG];
}

static inline int df_window_hilite_bg(WINDOW w) {
    return w->WindowColors[HILITE_COLOR][BG];
}

static inline void df_window_set_std_fg(WINDOW w, int c) {
    w->WindowColors[STD_COLOR][FG] = c;
}

static inline void df_window_set_std_bg(WINDOW w, int c) {
    w->WindowColors[STD_COLOR][BG] = c;
}

static inline void df_window_set_select_fg(WINDOW w, int c) {
    w->WindowColors[SELECT_COLOR][FG] = c;
}

static inline void df_window_set_select_bg(WINDOW w, int c) {
    w->WindowColors[SELECT_COLOR][BG] = c;
}

static inline void df_window_set_frame_fg(WINDOW w, int c) {
    w->WindowColors[FRAME_COLOR][FG] = c;
}

static inline void df_window_set_frame_bg(WINDOW w, int c) {
    w->WindowColors[FRAME_COLOR][BG] = c;
}

static inline void df_window_set_hilite_fg(WINDOW w, int c) {
    w->WindowColors[HILITE_COLOR][FG] = c;
}

static inline void df_window_set_hilite_bg(WINDOW w, int c) {
    w->WindowColors[HILITE_COLOR][BG] = c;
}

static inline void df_window_set_std_colors(WINDOW w, int fg, int bg) {
    df_window_set_std_fg(w, fg);
    df_window_set_std_bg(w, bg);
}

static inline void df_window_set_select_colors(WINDOW w, int fg, int bg) {
    df_window_set_select_fg(w, fg);
    df_window_set_select_bg(w, bg);
}

static inline void df_window_set_frame_colors(WINDOW w, int fg, int bg) {
    df_window_set_frame_fg(w, fg);
    df_window_set_frame_bg(w, bg);
}

static inline void df_window_set_hilite_colors(WINDOW w, int fg, int bg) {
    df_window_set_hilite_fg(w, fg);
    df_window_set_hilite_bg(w, bg);
}

/* ---- standard window message processing helpers ---- */
static inline bool df_window_hit_control_box(WINDOW wnd, PARAM p1, PARAM p2) {
    return df_window_test_attrib(wnd, CONTROLBOX) && p1 == 2 && p2 == 0;
}

static inline int df_window_base_wndproc(CLASS cls, WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    return (*df_class_defs()[df_class_defs()[cls].base].wndproc)(wnd, msg, p1, p2);
}

static inline int df_window_default_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    return (df_class_defs()[wnd->Class].wndproc == NULL) ? df_window_base_wndproc(wnd->Class, wnd, msg, p1, p2)
                                                         : (*df_class_defs()[wnd->Class].wndproc)(wnd, msg, p1, p2);
}

/* -------- text box accessors ---------- */
static inline char *df_window_text_line(WINDOW wnd, int sel) {
    return wnd->text + *((wnd->TextPointers) + sel);
}

static inline bool df_window_text_block_marked(WINDOW wnd) {
    return wnd->BlkBegLine || wnd->BlkEndLine || wnd->BlkBegCol || wnd->BlkEndCol;
}

static inline void df_window_clear_text_block(WINDOW wnd) {
    wnd->BlkBegLine = wnd->BlkEndLine = wnd->BlkBegCol = wnd->BlkEndCol = 0;
}

static inline char *df_window_text_block_begin(WINDOW wnd) {
    return df_window_text_line(wnd, wnd->BlkBegLine) + wnd->BlkBegCol;
}

static inline char *df_window_text_block_end(WINDOW wnd) {
    return df_window_text_line(wnd, wnd->BlkEndLine) + wnd->BlkEndCol;
}

static inline char *df_window_text(WINDOW w) {
    return w->text;
}

static inline void df_window_set_text(WINDOW w, char *t) {
    w->text = t;
}

static inline int df_window_text_line_count(WINDOW w) {
    return w->wlines;
}

static inline char *df_window_curr_char(WINDOW wnd) {
    return df_window_text_line(wnd, wnd->CurrLine) + wnd->CurrCol;
}

static inline int df_window_curr_col_offset(WINDOW wnd) {
    return wnd->CurrCol - wnd->wleft;
}

static inline bool df_window_is_multiline(WINDOW wnd) {
    return df_window_test_attrib(wnd, MULTILINE) != 0;
}

static inline void df_window_set_protected(WINDOW wnd) {
    wnd->protect = true;
}

struct LinkedList {
    WINDOW FirstWindow;
    WINDOW LastWindow;
};

/* -------- application state (applicat.c) -------- */
typedef struct {
    WINDOW window;            /* main application window         */
    char name[16];            /* application name (help/config)  */
    char **args;              /* command-line arguments          */
    bool save_config_on_exit; /* auto-save grid size + options at close */
} DF_AppState;

/* -------- message-loop capture state (message.c) -------- */
typedef struct {
    WINDOW capture_mouse;    /* window capturing the mouse  */
    WINDOW capture_keyboard; /* window capturing the keyboard */
    bool initializing;       /* startup: defer some handling   */
    bool alt_down;           /* ALT modifier currently held    */
    char time_string[16];    /* status-bar clock text          */
} DF_MsgState;

/* -------- text-box scroll state (textbox.c) -------- */
typedef struct {
    bool vsliding; /* vertical scrollbar dragging    */
    bool hsliding; /* horizontal scrollbar dragging  */
} DF_TextBoxState;

/* -------- dialog-box state (dialbox.c) -------- */
typedef struct {
    WINDOW modal; /* currently modal dialog window   */
} DF_DialState;

/* -------- edit-box state (editbox.c) -------- */
typedef struct {
    int global_readonly; /* editor-wide read-only flag     */
} DF_EditBoxState;

/* -------- shared window-manager state (window.c) -------- */
typedef struct {
    WINDOW focus; /* window holding the input focus  */
    bool moving;  /* user is dragging the window    */
    bool sizing;  /* user is resizing the window    */
} DF_WindowState;

/* -------- current video draw state (video.c) -------- */
typedef struct {
    int foreground; /* current pen (foreground) color */
    int background; /* current brush (background) color */
    int clip_depth; /* nested clip-save depth         */
} DF_VideoState;

/* --------- space between menubar labels --------- */
#define MSPACE 2
/* --------------- border characters ------------- */
#define FOCUS_NW (unsigned char)'\xc9'
#define FOCUS_NE (unsigned char)'\xbb'
#define FOCUS_SE (unsigned char)'\xbc'
#define FOCUS_SW (unsigned char)'\xc8'
#define FOCUS_SIDE (unsigned char)'\xba'
#define FOCUS_LINE (unsigned char)'\xcd'
#define NW (unsigned char)'\xda'
#define NE (unsigned char)'\xbf'
#define SE (unsigned char)'\xd9'
#define SW (unsigned char)'\xc0'
#define SIDE (unsigned char)'\xb3'
#define LINE (unsigned char)'\xc4'
#define LEDGE (unsigned char)'\xc3'
#define REDGE (unsigned char)'\xb4'
#define SIZETOKEN (unsigned char)'\x04'
/* ------------- scroll bar characters ------------ */
#define UPSCROLLBOX (unsigned char)'\x1e'
#define DOWNSCROLLBOX (unsigned char)'\x1f'
#define LEFTSCROLLBOX (unsigned char)'\x11'
#define RIGHTSCROLLBOX (unsigned char)'\x10'
#define SCROLLBARCHAR (unsigned char)176
#define SCROLLBOXCHAR (unsigned char)178
/* ------------------ menu characters --------------------- */
#define CHECKMARK (unsigned char)(df_screen_get_height() == 25 ? 251 : 4)
#define CASCADEPOINTER (unsigned char)'\x10'
/* ----------------- title bar characters ----------------- */
#define CONTROLBOXCHAR (unsigned char)'\xf0'
#define MAXPOINTER 24     /* maximize token            */
#define MINPOINTER 25     /* minimize token            */
#define RESTOREPOINTER 18 /* restore token             */
/* --------------- text control characters ---------------- */
#define APPLCHAR (unsigned char)176    /* fills application window */
#define SHORTCUTCHAR '~'               /* prefix: shortcut key display */
#define CHANGECOLOR (unsigned char)174 /* prefix to change colors  */
#define RESETCOLOR (unsigned char)175  /* reset colors to default  */
#define LISTSELECTOR 4                 /* selected list box entry      */

/* ---- types of vectors that can be in a picture box ------- */

/* ------------- picture box prototypes ------------- */

/* ------------- help box prototypes ------------- */

#ifdef __cplusplus
}
#endif

#endif /* DF_TYPES_H */
