/* --------------- system.h -------------- */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

/* VGA emulation header */
#include "df_screen.h"

#define swap(a,b){int x=a;a=b;b=x;}

/* ------- platform-dependent values ------ */
#define SCREENWIDTH  df_screen_get_width()
#define SCREENHEIGHT df_screen_get_height()

/* ---------- keyboard prototypes -------- */
int AltConvert(int);
int getkey(void);
int getshift(void);
BOOL keyhit(void);

/* ---------- cursor prototypes -------- */
void curr_cursor(int *x, int *y);
void cursor(int x, int y);
void hidecursor(void);
void unhidecursor(void);
void savecursor(void);
void restorecursor(void);

/* --------- screen prototpyes -------- */
void clearscreen(void);
int GetZoom(void);
BOOL SetZoom(int z);
BOOL SetCellSize(int cols, int rows);

/* ---------- mouse prototypes ---------- */
BOOL mouse_installed(void);
int mousebuttons(void);
void get_mouseposition(int *x, int *y);
void set_mouseposition(int x, int y);
void show_mousecursor(void);
void hide_mousecursor(void);
int button_releases(void);
void waitformouse(void);
void resetmouse(void);
void set_mousetravel(int, int, int, int);
#define leftbutton()     (mousebuttons()&1)
#define rightbutton()     (mousebuttons()&2)

/* ------------ timer macros -------------- */
#define timed_out(timer)         (timer==0)
#define set_timer(timer, secs)     timer=(secs)*182/10+1
#define disable_timer(timer)     timer = -1
#define timer_running(timer)     (timer > 0)
#define countdown(timer)         --timer
#define timer_disabled(timer)     (timer == -1)

/* POSIX file path functions (replacing DOS fnsplit/fnmerge) */
void posix_fnsplit(const char *path, char *drive, char *dir, char *file, char *ext);
void posix_fnmerge(char *path, const char *drive, const char *dir, const char *file, const char *ext);

/* (MK_FP/FP_SEG/FP_OFF removed: DOS far-pointer helpers, unused) */

/* Path buffer sizes: PATH_MAX-class bounds imposed by the OS
   filesystem APIs (4096 covers POSIX PATH_MAX and Windows long
   paths). Component buffers are sized to hold a full path. */
#define MAXPATH   4096
#define MAXDRIVE  3
#define MAXDIR    4096
#define MAXFILE   4096
#define MAXEXT    256

/* ============= Color Macros ============ */
#define BLACK         0
#define BLUE          1
#define GREEN         2
#define CYAN          3
#define RED           4
#define MAGENTA       5
#define BROWN         6
#define LIGHTGRAY     7
#define DARKGRAY      8
#define LIGHTBLUE     9
#define LIGHTGREEN   10
#define LIGHTCYAN    11
#define LIGHTRED     12
#define LIGHTMAGENTA 13
#define YELLOW       14
#define WHITE        15

typedef enum messages {
	#undef DFlatMsg
	#define DFlatMsg(m) m,
	#include "dflatmsg.h"
	MESSAGECOUNT
} MESSAGE;

typedef enum window_class    {
	#define ClassDef(c,b,p,a) c,
	#include "classes.h"
	CLASSCOUNT
} CLASS;

#endif
