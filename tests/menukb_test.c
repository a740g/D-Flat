/* menukb_test.c - headless reproduction of the keyboard menu-bar
   navigation bug: open a menu with the keyboard, press Esc, then
   arrow across the bar onto the Window menu. With no document
   windows open the app must not crash or close.

   The test installs its own MENUBAR as the application window's
   MenuBarWnd (replacing the shared app's), so keystrokes routed the
   same way the real event loop routes them (df_window_state()->focus, then keyboard
   capture) exercise the exact production code path. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "menu.h"
#include "testenv.h"
#include <stdio.h>

/* ---- menu table shaped like the edit example: File..Help, with a
   dynamic Window menu whose selections are rebuilt by
   df_app_prep_window_menu at runtime ---- */
#define CMD_NEW (DF_FIRST_APP_COMMAND + 0)
#define CMD_EXIT (DF_FIRST_APP_COMMAND + 1)

static struct PopDown FileSels[] = {{"~New", CMD_NEW, 0, 0, (char *)"CMD_NEW"}, {"~Exit", CMD_EXIT, 0, 0, (char *)"CMD_EXIT"}, {NULL, 0, 0, 0, NULL}};

static struct PopDown EmptySels[] = {{"~Item", CMD_NEW, 0, 0, (char *)"X"}, {NULL, 0, 0, 0, NULL}};

/* Window menu: placeholder selections like edit's -- df_app_prep_window_menu
   replaces mnu->Selections with its dynamic list at runtime. */
static struct PopDown WindowSels[] = {{NULL, ID_CLOSEALL, 0, 0, (char *)"#ID_CLOSEALL"},
                                      {(char *)SEPCHAR, 0, 0, 0, NULL},
                                      {NULL, ID_WINDOW, 0, 0, (char *)"#ID_WINDOW"},
                                      {NULL, ID_WINDOW, 0, 0, (char *)"#ID_WINDOW"},
                                      {"~More Windows...", ID_MOREWINDOWS, 0, 0, (char *)"#ID_MOREWINDOWS"},
                                      {NULL, 0, 0, 0, NULL}};

static MENU TestPullDown[] = {{"~File", NULL, "File", -1, 0, FileSels}, {"~Edit", NULL, "", -1, 0, EmptySels},
                              {"~Search", NULL, "", -1, 0, EmptySels},  {"~Window", df_app_prep_window_menu, "", -1, 0, WindowSels},
                              {"~Help", NULL, "", -1, 0, EmptySels},    {(char *)-1, NULL, NULL, 0, 0, NULL}};

static MBAR TestMenuBar = {-1, TestPullDown};

static WINDOW g_mbar;

/* Install TestMenuBar as the app window's menubar, the same way
   CreateMenu does for a real application. The shared app's own
   menubar is closed; the test menubar stays installed as
   app->MenuBarWnd so later suites keep a valid menubar target. */
static WINDOW install_menubar(WINDOW app) {
    WINDOW mbar;
    if (app->MenuBarWnd != NULL)
        df_msg_send(app->MenuBarWnd, CLOSE_WINDOW, 0, 0);
    mbar = df_window_create(MENUBAR, NULL, df_window_client_left(app), df_window_client_top(app) - 1, 1, df_window_client_width(app), NULL, app, NULL, 0);
    if (mbar == NULL)
        return NULL;
    df_msg_send(mbar, BUILDMENU, (PARAM)&TestMenuBar, 0);
    df_window_add_attrib(mbar, VISIBLE);
    app->MenuBarWnd = mbar;
    return mbar;
}

/* Deliver a key the way df_msg_dispatch does: to the keyboard
   capturer when one owns the keyboard, else to the focused window. */
static void press_key(int key) {
    WINDOW kw = df_window_state()->focus;
    if (df_msg_state()->capture_keyboard != NULL && (kw == NULL || !df_window_is_ancestor(kw, df_msg_state()->capture_keyboard)))
        kw = df_msg_state()->capture_keyboard;
    if (kw == NULL)
        kw = df_app_state()->window;
    df_msg_send(kw, KEYBOARD, key, 0);
    testenv_pump(3);
}

