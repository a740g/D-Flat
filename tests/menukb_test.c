/* menukb_test.c - headless reproduction of the keyboard menu-bar
   navigation bug: open a menu with the keyboard, press Esc, then
   arrow across the bar onto the Window menu. With no document
   windows open the app must not crash or close.

   The test installs its own MENUBAR as the application window's
   MenuBarWnd (replacing the shared app's), so keystrokes routed the
   same way the real event loop routes them (inFocus, then keyboard
   capture) exercise the exact production code path. */
#include "dflat.h"
#include "menu.h"
#include "vga_emu.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>

/* ---- menu table shaped like the edit example: File..Help, with a
   dynamic Window menu whose selections are rebuilt by
   PrepWindowMenu at runtime ---- */
#define CMD_NEW    (DF_FIRST_APP_COMMAND + 0)
#define CMD_EXIT   (DF_FIRST_APP_COMMAND + 1)

static struct PopDown FileSels[] = {
    { "~New",   CMD_NEW,  0, 0, (char *)"CMD_NEW" },
    { "~Exit",  CMD_EXIT, 0, 0, (char *)"CMD_EXIT" },
    { NULL, 0, 0, 0, NULL }
};

static struct PopDown EmptySels[] = {
    { "~Item", CMD_NEW, 0, 0, (char *)"X" },
    { NULL, 0, 0, 0, NULL }
};

/* Window menu: placeholder selections like edit's -- PrepWindowMenu
   replaces mnu->Selections with its dynamic list at runtime. */
static struct PopDown WindowSels[] = {
    { NULL, ID_CLOSEALL, 0, 0, (char *)"#ID_CLOSEALL" },
    { (char *)SEPCHAR, 0, 0, 0, NULL },
    { NULL, ID_WINDOW, 0, 0, (char *)"#ID_WINDOW" },
    { NULL, ID_WINDOW, 0, 0, (char *)"#ID_WINDOW" },
    { "~More Windows...", ID_MOREWINDOWS, 0, 0, (char *)"#ID_MOREWINDOWS" },
    { NULL, 0, 0, 0, NULL }
};

static MENU TestPullDown[] = {
    { "~File",    NULL,           "File",  -1, 0, FileSels    },
    { "~Edit",    NULL,           "",      -1, 0, EmptySels   },
    { "~Search",  NULL,           "",      -1, 0, EmptySels   },
    { "~Window",  PrepWindowMenu, "",      -1, 0, WindowSels  },
    { "~Help",    NULL,           "",      -1, 0, EmptySels   },
    { (char *)-1, NULL,           NULL,    0,  0, NULL         }
};

static MBAR TestMenuBar = { -1, TestPullDown };

static WINDOW g_mbar;

/* Install TestMenuBar as the app window's menubar, the same way
   CreateMenu does for a real application. The shared app's own
   menubar is closed; the test menubar stays installed as
   app->MenuBarWnd so later suites keep a valid menubar target. */
static WINDOW install_menubar(WINDOW app)
{
    WINDOW mbar;
    if (app->MenuBarWnd != NULL)
        SendMessage(app->MenuBarWnd, CLOSE_WINDOW, 0, 0);
    mbar = CreateWindow(MENUBAR, NULL,
                        GetClientLeft(app), GetClientTop(app) - 1,
                        1, ClientWidth(app),
                        NULL, app, NULL, 0);
    if (mbar == NULL)
        return NULL;
    SendMessage(mbar, BUILDMENU, (PARAM)&TestMenuBar, 0);
    AddAttribute(mbar, VISIBLE);
    app->MenuBarWnd = mbar;
    return mbar;
}

/* Deliver a key the way dispatch_message does: to the keyboard
   capturer when one owns the keyboard, else to the focused window. */
static void press_key(int key)
{
    WINDOW kw = inFocus;
    if (CaptureKeyboard != NULL &&
            (kw == NULL || !isAncestor(kw, CaptureKeyboard)))
        kw = CaptureKeyboard;
    if (kw == NULL)
        kw = ApplicationWindow;
    SendMessage(kw, KEYBOARD, key, 0);
    testenv_pump(3);
}

TEST menukb_esc_then_arrow_to_window(void)
{
    WINDOW app = testenv_app();
    ASSERT(app != NULL);

    g_mbar = install_menubar(app);
    ASSERT(g_mbar != NULL);

    /* give the app window focus, as a running app would have */
    SendMessage(app, SETFOCUS, TRUE, 0);
    testenv_pump(3);

    /* Alt+F: open the File menu */
    press_key(ALT_F);
    testenv_pump(5);
    ASSERT(ActiveMenuBar == &TestMenuBar);
    ASSERT(ActiveMenuBar->ActiveSelection == 0);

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
    ASSERT_EQ(3, ActiveMenuBar->ActiveSelection);

    /* open the (empty) Window menu: it must not create a pop-down
       window at all -- an invisible one would hold the keyboard
       capture and crash on the next keystroke */
    press_key('\r');
    testenv_pump(10);
    ASSERT(FirstWindow(g_mbar) == NULL);

    /* the menu session must survive the empty menu: arrowing on to
       Help opens its drop-down even though Window showed nothing */
    press_key(FWD);
    testenv_pump(10);
    ASSERT(FirstWindow(g_mbar) != NULL);

    /* and arrowing back lands on the empty Window menu again with
       no pop-down and no crash */
    press_key(BS);
    testenv_pump(10);
    ASSERT(FirstWindow(g_mbar) == NULL);
    ASSERT_EQ(3, ActiveMenuBar->ActiveSelection);

    ASSERT(ApplicationWindow != NULL);
    ASSERT(ActiveMenuBar != NULL);

    /* close any open pop-down: it is a child of the menubar, not the
       app window, so testenv_reset() would not reach it -- a leaked
       pop-down keeps the keyboard/mouse captures and breaks later
       suites */
    SendMessage(g_mbar, CLOSE_POPDOWN, TRUE, 0);
    testenv_pump(10);
    PASS();
}

SUITE(menukb)
{
    RUN_TEST(menukb_esc_then_arrow_to_window);
}
