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
#include "vga_emu.h"

#define swap(a,b){int x=a;a=b;b=x;}

/* ------- platform-dependent values ------ */
#define MAXSAVES 50
#define SCREENWIDTH  vga_get_width()
#define SCREENHEIGHT vga_get_height()

/* ---------- keyboard prototypes -------- */
int AltConvert(int);
int getkey(void);
int getshift(void);
BOOL keyhit(void);
void beep(void);

/* ---------- cursor prototypes -------- */
void curr_cursor(int *x, int *y);
void cursor(int x, int y);
void hidecursor(void);
void unhidecursor(void);
void savecursor(void);
void restorecursor(void);
void normalcursor(void);
void set_cursor_type(unsigned t);
void videomode(void);
void SwapCursorStack(void);

/* --------- screen prototpyes -------- */
void clearscreen(void);

/* ---------- mouse prototypes ---------- */
BOOL mouse_installed(void);
int mousebuttons(void);
void get_mouseposition(int *x, int *y);
void set_mouseposition(int x, int y);
void show_mousecursor(void);
void hide_mousecursor(void);
int button_releases(void);
void resetmouse(void);
void set_mousetravel(int, int, int, int);
#define leftbutton()     (mousebuttons()&1)
#define rightbutton()     (mousebuttons()&2)
#define waitformouse()     while(mousebuttons());

/* ------------ timer macros -------------- */
#define timed_out(timer)         (timer==0)
#define set_timer(timer, secs)     timer=(secs)*182/10+1
#define disable_timer(timer)     timer = -1
#define timer_running(timer)     (timer > 0)
#define countdown(timer)         --timer
#define timer_disabled(timer)     (timer == -1)

/* ----------- video adaptor prototypes ----------- */
BOOL isEGA(void);
BOOL isVGA(void);
void Set25(void);
void Set43(void);
void Set50(void);

/* ----------- DOS compatibility prototypes ----------- */
int getdisk(void);
void setdisk(int d);
void clearBIOSbuffer(void);
void waitforkeyboard(void);
void setvect(int, void*);
void* getvect(int);

/* POSIX file path functions (replacing DOS fnsplit/fnmerge) */
void posix_fnsplit(const char *path, char *drive, char *dir, char *file, char *ext);
void posix_fnmerge(char *path, const char *drive, const char *dir, const char *file, const char *ext);

/* DOS fnsplit/fnmerge compatibility macros */
#define fnsplit(path, drive, dir, file, ext) posix_fnsplit(path, drive, dir, file, ext)
#define fnmerge(path, drive, dir, file, ext) posix_fnmerge(path, drive, dir, file, ext)
#define MK_FP(seg,off) ((void*)((seg) << 16 | (off)))
#define FP_SEG(ptr) ((unsigned)((unsigned long)(ptr) >> 16))
#define FP_OFF(ptr) ((unsigned)(ptr))

/* DOS interrupt vector stubs */
#define TIMER 8
#define KEYBOARDVECT 9
#define CRIT 0x24
#define KEYBOARDPORT 0x60

/* IREGS structure stub */
typedef struct {
    int bp,di,si,ds,es,dx,cx,bx,ax,ip,cs,fl;
} IREGS;

/* Global variables */
extern volatile int keyportvalue;
extern int clockticks;
extern int critcount;

/* Path constants (DOS compatibility) */
#define MAXPATH   256
#define MAXDRIVE  3
#define MAXDIR    256
#define MAXFILE   256
#define MAXEXT    32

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
	#ifdef INCLUDE_PICTUREBOX
	PICTUREBOX,
	#endif
	CLASSCOUNT
} CLASS;

#endif
