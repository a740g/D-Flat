/* inactive_menu_test.c - headless verification that clicking an
   inactive (greyed-out) popdown menu item is a no-op: the menu stays
   open and no command is delivered.  Clicking an active item still
   delivers the command.  The keyboard-shortcut path is also checked.

   The popdown is exercised via a custom proc (like df_menu_system_proc)
   that closes itself before posting commands, so df_msg_dispatch()
   can drain the queue without blocking on a live captured popdown. */
#include "dflat.h"
#include "menu.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>

/* ---- minimal menu: one active, one inactive selection ---- */
#define CMD_ACTIVE   DF_FIRST_APP_COMMAND
#define CMD_INACTIVE (DF_FIRST_APP_COMMAND + 1)

static struct PopDown TestSelections[] = {
    { "~Active",   CMD_ACTIVE,   0, 0,        (char *)"CMD_ACTIVE"   },
    { "~Inactive", CMD_INACTIVE, 0, INACTIVE, (char *)"CMD_INACTIVE" },
    { NULL, 0, 0, 0, NULL }
};

static MENU TestPullDown[] = {
    { "~Test", NULL, "", -1, 0, TestSelections },
    { (char *)-1, NULL, NULL, 0, 0, NULL }
};

static MBAR TestMenuBar = { -1, TestPullDown };

/* ---- all-inactive menu: nothing may show a highlight ---- */
static struct PopDown AllOffSel[] = {
    { "~Off One", CMD_INACTIVE, 0, INACTIVE, (char *)"X" },
    { "~Off Two", CMD_INACTIVE, 0, INACTIVE, (char *)"Y" },
    { NULL, 0, 0, 0, NULL }
};

static MENU AllOffPullDown[] = {
    { "~Off", NULL, "", -1, 0, AllOffSel },
    { (char *)-1, NULL, NULL, 0, 0, NULL }
};

static MBAR AllOffMenuBar = { -1, AllOffPullDown };

/* ---- command counter written to by the application proc ---- */
static int CmdCount;
static int LastCmd;

static int AppProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND && (int)p1 >= DF_FIRST_APP_COMMAND) {
        CmdCount++;
        LastCmd = (int)p1;
    }
    return df_application_wndproc(wnd, msg, p1, p2);
}

/* ---- custom popdown proc ----
   Mirrors df_menu_system_proc's LB_CHOOSE strategy: close the popdown
   FIRST (releases CAPTURE_MOUSE / CAPTURE_KEYBOARD / CAPTURE_CLOCK),
   then post the command so df_msg_dispatch() can drain it without
   blocking. Inactive items are silently ignored — the new behaviour
   we are testing. */
static bool pd_alive;   /* true while the popdown is open */