TEST menukb_esc_then_arrow_to_window(void) {
    WINDOW app = testenv_app();
    ASSERT(app != NULL);

    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);

    /* give the app window focus, as a running app would have */
    df_msg_send(app, SETFOCUS, true, 0);
    testenv_pump(3);

    /* Alt+F: open the File menu */
    press_key(ALT_F);
    testenv_pump(5);
    ASSERT(df_menu_state()->active == &TestMenuBar);
    ASSERT(df_menu_state()->active->ActiveSelection == 0);

    /* Esc: close the popdown */
    press_key(ESC);
    testenv_pump(8);

    /* Right-arrow across the bar to the Window menu (index 3) */
    press_key(FWD);
    testenv_pump(3);
    press_key(FWD);
    testenv_pump(3);
    press_key(FWD);
    testenv_pump(3);
    ASSERT_EQ(3, df_menu_state()->active->ActiveSelection);

    /* open the (empty) Window menu: it must not create a pop-down
       window at all -- an invisible one would hold the keyboard
       capture and crash on the next keystroke */
    press_key('\r');
    testenv_pump(10);
    ASSERT(df_window_first_child(g_mbar) == NULL);

    /* the menu session must survive the empty menu: arrowing on to
       Help opens its drop-down even though Window showed nothing */
    press_key(FWD);
    testenv_pump(10);
    ASSERT(df_window_first_child(g_mbar) != NULL);

    /* and arrowing back lands on the empty Window menu again with
       no pop-down and no crash */
    press_key(BS);
    testenv_pump(10);
    ASSERT(df_window_first_child(g_mbar) == NULL);
    ASSERT_EQ(3, df_menu_state()->active->ActiveSelection);

    ASSERT(df_app_state()->window != NULL);
    ASSERT(df_menu_state()->active != NULL);

    /* close any open pop-down: it is a child of the menubar, not the
       app window, so testenv_reset() would not reach it -- a leaked
       pop-down keeps the keyboard/mouse captures and breaks later
       suites */
    df_msg_send(g_mbar, CLOSE_POPDOWN, true, 0);
    testenv_pump(10);
    PASS();
}

/* The menubar draws each title as " Title ": one pad cell on each
   side, pads included in the selection highlight, left-aligned with
   a single blank column at the extreme left. Titles File/Edit/
   Search/Window/Help (visible widths 4/4/6/6/4) must land at screen
   columns 2/8/14/22/30 relative to the menubar's left edge. */
TEST menukb_padded_highlighted_titles(void) {
    WINDOW app = testenv_app();
    int left, top, x;
    unsigned int c0, c1, c6, c9;

    ASSERT(app != NULL);
    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);
    df_msg_send(app, SETFOCUS, true, 0);
    df_msg_send(g_mbar, PAINT, 0, 0);
    testenv_pump(3);

    left = df_window_left(g_mbar);
    top = df_window_top(g_mbar);

    /* "  File  Edit  Search  Window  Help" starting at col 2 */
    static const char expect[] = "  File  Edit  Search  Window  Help";
    for (x = 0; x < (int)sizeof(expect) - 1; x++)
        ASSERT_EQ((int)expect[x], (int)(df_video_get_char(left + x, top) & 0xFF));

    /* highlight File: pad cells col 1 and 6 reverse-video like the
       title letters, while col 0 margin stays normal */
    press_key(ALT_F);
    testenv_pump(5);
    ASSERT_EQ(0, df_menu_state()->active->ActiveSelection);

    c0 = df_video_get_char(left + 0, top) >> 8;
    c1 = df_video_get_char(left + 1, top) >> 8;
    c6 = df_video_get_char(left + 6, top) >> 8;
    c9 = df_video_get_char(left + 9, top) >> 8;
    ASSERT_EQ(' ', df_video_get_char(left + 1, top) & 0xFF);
    ASSERT_EQ(' ', df_video_get_char(left + 6, top) & 0xFF);
    ASSERT_EQ(c1, df_video_get_char(left + 3, top) >> 8); /* pad == letter attr */
    ASSERT_EQ(c1, c6);                                    /* both pads highlight */
    ASSERT(c1 != c0);                                     /* != unselected attr */
    ASSERT_EQ(c0, c9);                                    /* 'd' of Edit stays normal */

    df_msg_send(g_mbar, CLOSE_POPDOWN, true, 0);
    testenv_pump(5);
    PASS();
}

