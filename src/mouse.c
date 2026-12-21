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
    return df_screen_get_mouse_buttons();
}

/* ---------- return mouse coordinates ----------
   Coordinates are clamped to the active travel rectangle: drags
   (scrollbar thumb, text selection) confine the reported position
   so it cannot leave the control's track. */
static int travel_lf, travel_tp, travel_rt, travel_bt;
static BOOL travel_set = FALSE;

void get_mouseposition(int *x, int *y)
{
    uint16_t row, col;
    df_screen_get_mouse_position(&row, &col);
    if (travel_set)    {
        *x = min(max((int)col, travel_lf), travel_rt);
        *y = min(max((int)row, travel_tp), travel_bt);
    }
    else    {
        *x = col;
        *y = row;
    }
}

/* -------- position the mouse cursor -------- */
void set_mouseposition(int x, int y)
{
    (void)x; (void)y;
    /* VGA emulation - not needed, platform handles cursor */
}

/* --------- display the mouse cursor -------- */
void show_mousecursor(void)
{
    /* VGA emulation - cursor handled by platform */
}

/* --------- hide the mouse cursor ------- */
void hide_mousecursor(void)
{
    /* VGA emulation - cursor handled by platform */
}

/* --- return true if a mouse button has been released --- */
int button_releases(void)
{
    /* VGA emulation - track button state changes */
    static int last_buttons = 0;
    int current_buttons = df_screen_get_mouse_buttons();
    int released = last_buttons & ~current_buttons;
    last_buttons = current_buttons;
    return released;
}

/* ----- wait until all mouse buttons are released -----
   Poll platform's synchronous button state while pumping events; the
   cached event-derived state can lag or stall inside nested waits. */
void waitformouse(void)
{
    while (df_screen_any_mouse_button_down())
        df_screen_pump_events(1);
}

/* ----- set mouse travel limits ------- */
void set_mousetravel(int minx, int maxx, int miny, int maxy)
{
    travel_lf = minx;
    travel_rt = maxx;
    travel_tp = miny;
    travel_bt = maxy;
    travel_set = TRUE;
}
