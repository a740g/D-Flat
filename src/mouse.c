/* ------------- mouse.c ------------- */

#include "dflat.h"

/* ---------- reset the mouse ---------- */
void resetmouse(void)
{
    /* VGA emulation - mouse always available */
}

/* ----- test to see if the mouse driver is installed ----- */
BOOL mouse_installed(void)
{
    return TRUE; /* VGA emulation always has mouse */
}

/* ------ return true if mouse buttons are pressed ------- */
int mousebuttons(void)
{
    return vga_get_mouse_buttons();
}

/* ---------- return mouse coordinates ---------- */
void get_mouseposition(int *x, int *y)
{
    uint16_t row, col;
    vga_get_mouse_position(&row, &col);
    *x = col;
    *y = row;
}

/* -------- position the mouse cursor -------- */
void set_mouseposition(int x, int y)
{
    /* VGA emulation - not implemented yet */
}

/* --------- display the mouse cursor -------- */
void show_mousecursor(void)
{
    /* VGA emulation - cursor handled by RGFW */
}

/* --------- hide the mouse cursor ------- */
void hide_mousecursor(void)
{
    /* VGA emulation - cursor handled by RGFW */
}

/* --- return true if a mouse button has been released --- */
int button_releases(void)
{
    /* VGA emulation - not implemented yet */
    return 0;
}

/* ----- set mouse travel limits ------- */
void set_mousetravel(int minx, int maxx, int miny, int maxy)
{
    /* VGA emulation - not implemented yet */
}
