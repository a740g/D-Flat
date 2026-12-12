/* sysmenuclose_test.c - headless verification that choosing an item
   in a NORMAL window's system menu works correctly: the command is
   delivered to the owning window exactly once and the popdown is
   closed without use-after-free or double-close. */
#include "dflat.h"
#include "menu.h"
#include "vga_emu.h"
#include <stdio.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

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

static WINDOW mkwin(WINDOW app, const char *t)
{
    return CreateWindow(NORMAL, t,
                        2, 2, 10, 30,
                        NULL, app, NULL,
                        SHADOW | MINMAXBOX | NOMAXIMIZE |
                        CONTROLBOX | MOVEABLE | HASBORDER | VISIBLE);
}

/* open the system menu on wnd, choose selection idx, pump messages */
static void choosesys(WINDOW wnd, int idx)
{
    WINDOW pd;
    if (idx < 0)    {
        printf("FAIL selection not found\n");
        fails++;
        return;
    }
    BuildSystemMenu(wnd);
    pd = LastWindow(wnd);   /* the popdown is wnd's only child */
    if (pd == NULL)    {
        printf("FAIL no popdown\n");
        fails++;
        return;
    }
    SendMessage(pd, LB_CHOOSE, idx, 0);
    dispatch_message();
}

int main(void)
{ 
    WINDOW app, w1, w2, w3;
    int n0;

    if (!vga_init("sysmenuclose_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }
    n0 = nchildren(app);

    /* ---------- minimize via system menu ---------- */
    w1 = mkwin(app, "w1");
    if (!w1) { printf("FAIL create w1\n"); return 1; }
    choosesys(w1, findsel(ID_SYSMINIMIZE));
    CHECK(w1->condition == ISMINIMIZED,
        "system menu minimize minimizes the window");
    CHECK(ApplicationWindow != NULL && nchildren(app) == n0 + 1,
        "app and window survive minimize");

    /* ---------- inactive selection: restore while restored ---------- */
    /* restore w1 first so a fresh window state is known */
    SendMessage(w1, RESTORE, 0, 0);
    w2 = mkwin(app, "w2");
    if (!w2) { printf("FAIL create w2\n"); return 1; }
    choosesys(w2, findsel(ID_SYSRESTORE));   /* deactivated: ISRESTORED */
    CHECK(w2->condition == ISRESTORED,
        "inactive restore leaves window restored");
    CHECK(ApplicationWindow != NULL &&
          nchildren(app) == n0 + 2,
        "app and both windows survive inactive selection");

    /* ---------- close via system menu ---------- */
    choosesys(w2, findsel(ID_SYSCLOSE));
    CHECK(ApplicationWindow != NULL && nchildren(app) == n0 + 1,
        "system menu close closes only that window");

    /* ---------- close the last window: app must still live ---------- */
    choosesys(w1, findsel(ID_SYSCLOSE));
    CHECK(ApplicationWindow != NULL && nchildren(app) == n0,
        "closing last document window keeps app alive");

    if (fails == 0)
        printf("all sysmenu tests passed\n");
    (void)w3;
    return fails ? 1 : 0;
}
