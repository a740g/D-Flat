/* minmax_test.c - headless verification of NOMAXIMIZE/NOMINIMIZE:
   MAXIMIZE/MINIMIZE messages are ignored for windows that exclude
   the capability, while RESTORE still works for allowed states. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

static WINDOW mkwin(WINDOW app, const char *t, int attrs)
{
    return CreateWindow(NORMAL, t,
                        2, 2, 10, 30,
                        NULL, app, NULL,
                        SHADOW | CONTROLBOX | MOVEABLE |
                        HASBORDER | VISIBLE | attrs);
}

int main(void)
{
    WINDOW app, w1, w2, w3;

    if (!vga_init("minmax_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    /* ---------- NOMAXIMIZE: minimize allowed, maximize not ---------- */
    w1 = mkwin(app, "minonly", MINMAXBOX | NOMAXIMIZE);
    if (!w1) { printf("FAIL create w1\n"); return 1; }

    SendMessage(w1, MAXIMIZE, 0, 0);
    CHECK(w1->condition == ISRESTORED,
        "NOMAXIMIZE window ignores MAXIMIZE");

    SendMessage(w1, MINIMIZE, 0, 0);
    CHECK(w1->condition == ISMINIMIZED,
        "NOMAXIMIZE window still minimizes");

    SendMessage(w1, MAXIMIZE, 0, 0);
    CHECK(w1->condition == ISMINIMIZED,
        "NOMAXIMIZE window cannot maximize while minimized");

    SendMessage(w1, RESTORE, 0, 0);
    CHECK(w1->condition == ISRESTORED,
        "NOMAXIMIZE window restores from minimize");

    /* ---------- plain MINMAXBOX: both allowed ---------- */
    w2 = mkwin(app, "both", MINMAXBOX);
    if (!w2) { printf("FAIL create w2\n"); return 1; }

    SendMessage(w2, MAXIMIZE, 0, 0);
    CHECK(w2->condition == ISMAXIMIZED,
        "MINMAXBOX window maximizes");
    SendMessage(w2, MINIMIZE, 0, 0);
    CHECK(w2->condition == ISMINIMIZED,
        "MINIMIZE works from maximized");
    SendMessage(w2, RESTORE, 0, 0);
    CHECK(w2->condition == ISMAXIMIZED,
        "restore of minimized maximized window re-maximizes");
    SendMessage(w2, RESTORE, 0, 0);
    CHECK(w2->condition == ISRESTORED,
        "second restore returns to restored state");

    /* ---------- NOMINIMIZE: maximize allowed, minimize not ---------- */
    w3 = mkwin(app, "maxonly", MINMAXBOX | NOMINIMIZE);
    if (!w3) { printf("FAIL create w3\n"); return 1; }

    SendMessage(w3, MINIMIZE, 0, 0);
    CHECK(w3->condition == ISRESTORED,
        "NOMINIMIZE window ignores MINIMIZE");

    SendMessage(w3, MAXIMIZE, 0, 0);
    CHECK(w3->condition == ISMAXIMIZED,
        "NOMINIMIZE window still maximizes");

    SendMessage(w3, RESTORE, 0, 0);
    CHECK(w3->condition == ISRESTORED,
        "NOMINIMIZE window restores from maximize");

    if (fails == 0)
        printf("all minmax tests passed\n");
    return fails ? 1 : 0;
}
