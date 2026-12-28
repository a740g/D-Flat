/* wheel_test.c - mouse wheel scrolling. Wheel deltas captured by
   the platform layer accumulate in df_screen as whole lines and are
   posted as MOUSE_SCROLL to the window under the pointer; scrollable
   TEXTBOX-derived controls consume them through the same SCROLL /
   HORIZSCROLL messages the arrow keys use, and unhandled scrolls
   bubble up the window hierarchy. Runs headless: df_screen_test_mouse
   / df_screen_test_scroll inject the input. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void pump(int n) {
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

static WINDOW make_textbox(WINDOW app, int top, int left, int h, int w) {
    WINDOW tb = df_window_create(TEXTBOX, NULL, left, top, h, w, NULL, app, NULL, VISIBLE | HASBORDER | VSCROLLBAR | HSCROLLBAR);
    return tb;
}

static void fill_lines(WINDOW tb, int n) {
    static char text[16384];
    int i;
    text[0] = '\0';
    for (i = 0; i < n; i++) {
        char ln[64];
        sprintf(ln, "text line %02d\n", i);
        strcat(text, ln);
    }
    df_msg_send(tb, SETTEXT, (PARAM)text, 0);
}

TEST wheel_scrolls_textbox_vertical(void) {
    WINDOW app, tb;
    ASSERT(testenv_init());
    df_screen_test_scroll_reset();

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    tb = make_textbox(app, 4, 5, 14, 40);
    ASSERT(tb != NULL);
    fill_lines(tb, 60);
    pump(3);
    ASSERT(tb->wlines > df_window_client_height(tb));
    ASSERT_EQ(0, tb->wtop);

    /* park the pointer inside the client area */
    df_screen_test_mouse(0, (uint16_t)(df_window_top(tb) + 3), (uint16_t)(df_window_left(tb) + 5));
    pump(1);

    /* one notch down scrolls DF_MOUSE_WHEEL_LINES lines */
    df_screen_test_scroll(1.0f, 0.0f);
    pump(2);
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES, tb->wtop);

    /* sub-line deltas accumulate until a whole line is due */
    df_screen_test_scroll(0.2f, 0.0f); /* 0.6 lines: not enough */
    pump(2);
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES, tb->wtop);
    df_screen_test_scroll(0.2f, 0.0f); /* +0.6 = 1.2 -> one line */
    pump(2);
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES + 1, tb->wtop);

    /* one notch up (fresh accumulator: the +0.2 line remainder
       banked above would otherwise make this a 2-line scroll) */
    df_screen_test_scroll_reset();
    df_screen_test_scroll(-1.0f, 0.0f);
    pump(2);
    ASSERT_EQ(1, tb->wtop);

    /* scroll up at the top is a no-op, not a wrap */
    df_screen_test_scroll(-1.0f, 0.0f);
    df_screen_test_scroll(-1.0f, 0.0f);
    df_screen_test_scroll(-1.0f, 0.0f);
    pump(2);
    ASSERT_EQ(0, tb->wtop);

    PASS();
}

TEST wheel_scrolls_textbox_horizontal(void) {
    WINDOW app, tb;
    static char text[512];
    ASSERT(testenv_init());
    df_screen_test_scroll_reset();

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    tb = make_textbox(app, 4, 5, 10, 40);
    ASSERT(tb != NULL);
    memset(text, 'x', sizeof(text) - 2);
    text[sizeof(text) - 2] = '\n';
    text[sizeof(text) - 1] = '\0';
    df_msg_send(tb, SETTEXT, (PARAM)text, 0);
    pump(3);
    ASSERT(tb->textwidth > df_window_client_width(tb));
    ASSERT_EQ(0, tb->wleft);

    df_screen_test_mouse(0, (uint16_t)(df_window_top(tb) + 3), (uint16_t)(df_window_left(tb) + 5));
    pump(1);

    /* +h scrolls right (wleft grows) */
    df_screen_test_scroll(0.0f, 1.0f);
    pump(2);
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES, tb->wleft);

    df_screen_test_scroll(0.0f, -1.0f);
    pump(2);
    ASSERT_EQ(0, tb->wleft);

    PASS();
}

/* an unhandled wheel scroll bubbles from the window under the
   pointer up to scrollable ancestors */
TEST wheel_propagates_to_parent(void) {
    WINDOW app, parent, child;
    ASSERT(testenv_init());
    df_screen_test_scroll_reset();

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    parent = make_textbox(app, 2, 2, 14, 34);
    ASSERT(parent != NULL);
    fill_lines(parent, 60);
    pump(3);
    ASSERT(parent->wlines > df_window_client_height(parent));
    ASSERT_EQ(0, parent->wtop);

    /* a plain NORMAL window inside the parent's client area:
       df_normal_wndproc declines MOUSE_SCROLL, so the wheel must
       reach the parent textbox */
    child = df_window_create(NORMAL, "c", df_window_client_left(parent) + 2, df_window_client_top(parent) + 2, 4, 10, NULL, parent, NULL, VISIBLE | NOCLIP);
    ASSERT(child != NULL);
    pump(2);

    ASSERT(df_msg_send(child, MOUSE_SCROLL, DF_MOUSE_WHEEL_LINES, 0));
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES, parent->wtop);

    /* back up, then past the top: nothing left to scroll, the
       message is declined all the way up and df_msg_send fails */
    ASSERT(df_msg_send(child, MOUSE_SCROLL, -DF_MOUSE_WHEEL_LINES, 0));
    ASSERT_EQ(0, parent->wtop);
    ASSERT(!df_msg_send(child, MOUSE_SCROLL, -DF_MOUSE_WHEEL_LINES, 0));
    ASSERT_EQ(0, parent->wtop);

    PASS();
}

/* end-to-end: pointer over the child scrolls the parent through
   MouseWindow hit-testing and df_msg_send propagation */
TEST wheel_routes_through_hit_test(void) {
    WINDOW app, parent, child;
    ASSERT(testenv_init());
    df_screen_test_scroll_reset();

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    parent = make_textbox(app, 2, 2, 14, 34);
    ASSERT(parent != NULL);
    fill_lines(parent, 60);
    pump(3);

    child = df_window_create(NORMAL, "c", df_window_client_left(parent) + 2, df_window_client_top(parent) + 2, 4, 10, NULL, parent, NULL, VISIBLE | NOCLIP);
    ASSERT(child != NULL);
    pump(2);

    /* pointer inside the child: the hit-test must deliver the wheel
       to the child, which declines and bubbles to the parent */
    df_screen_test_mouse(0, (uint16_t)(df_window_top(child) + 1), (uint16_t)(df_window_left(child) + 1));
    df_screen_test_scroll(1.0f, 0.0f);
    pump(2);
    ASSERT_EQ(DF_MOUSE_WHEEL_LINES, parent->wtop);

    PASS();
}

SUITE(wheel) {
    RUN_TEST(wheel_scrolls_textbox_vertical);
    RUN_TEST(wheel_scrolls_textbox_horizontal);
    RUN_TEST(wheel_propagates_to_parent);
    RUN_TEST(wheel_routes_through_hit_test);
}
