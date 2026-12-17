/* sysmenuclose_test.c - headless verification that choosing an item
   in a NORMAL window's system menu works correctly: the command is
   delivered to the owning window exactly once and the popdown is
   closed without use-after-free or double-close. */
#include "dflat.h"
#include "menu.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>

static int findsel(int cmd)
{
    int i;
    for (i = 0; SystemMenu.PullDown[0].Selections[i].SelectionTitle;
            i++)
        if (SystemMenu.PullDown[0].Selections[i].ActionId == cmd)
            return i;
    return -1;
}

static int nchildren(WINDOW app)
{
    int n = 0;
    WINDOW w = FirstWindow(app);
    while (w != NULL)    {
        n++;
        w = NextWindow(w);
    }
    return n;
}

static WINDOW g_app;

static WINDOW mkwin(const char *t)
{
    return CreateWindow(NORMAL, t,
                        2, 2, 10, 30,
                        NULL, g_app, NULL,
                        SHADOW | MINMAXBOX | NOMAXIMIZE |
                        CONTROLBOX | MOVEABLE | HASBORDER | VISIBLE);
}

/* open the system menu on wnd, choose selection idx, pump messages.
   Returns 0 on success; greatest asserts only work inside TEST
   functions, so failures are reported by the caller's ASSERT_EQ. */
static int choosesys(WINDOW wnd, int idx)
{
    WINDOW pd;
    if (idx < 0)
        return -1;
    BuildSystemMenu(wnd);
    pd = LastWindow(wnd);   /* the popdown is wnd's only child */
    if (pd == NULL)
        return -1;
    SendMessage(pd, LB_CHOOSE, idx, 0);
    dispatch_message();
    return 0;
}

TEST system_menu_minimize_and_close(void)
{
    WINDOW w1, w2;
    int n0 = nchildren(g_app);

    /* ---------- minimize via system menu ---------- */
    w1 = mkwin("w1");
    ASSERT(w1 != NULL);
    ASSERT_EQ(0, choosesys(w1, findsel(ID_SYSMINIMIZE)));
    ASSERT_EQ(ISMINIMIZED, w1->condition);
    ASSERT(ApplicationWindow != NULL);
    ASSERT_EQ(n0 + 1, nchildren(g_app));

    /* ---------- inactive selection: restore while restored ---------- */
    /* restore w1 first so a fresh window state is known */
    SendMessage(w1, RESTORE, 0, 0);
    w2 = mkwin("w2");
    ASSERT(w2 != NULL);
    ASSERT_EQ(0, choosesys(w2, findsel(ID_SYSRESTORE)));   /* deactivated: ISRESTORED */
    ASSERT_EQ(ISRESTORED, w2->condition);
    ASSERT(ApplicationWindow != NULL);
    ASSERT_EQ(n0 + 2, nchildren(g_app));

    /* ---------- close via system menu ---------- */
    ASSERT_EQ(0, choosesys(w2, findsel(ID_SYSCLOSE)));
    ASSERT(ApplicationWindow != NULL);
    ASSERT_EQ(n0 + 1, nchildren(g_app));

    /* ---------- close the last window: app must still live ---------- */
    ASSERT_EQ(0, choosesys(w1, findsel(ID_SYSCLOSE)));
    ASSERT(ApplicationWindow != NULL);
    ASSERT_EQ(n0, nchildren(g_app));
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    if (!vga_init("sysmenuclose_test") || !init_messages())
        return EXIT_FAILURE;
    set_initializing(TRUE);
    g_app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                         NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (g_app == NULL)
        return EXIT_FAILURE;

    RUN_TEST(system_menu_minimize_and_close);
    GREATEST_MAIN_END();
}