/* Narrow menubars must drop titles by *screen* fit, not by text-buffer
   byte count: '~' shortcuts expand to escape bytes that take no cells,
   so a byte-based check used to read past the buffer NUL (undefined
   strlen) and could blank the whole bar or drop titles that fit.
   At width 34 the five test titles need cols 0..33; Help's right pad
   would land on col 34 (outside), so it must be dropped while Window
   stays. */
TEST menukb_narrow_width_drops_by_screen_fit(void) {
    WINDOW app = testenv_app();
    WINDOW mb;
    int x;
    static const char expect[] = "  File  Edit  Search  Window ";

    ASSERT(app != NULL);
    mb = df_window_create(MENUBAR, NULL, 0, 10, 1, 34, NULL, app, NULL, 0);
    ASSERT(mb != NULL);
    df_msg_send(mb, BUILDMENU, (PARAM)&TestMenuBar, 0);
    ASSERT_EQ(4, df_menu_state()->title_count);
    df_window_add_attrib(mb, VISIBLE);
    df_msg_send(mb, PAINT, 0, 0);
    testenv_pump(3);

    for (x = 0; x < (int)sizeof(expect) - 1; x++)
        ASSERT_EQ((int)expect[x], (int)(df_video_get_char(x, 10) & 0xFF));
    /* Help must not appear: col 30 must not be 'H' (it keeps whatever
       the underlying window had there) */
    ASSERT((df_video_get_char(30, 10) & 0xFF) != 'H');

    df_msg_send(mb, CLOSE_WINDOW, 0, 0);
    /* the menubar has no SAVESELF buffer: repaint the app client so
       its text does not linger on the grid for later suites */
    df_msg_send(app, PAINT, 0, 0);
    /* closing mb cleared the menubar globals (mctr, df_menu_state()->active)
       that g_mbar still relies on -- reinstall it so later suites
       find the same state the other tests leave behind */
    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);
    testenv_pump(5);
    PASS();
}

/* Popdowns use INSETFRAME: a one-column margin outside the side
   borders (Turbo Vision MenuBox layout) and a stepped drop shadow
   two cells wide on the right and one below. */
