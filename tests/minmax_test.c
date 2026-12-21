/* minmax_test.c - headless verification of NOMAXIMIZE/NOMINIMIZE:
   MAXIMIZE/MINIMIZE messages are ignored for windows that exclude
   the capability, while RESTORE still works for allowed states. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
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

/* Moving a SHADOW window must repaint the vacated stepped shadow
   area (two cols right, one row below): the damage rects used to
   extend only one column, leaving the second shadow column as a
   stale artifact. */
TEST shadow_repaint_on_move(void)
{
    /* placed away from the other tests' windows so nothing else
       covers the vacated shadow cells */
    WINDOW w = CreateWindow(NORMAL, "shadmove",
                            45, 12, 10, 30,
                            NULL, g_app, NULL,
                            SHADOW | HASBORDER | VISIBLE);
    int sx1, sx2, sy, by, bx;
    unsigned a1, a2, ab, ax;

    ASSERT(w != NULL);
    testenv_pump(5);

    /* cells inside the right shadow strip (cols right+1, right+2)
       and the bottom shadow row must carry the darkened attr */
    sx1 = GetRight(w) + 1;
    sx2 = GetRight(w) + 2;
    sy = GetTop(w) + 3;
    by = GetBottom(w) + 1;
    bx = GetLeft(w) + 3;
    ASSERT_EQ(8, GetVideoChar(sx1, sy) >> 8);
    ASSERT_EQ(8, GetVideoChar(sx2, sy) >> 8);
    ASSERT_EQ(8, GetVideoChar(bx, by) >> 8);

    /* move far enough that the whole shadow vacates */
    SendMessage(w, MOVE, 45, 2);
    testenv_pump(5);

    /* the vacated cells must be repainted by what is underneath,
       not left holding the shadow attribute */
    a1 = GetVideoChar(sx1, sy);
    a2 = GetVideoChar(sx2, sy);
    ab = GetVideoChar(bx, by);
    ax = GetVideoChar(sx2, sy+1);
    ASSERT_NEQ(8, a1 >> 8);
    ASSERT_NEQ(8, a2 >> 8);
    ASSERT_NEQ(8, ab >> 8);
    ASSERT_NEQ(8, ax >> 8);
    PASS();
}

SUITE(minmax)
{
    g_app = testenv_app();

    RUN_TEST(nomaximize_ignores_maximize);
    RUN_TEST(minmaxbox_allows_both);
    RUN_TEST(nominimize_ignores_minimize);
    RUN_TEST(shadow_repaint_on_move);
}
