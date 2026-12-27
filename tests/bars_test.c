/* bars_test.c - regression tests for the application menu and
 * status bars staying topmost. Runs headless (DFLAT_HEADLESS): the
 * text grid is the only state under test, so no display is required.
 *
 * Turbo Vision behavior: no window may be positioned on or above the
 * menu bar, and no window may draw into either bar's rectangle --
 * windows dragged or sized over them leave the bars' pixels intact.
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

/* give the shared app window a menu bar, the way CreateMenu does
   for apps with a menu extension; returns the bar window */
static WINDOW add_menubar(WINDOW app) {
    WINDOW mb;
    df_window_add_attrib(app, HASMENUBAR);
    mb = df_window_create(MENUBAR, NULL, df_window_client_left(app), df_window_client_top(app) - 1, 1, df_window_client_width(app), NULL, app, NULL, 0);
    df_window_add_attrib(mb, VISIBLE);
    app->MenuBarWnd = mb;
    return mb;
}

static void remove_menubar(WINDOW app) {
    if (app->MenuBarWnd != NULL) {
        df_msg_send(app->MenuBarWnd, CLOSE_WINDOW, 0, 0);
        app->MenuBarWnd = NULL;
    }
    df_window_clear_attrib(app, HASMENUBAR);
}

TEST menubar_clamps_and_stays_on_top(void) {
    WINDOW app, mb, w;
    int mb_top, owned, x;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    /* the dfwrap app already has a menu bar; a plain testenv app
       does not, so give it one like CreateMenu does */
    owned = app->MenuBarWnd == NULL;
    mb = owned ? add_menubar(app) : app->MenuBarWnd;
    ASSERT(mb != NULL);
    testenv_pump(2);

    /* the client area starts one row below the one-row menu bar */
    mb_top = df_window_top(mb);
    ASSERT(mb_top >= 0);
    ASSERT_EQ(mb_top + 1, df_window_client_top(app));

    /* a NOCLIP window created on the menu bar row is clamped below
       it, and cannot be moved back onto it */
    df_msg_set_initializing(true);
    w = df_window_create(NORMAL, "t", 0, 0, 5, 20, (void *)"#", NULL, FillProc, VISIBLE | NOCLIP | MOVEABLE);
    df_msg_set_initializing(false);
    ASSERT(w != NULL);
    ASSERT(df_window_top(w) >= df_window_client_top(app));

    df_msg_send(w, MOVE, 0, 0);
    testenv_pump(2);
    ASSERT(df_window_top(w) >= df_window_client_top(app));

    /* and its content cannot draw into the menu bar row */
    for (x = 0; x < df_screen_get_width(); x += 4)
        ASSERT_NEQ('#', cellch(mb_top, x));

    if (owned)
        remove_menubar(app);
    testenv_pump(2);

    PASS();
}

SUITE(bars) {
    RUN_TEST(statusbar_stays_on_top);
    RUN_TEST(menubar_clamps_and_stays_on_top);
}
