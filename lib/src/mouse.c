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
    (void)x; (void)y;
    /* VGA emulation - not needed, RGFW handles cursor */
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
    /* VGA emulation - track button state changes */
    static int last_buttons = 0;
    int current_buttons = vga_get_mouse_buttons();
    int released = last_buttons & ~current_buttons;
    last_buttons = current_buttons;
    return released;
}

/* ----- wait until all mouse buttons are released -----
   Poll RGFW's synchronous button state while pumping events; the
   cached event-derived state can lag or stall inside nested waits. */
void waitformouse(void)
{
    while (vga_any_mouse_button_down())
        vga_pump_events(1);
}

/* ----- set mouse travel limits ------- */
void set_mousetravel(int minx, int maxx, int miny, int maxy)
{
    /* VGA emulation - not needed, RGFW handles cursor bounds */
    (void)minx; (void)maxx; (void)miny; (void)maxy;
}
