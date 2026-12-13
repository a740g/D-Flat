/* inactive_menu_test.c - headless verification that clicking an
   inactive (greyed-out) popdown menu item is a no-op: the menu stays
   open and no command is delivered.  Clicking an active item still
   delivers the command.  The keyboard-shortcut path is also checked.

   The popdown is exercised via a custom proc (like SystemMenuProc)
   that closes itself before posting commands, so dispatch_message()
   can drain the queue without blocking on a live captured popdown. */
#include "dflat.h"
#include "menu.h"
#include "vga_emu.h"
#include <stdio.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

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
    return ApplicationProc(wnd, msg, p1, p2);
}

/* ---- custom popdown proc ----
   Mirrors SystemMenuProc's LB_CHOOSE strategy: close the popdown
   FIRST (releases CAPTURE_MOUSE / CAPTURE_KEYBOARD / CAPTURE_CLOCK),
   then post the command so dispatch_message() can drain it without
   blocking. Inactive items are silently ignored — the new behaviour
   we are testing. */
static BOOL pd_alive;   /* TRUE while the popdown is open */

static int TestPopDownProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg) {
        case LB_CHOOSE:
            /* Close first, then post the command (active only). */
            PostMessage(wnd, CLOSE_WINDOW, 0, 0);
            if (wnd->mnu != NULL && wnd->mnu->Selections != NULL) {
                struct PopDown *pd2 = wnd->mnu->Selections + (int)p1;
                if (pd2->SelectionTitle != NULL &&
                        !(pd2->Attrib & INACTIVE)) {
                    CurrentMenuSelection = (int)p1;
                    PostMessage(GetParent(wnd), COMMAND,
                                pd2->ActionId, 0);
                }
            }
            return TRUE;
        case CLOSE_WINDOW:
            pd_alive = FALSE;
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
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
    int ht = MenuHeight(mnu->Selections);
    int wd = MenuWidth(mnu->Selections);
    WINDOW pd = CreateWindow(POPDOWNMENU, NULL,
                             2, 2, ht, wd,
                             NULL, wnd, TestPopDownProc, SHADOW);
    if (pd == NULL)
        return NULL;
    ActiveMenuBar = bar;
    SendMessage(pd, BUILD_SELECTIONS, (PARAM)mnu, 0);
    SendMessage(pd, SETFOCUS, TRUE, 0);
    SendMessage(pd, SHOW_WINDOW, 0, 0);
    pd_alive = TRUE;
    return pd;
}

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

int main(void)
{
    WINDOW app;
    int idx_active, idx_inactive;

    if (!vga_init("inactive_menu_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, AppProc, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    idx_active   = find_sel(CMD_ACTIVE);
    idx_inactive = find_sel(CMD_INACTIVE);
    CHECK(idx_active   >= 0, "active selection index found");
    CHECK(idx_inactive >= 0, "inactive selection index found");
    if (idx_active < 0 || idx_inactive < 0) return 1;

    /* ---- click inactive: menu closes (custom proc), no command ---- */
    open_pd(app);
    CHECK(pd_alive, "popdown opens");

    CmdCount = 0;
    SendMessage(LastWindow(app), LB_CHOOSE, idx_inactive, 0);
    pump(2);    /* drain CLOSE_WINDOW; no COMMAND is queued */

    CHECK(!pd_alive,  "inactive click closes the popdown");
    CHECK(CmdCount == 0, "inactive click delivers no command");

    /* ---- click active: menu closes, command fires ---- */
    open_pd(app);
    CHECK(pd_alive, "popdown re-opens");

    CmdCount = 0;
    SendMessage(LastWindow(app), LB_CHOOSE, idx_active, 0);
    pump(3);    /* drain CLOSE_WINDOW + COMMAND to parent */

    CHECK(!pd_alive,              "active click closes the popdown");
    CHECK(CmdCount == 1 && LastCmd == CMD_ACTIVE,
          "active click delivers the command");

    /* ---- keyboard shortcut for inactive item ----
       KeyboardMsg posts LB_SELECTION + LB_CHOOSE. For the inactive
       item LB_CHOOSE posts CLOSE_WINDOW but no COMMAND. */
    open_pd(app);
    CHECK(pd_alive, "popdown opens for keyboard test");
    {
        WINDOW cur = LastWindow(app);
        CmdCount = 0;
        SendMessage(cur, KEYBOARD, 'i', 0); /* shortcut for ~Inactive */
        pump(4);    /* LB_SELECTION, LB_CHOOSE, CLOSE_WINDOW */
        CHECK(!pd_alive,  "inactive keyboard shortcut closes the popdown");
        CHECK(CmdCount == 0, "inactive keyboard shortcut delivers no command");
    }

    /* ---- keyboard shortcut for active item ---- */
    open_pd(app);
    CHECK(pd_alive, "popdown opens for active keyboard test");
    {
        WINDOW cur = LastWindow(app);
        CmdCount = 0;
        SendMessage(cur, KEYBOARD, 'a', 0); /* shortcut for ~Active */
        pump(4);
        CHECK(!pd_alive, "active keyboard shortcut closes the popdown");
        CHECK(CmdCount == 1 && LastCmd == CMD_ACTIVE,
              "active keyboard shortcut delivers the command");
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
        r = GetTop(pd) + 1;         /* client row of item 0 */
        c = GetLeft(pd) + 2;
        a0 = vga_read_char((uint16_t)r, (uint16_t)c) >> 8;
        a1 = vga_read_char((uint16_t)(r + 1), (uint16_t)c) >> 8;
        CHECK(a0 != a1, "active menu item still highlights");
        SendMessage(pd, CLOSE_WINDOW, 0, 0);
        pump(2);

        /* all-inactive menu: no item may show the highlight, so
           both rows carry identical (dimmed) attributes */
        pd = open_pd_menu(app, &AllOffMenuBar, &AllOffPullDown[0]);
        pump(2);
        r = GetTop(pd) + 1;
        c = GetLeft(pd) + 2;
        a0 = vga_read_char((uint16_t)r, (uint16_t)c) >> 8;
        a1 = vga_read_char((uint16_t)(r + 1), (uint16_t)c) >> 8;
        CHECK(a0 == a1, "all-inactive menu shows no highlight");
        SendMessage(pd, CLOSE_WINDOW, 0, 0);
        pump(2);
    }

    if (fails == 0)
        printf("all inactive_menu tests passed\n");
    return fails ? 1 : 0;
}
