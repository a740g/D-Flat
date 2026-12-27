/* statbar_test.c - regression tests for the application status bar
 * staying topmost. Runs headless (DFLAT_HEADLESS): the text grid is
 * the only state under test, so no display is required.
 *
 * The status bar must remain visible when a window is dragged or
 * sized over it (Turbo Vision behavior): window frames, content and
 * scrolls may not draw into the bar's rectangle.
 */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>

/* FillProc paints the whole client area with the character stored
   in wnd->extension, like a document window repainting its content.
   df_video_puts is called without clip_depth, exercising the same
   draw path as control content (editbox text, listbox items). */
static int FillProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    int rtn;
    if (msg == PAINT) {
        char ch = *(char *)wnd->extension;
        char line[256];
        int x, y;
        rtn = df_window_default_wndproc(wnd, msg, p1, p2);
        for (x = 0; x < df_window_client_width(wnd) && x < (int)sizeof(line); x++)
            line[x] = ch;
        line[x < (int)sizeof(line) ? x : (int)sizeof(line) - 1] = '\0';
        for (y = 0; y < df_window_client_height(wnd); y++)
            df_video_puts(wnd, line, 0, y);
        return rtn;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* cell character at absolute text-grid position */
static int cellch(int row, int col) {
    return (int)(df_screen_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

TEST statusbar_stays_on_top(void) {
    WINDOW app, sb, w;
    int sb_top, sb_left, sb_right, x;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    sb = app->StatusBar;
    ASSERT(sb != NULL);

    sb_top = df_window_top(sb);
    sb_left = df_window_left(sb);
    sb_right = df_window_right(sb);
    ASSERT(sb_top >= 0 && sb_right > sb_left);

    /* a NOCLIP window covering the entire screen, including the row
       the status bar occupies. NOCLIP is what dialog windows and
       their controls carry (DIALOG class, inherited via dialbox.c),
       and it is the path that bypasses ancestor-client clipping --
       the scenario that let dialog content draw over the bar. */
    df_msg_set_initializing(true);
    w = df_window_create(NORMAL, NULL, 0, 0, df_screen_get_height(), df_screen_get_width(), (void *)"#", NULL, FillProc, VISIBLE | NOCLIP);
    df_msg_set_initializing(false);
    ASSERT(w != NULL);
    testenv_pump(4);

    /* rows above the status bar show the window's fill */
    ASSERT_EQ('#', cellch(sb_top - 1, sb_left));

    /* the status bar row must not contain the window's fill: its
       pixels are preserved (status bar text or background) */
    for (x = sb_left; x <= sb_right; x += 4)
        ASSERT_NEQ('#', cellch(sb_top, x));

    /* same check after a full repaint of the overlapping window */
    df_msg_send(w, PAINT, 0, true);
    testenv_pump(2);
    for (x = sb_left; x <= sb_right; x += 4)
        ASSERT_NEQ('#', cellch(sb_top, x));

    PASS();
}

SUITE(statbar) {
    RUN_TEST(statusbar_stays_on_top);
}