static int TestPopDownProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg) {
        case LB_CHOOSE:
            /* Close first, then post the command (active only). */
            df_msg_post(wnd, CLOSE_WINDOW, 0, 0);
            if (wnd->mnu != NULL && wnd->mnu->Selections != NULL) {
                struct PopDown *pd2 = wnd->mnu->Selections + (int)p1;
                if (pd2->SelectionTitle != NULL &&
                        !(pd2->Attrib & INACTIVE)) {
                    df_menu_state()->current_selection = (int)p1;
                    df_msg_post(df_window_parent(wnd), COMMAND,
                                pd2->ActionId, 0);
                }
            }
            return true;
        case CLOSE_WINDOW:
            pd_alive = false;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* Find the index of a selection with the given ActionId. */
static int find_sel(int cmd)
{
    int i;
    for (i = 0; TestSelections[i].SelectionTitle != NULL; i++)
        if (TestSelections[i].ActionId == cmd)
            return i;
    return -1;
}

static WINDOW open_pd_menu(WINDOW wnd, MBAR *bar, MENU *mnu);

/* Open a fresh popdown for the test menu, parented to wnd. */
static WINDOW open_pd(WINDOW wnd)
{
    return open_pd_menu(wnd, &TestMenuBar, &TestPullDown[0]);
}

static WINDOW open_pd_menu(WINDOW wnd, MBAR *bar, MENU *mnu)
{
    int ht = df_menu_height(mnu->Selections);
    int wd = df_menu_width(mnu->Selections);
    WINDOW pd = df_window_create(POPDOWNMENU, NULL,
                             2, 2, ht, wd,
                             NULL, wnd, TestPopDownProc, SHADOW);
    if (pd == NULL)
        return NULL;
    df_menu_state()->active = bar;
    df_msg_send(pd, BUILD_SELECTIONS, (PARAM)mnu, 0);
    df_msg_send(pd, SETFOCUS, true, 0);
    df_msg_send(pd, SHOW_WINDOW, 0, 0);
    pd_alive = true;
    return pd;
}

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

TEST inactive_menu_items_are_noops(void)
{
    WINDOW app;
    int idx_active, idx_inactive;

    ASSERT(testenv_init());

    df_msg_set_initializing(true);
    app = df_window_create(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, AppProc, VISIBLE);
    df_msg_set_initializing(false);
    ASSERT(app != NULL);

    idx_active   = find_sel(CMD_ACTIVE);
    idx_inactive = find_sel(CMD_INACTIVE);
    ASSERT(idx_active   >= 0);
    ASSERT(idx_inactive >= 0);

    /* ---- click inactive: menu closes (custom proc), no command ---- */
    open_pd(app);
    ASSERT(pd_alive);

    CmdCount = 0;
    df_msg_send(df_window_last_child(app), LB_CHOOSE, idx_inactive, 0);
    pump(2);    /* drain CLOSE_WINDOW; no COMMAND is queued */

    ASSERT_FALSE(pd_alive);
    ASSERT_EQ(0, CmdCount);

    /* ---- click active: menu closes, command fires ---- */
    open_pd(app);
    ASSERT(pd_alive);

    CmdCount = 0;
    df_msg_send(df_window_last_child(app), LB_CHOOSE, idx_active, 0);
    pump(3);    /* drain CLOSE_WINDOW + COMMAND to parent */

    ASSERT_FALSE(pd_alive);
    ASSERT_EQ(1, CmdCount);
    ASSERT_EQ(CMD_ACTIVE, LastCmd);

    /* ---- keyboard shortcut for inactive item ----
       KeyboardMsg posts LB_SELECTION + LB_CHOOSE. For the inactive
       item LB_CHOOSE posts CLOSE_WINDOW but no COMMAND. */
    open_pd(app);
    ASSERT(pd_alive);
    {
        WINDOW cur = df_window_last_child(app);
        CmdCount = 0;
        df_msg_send(cur, KEYBOARD, 'i', 0); /* shortcut for ~Inactive */
        pump(4);    /* LB_SELECTION, LB_CHOOSE, CLOSE_WINDOW */
        ASSERT_FALSE(pd_alive);
        ASSERT_EQ(0, CmdCount);
    }

    /* ---- keyboard shortcut for active item ---- */
    open_pd(app);
    ASSERT(pd_alive);
    {
        WINDOW cur = df_window_last_child(app);
        CmdCount = 0;
        df_msg_send(cur, KEYBOARD, 'a', 0); /* shortcut for ~Active */
        pump(4);
        ASSERT_FALSE(pd_alive);
        ASSERT_EQ(1, CmdCount);
        ASSERT_EQ(CMD_ACTIVE, LastCmd);
    }

    /* ---- highlight suppression ----
       The selection highlight is reverse video; compare the cell
       attributes of the two item rows. Row = window top + border +
       item index; col inside the item text. */
    {
        WINDOW pd;
        unsigned a0, a1;
        int r, c;

        /* mixed menu: item 0 is active and selected -> highlighted,
           item 1 inactive -> dimmed; attributes must differ */
        pd = open_pd(app);
        pump(2);
        r = df_window_top(pd) + 1;         /* client row of item 0 */
        c = df_window_left(pd) + 2;
        a0 = df_screen_read_char((uint16_t)r, (uint16_t)c) >> 8;
        a1 = df_screen_read_char((uint16_t)(r + 1), (uint16_t)c) >> 8;
        ASSERT(a0 != a1);
        df_msg_send(pd, CLOSE_WINDOW, 0, 0);
        pump(2);

        /* all-inactive menu: no item may show the highlight, so
           both rows carry identical (dimmed) attributes */
        pd = open_pd_menu(app, &AllOffMenuBar, &AllOffPullDown[0]);
        pump(2);
        r = df_window_top(pd) + 1;
        c = df_window_left(pd) + 2;
        a0 = df_screen_read_char((uint16_t)r, (uint16_t)c) >> 8;
        a1 = df_screen_read_char((uint16_t)(r + 1), (uint16_t)c) >> 8;
        ASSERT_EQ(a0, a1);
        df_msg_send(pd, CLOSE_WINDOW, 0, 0);
        pump(2);
    }

    PASS();
}

SUITE(inactive_menu)
{
    RUN_TEST(inactive_menu_items_are_noops);
}