TEST menukb_popdown_inset_frame_shadow(void) {
    WINDOW app = testenv_app();
    WINDOW pd;
    int gl, gt, w, h, y;

    ASSERT(app != NULL);
    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);
    df_msg_send(app, SETFOCUS, true, 0);
    testenv_pump(3);

    press_key(ALT_F);
    testenv_pump(5);
    ASSERT_EQ(0, df_menu_state()->active->ActiveSelection);

    pd = df_window_first_child(g_mbar);
    ASSERT(pd != NULL);
    ASSERT_EQ(POPDOWNMENU, df_window_class(pd));

    gl = df_window_left(pd);
    gt = df_window_top(pd);
    w = df_window_width(pd);
    h = df_window_height(pd);

    /* margin columns are blank on every row */
    for (y = 0; y < h; y++) {
        ASSERT_EQ(' ', df_video_get_char(gl, gt + y) & 0xFF);
        ASSERT_EQ(' ', df_video_get_char(gl + w - 1, gt + y) & 0xFF);
    }
    /* frame corners and sides sit at cols 1 and w-2 */
    ASSERT_EQ(0xda, df_video_get_char(gl + 1, gt) & 0xFF);             /* NW */
    ASSERT_EQ(0xbf, df_video_get_char(gl + w - 2, gt) & 0xFF);         /* NE */
    ASSERT_EQ(0xd9, df_video_get_char(gl + w - 2, gt + h - 1) & 0xFF); /* SE */
    ASSERT_EQ(0xc0, df_video_get_char(gl + 1, gt + h - 1) & 0xFF);     /* SW */
    ASSERT_EQ(0xb3, df_video_get_char(gl + 1, gt + 1) & 0xFF);         /* SIDE */
    ASSERT_EQ(0xb3, df_video_get_char(gl + w - 2, gt + 1) & 0xFF);
    /* first item " New ": pad at window col 2, 'N' at col 3 */
    ASSERT_EQ(' ', df_video_get_char(gl + 2, gt + 1) & 0xFF);
    ASSERT_EQ('N', df_video_get_char(gl + 3, gt + 1) & 0xFF);

    /* stepped shadow: two cols right of rows below the top,
       darkened (DARKGRAY-on-BLACK attr 8) copies of the cells */
    ASSERT_EQ(8, df_video_get_char(gl + w, gt + 2) >> 8);
    ASSERT_EQ(8, df_video_get_char(gl + w + 1, gt + 2) >> 8);
    /* the top row's right side carries no shadow */
    ASSERT_NEQ(8, df_video_get_char(gl + w, gt) >> 8);
    /* bottom shadow row spans cols +2..+w+1; cols 0..1 stay clear */
    ASSERT_EQ(8, df_video_get_char(gl + 2, gt + h) >> 8);
    ASSERT_EQ(8, df_video_get_char(gl + w + 1, gt + h) >> 8);
    ASSERT_NEQ(8, df_video_get_char(gl + 0, gt + h) >> 8);
    ASSERT_NEQ(8, df_video_get_char(gl + 1, gt + h) >> 8);

    df_msg_send(g_mbar, CLOSE_POPDOWN, true, 0);
    testenv_pump(5);
    PASS();
}

/* A mouse press on a menu item must not clobber the popdown's
   right frame: the selection repaint writes only inside the client
   area (cols 2..w-3), leaving the border at w-2 and margin at w-1
   intact. */
TEST menukb_mouse_press_keeps_right_frame(void) {
    WINDOW app = testenv_app();
    WINDOW pd;
    int gl, gt, w, h, row;

    ASSERT(app != NULL);
    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);
    df_msg_send(app, SETFOCUS, true, 0);
    testenv_pump(3);

    press_key(ALT_F);
    testenv_pump(5);
    ASSERT_EQ(0, df_menu_state()->active->ActiveSelection);

    pd = df_window_first_child(g_mbar);
    ASSERT(pd != NULL);
    gl = df_window_left(pd);
    gt = df_window_top(pd);
    w = df_window_width(pd);
    h = df_window_height(pd);

    /* press on the first item, then the second */
    for (row = 1; row <= 2; row++) {
        df_msg_send(pd, LEFT_BUTTON, gl + 5, gt + row);
        testenv_pump(5);
        ASSERT_EQ(0xb3, df_video_get_char(gl + w - 2, gt + row) & 0xFF);
        ASSERT_EQ(' ', df_video_get_char(gl + w - 1, gt + row) & 0xFF);
    }

    /* and a press+release cycle over an item */
    df_msg_send(pd, LEFT_BUTTON, gl + 5, gt + 1);
    testenv_pump(3);
    df_msg_send(pd, BUTTON_RELEASED, gl + 5, gt + 1);
    testenv_pump(8);

    df_msg_send(g_mbar, CLOSE_POPDOWN, true, 0);
    testenv_pump(5);
    (void)h;
    PASS();
}

SUITE(menukb) {
    RUN_TEST(menukb_esc_then_arrow_to_window);
    RUN_TEST(menukb_padded_highlighted_titles);
    RUN_TEST(menukb_narrow_width_drops_by_screen_fit);
    RUN_TEST(menukb_popdown_inset_frame_shadow);
    RUN_TEST(menukb_mouse_press_keeps_right_frame);
}
