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

/* cursor save stack: grows on demand, capacity retained */
static int *cursorpos;
static int cursorpos_cap;
int cs;

/* ------------- clear the screen -------------- */
void clearscreen(void)
{
	df_screen_clear_screen();
	cursor(0, 0);
}

/* ---- Read a keystroke ---- */
int getkey(void)
{
    /* Use VGA emulation to get key */
    return df_screen_get_key();
}

/* ---------- read the keyboard shift status --------- */
int getshift(void)
{
    /* VGA emulation - modifier state tracked from platform events */
    return df_screen_get_mods();
}

/* ------ position the cursor ------ */
void cursor(int x, int y)
{
    df_screen_set_cursor(y, x);
}

/* ---- display zoom: scales cell size, window resizes to match ---- */
int GetZoom(void)
{
    return df_screen_get_zoom();
}

BOOL SetZoom(int z)
{
    return df_screen_set_zoom(z) ? TRUE : FALSE;
}

/* ---- set the text grid size in cells (min 80x25) ---- */
BOOL SetCellSize(int cols, int rows)
{
    if (cols < 1 || rows < 1 || cols > 65535 || rows > 65535)
        return FALSE;
    return df_screen_set_cell_size((uint16_t)cols, (uint16_t)rows) ? TRUE : FALSE;
}

/* ------- get the current cursor position ------- */
void curr_cursor(int *x, int *y)
{
    df_screen_get_cursor((uint16_t*)y, (uint16_t*)x);
}

/* ------ save the current cursor configuration ------ */
void savecursor(void)
{
    if (cs == cursorpos_cap)    {
        cursorpos_cap = cursorpos_cap ? cursorpos_cap * 2 : 16;
        cursorpos = DFrealloc(cursorpos,
                              (size_t)cursorpos_cap * sizeof(int));
    }
    {
        int x, y;
        curr_cursor(&x, &y);
        cursorpos[cs] = (y << 16) | (x & 0xffff);
        cs++;
    }
}

/* ------ restore the saved cursor configuration ------ */
void restorecursor(void)
{
    if (cs > 0)    {
        cs--;
        cursor(cursorpos[cs] & 0xffff, (cursorpos[cs] >> 16) & 0xffff);
    }
}

/* ------ hide the cursor ------ */
void hidecursor(void)
{
    df_screen_set_cursor_visible(false);
}

/* ------ unhide the cursor ------ */
void unhidecursor(void)
{
    df_screen_set_cursor_visible(true);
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

BOOL keyhit(void)
{
    /* VGA emulation - check if key available */
    return df_screen_keyhit();
}
