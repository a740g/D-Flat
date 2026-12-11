/* ----------- console.c ---------- */

#include "dflat.h"

/* ----- table of alt keys for finding shortcut keys ----- */
static int altconvert[] = {
    ALT_A,ALT_B,ALT_C,ALT_D,ALT_E,ALT_F,ALT_G,ALT_H,
    ALT_I,ALT_J,ALT_K,ALT_L,ALT_M,ALT_N,ALT_O,ALT_P,
    ALT_Q,ALT_R,ALT_S,ALT_T,ALT_U,ALT_V,ALT_W,ALT_X,
    ALT_Y,ALT_Z,ALT_0,ALT_1,ALT_2,ALT_3,ALT_4,ALT_5,
    ALT_6,ALT_7,ALT_8,ALT_9
};

unsigned video_mode;
unsigned video_page;

static int cursorpos[MAXSAVES];
static int cursorshape[MAXSAVES];
int cs;

/* DOS compatibility global variables */
volatile int keyportvalue = 0;
int clockticks = 0;
int critcount = 0;

/* ------------- clear the screen -------------- */
void clearscreen(void)
{
	vga_clear_screen();
	cursor(0, 0);
}

void SwapCursorStack(void)
{
	if (cs > 1)	{
		swap(cursorpos[cs-2], cursorpos[cs-1]);
		swap(cursorshape[cs-2], cursorshape[cs-1]);
	}
}

/* ---- Read a keystroke ---- */
int getkey(void)
{
    /* Use VGA emulation to get key */
    return vga_get_key();
}

/* ---------- read the keyboard shift status --------- */
int getshift(void)
{
    /* VGA emulation - modifier state tracked from RGFW events */
    return vga_get_mods();
}

/* ---- Beep the speaker ---- */
void beep(void)
{
    /* VGA emulation - could use system beep, but not needed for TUI */
}

/* -------- get the video mode and page from BIOS -------- */
void videomode(void)
{
    /* VGA emulation - fixed at mode 3 (80x25) */
    video_mode = 3;
    video_page = 0;
}

/* ------ position the cursor ------ */
void cursor(int x, int y)
{
    vga_set_cursor(y, x);
}

/* ------ get cursor shape and position ------ */
static void getcursor(void)
{
    /* VGA emulation handles cursor internally */
}

/* ------- get the current cursor position ------- */
void curr_cursor(int *x, int *y)
{
    vga_get_cursor((uint16_t*)y, (uint16_t*)x);
}

/* ------ save the current cursor configuration ------ */
void savecursor(void)
{
    if (cs < MAXSAVES)    {
        int x, y;
        curr_cursor(&x, &y);
        cursorpos[cs] = (y << 16) | (x & 0xffff);
        cursorshape[cs] = 0; /* VGA emulation doesn't use cursor shapes */
        cs++;
    }
}

/* ------ restore the saved cursor configuration ------ */
void restorecursor(void)
{
    if (cs > 0)    {
        cs--;
        cursor(cursorpos[cs] & 0xffff, (cursorpos[cs] >> 16) & 0xffff);
        set_cursor_type(cursorshape[cs]);
    }
}

/* ------ restore the normal cursor ------ */
void normalcursor(void)
{
    set_cursor_type(0x0607);
}

/* ------ hide the cursor ------ */
void hidecursor(void)
{
    vga_set_cursor_visible(false);
}

/* ------ unhide the cursor ------ */
void unhidecursor(void)
{
    vga_set_cursor_visible(true);
}

/* ---- use BIOS to set the cursor type ---- */
void set_cursor_type(unsigned t)
{
    /* VGA emulation - cursor type handled by RGFW */
    /* Not needed for TUI functionality */
}

/* ---- test for EGA -------- */
BOOL isEGA(void)
{
    return FALSE; /* VGA emulation only */
}

/* ---- test for VGA -------- */
BOOL isVGA(void)
{
    return TRUE; /* Always VGA in emulation */
}

/* ---------- set 25 line mode ------- */
void Set25(void)
{
    /* VGA emulation - fixed at 25 lines for now */
}

/* ---------- set 43 line mode ------- */
void Set43(void)
{
    /* VGA emulation - fixed at 25 lines for now */
    /* Could implement by changing VGA_HEIGHT, but not needed */
}

/* ---------- set 50 line mode ------- */
void Set50(void)
{
    /* VGA emulation - fixed at 25 lines for now */
    /* Could implement by changing VGA_HEIGHT, but not needed */
}

/* ------ convert an Alt+ key to its letter equivalent ----- */
int AltConvert(int c)
{
	int i, a = 0;
	for (i = 0; i < 36; i++)
		if (c == altconvert[i])
			break;
	if (i < 26)
		a = 'a' + i;
	else if (i < 36)
		a = '0' + i - 26;
	return a;
}

/* -------- DOS compatibility stubs -------- */
int getdisk(void)
{
    return 0; /* Current drive */
}

void setdisk(int d)
{
    /* VGA emulation - no-op (POSIX doesn't have drive letters) */
    (void)d;
}

int chdir(const char *path)
{
    /* Use standard chdir */
    return 0;
}

BOOL keyhit(void)
{
    /* VGA emulation - check if key available */
    return vga_keyhit();
}

void clearBIOSbuffer(void)
{
    /* VGA emulation - no-op */
}

void waitforkeyboard(void)
{
    /* VGA emulation - no-op */
}

void setvect(int n, void* v)
{
    /* VGA emulation - no-op */
}

void* getvect(int n)
{
    /* VGA emulation - return NULL */
    return NULL;
}
