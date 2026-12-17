/* minmax_test.c - headless verification of NOMAXIMIZE/NOMINIMIZE:
   MAXIMIZE/MINIMIZE messages are ignored for windows that exclude
   the capability, while RESTORE still works for allowed states. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>

static WINDOW g_app;

static WINDOW mkwin(const char *t, int attrs)
{
    return CreateWindow(NORMAL, t,
                        2, 2, 10, 30,
                        NULL, g_app, NULL,
                        SHADOW | CONTROLBOX | MOVEABLE |
                        HASBORDER | VISIBLE | attrs);
}

TEST nomaximize_ignores_maximize(void)
{
    WINDOW w1;

    w1 = mkwin("minonly", MINMAXBOX | NOMAXIMIZE);
    ASSERT(w1 != NULL);

    SendMessage(w1, MAXIMIZE, 0, 0);
    ASSERT_EQ(ISRESTORED, w1->condition);

    SendMessage(w1, MINIMIZE, 0, 0);
    ASSERT_EQ(ISMINIMIZED, w1->condition);

    SendMessage(w1, MAXIMIZE, 0, 0);
    ASSERT_EQ(ISMINIMIZED, w1->condition);

    SendMessage(w1, RESTORE, 0, 0);
    ASSERT_EQ(ISRESTORED, w1->condition);
    PASS();
}

TEST minmaxbox_allows_both(void)
{
    WINDOW w2;

    w2 = mkwin("both", MINMAXBOX);
    ASSERT(w2 != NULL);

    SendMessage(w2, MAXIMIZE, 0, 0);
    ASSERT_EQ(ISMAXIMIZED, w2->condition);
    SendMessage(w2, MINIMIZE, 0, 0);
    ASSERT_EQ(ISMINIMIZED, w2->condition);
    SendMessage(w2, RESTORE, 0, 0);
    ASSERT_EQ(ISMAXIMIZED, w2->condition);
    SendMessage(w2, RESTORE, 0, 0);
    ASSERT_EQ(ISRESTORED, w2->condition);
    PASS();
}

TEST nominimize_ignores_minimize(void)
{
    WINDOW w3;

    w3 = mkwin("maxonly", MINMAXBOX | NOMINIMIZE);
    ASSERT(w3 != NULL);

    SendMessage(w3, MINIMIZE, 0, 0);
    ASSERT_EQ(ISRESTORED, w3->condition);

    SendMessage(w3, MAXIMIZE, 0, 0);
    ASSERT_EQ(ISMAXIMIZED, w3->condition);

    SendMessage(w3, RESTORE, 0, 0);
    ASSERT_EQ(ISRESTORED, w3->condition);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    if (!vga_init("minmax_test") || !init_messages())
        return EXIT_FAILURE;
    set_initializing(TRUE);
    g_app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                         NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (g_app == NULL)
        return EXIT_FAILURE;

    RUN_TEST(nomaximize_ignores_maximize);
    RUN_TEST(minmaxbox_allows_both);
    RUN_TEST(nominimize_ignores_minimize);
    GREATEST_MAIN_END();
}
