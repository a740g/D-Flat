/* cursor_test.c - text cursor blink phase and insert/overwrite
   shape. SHOW_CURSOR's p1 carries the insert-mode flag (nonzero =
   insert bar, zero = overwrite block); the blink phase advances
   from the monotonic clock once per df_screen_render_display. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <unistd.h>

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

TEST cursor_shape_and_blink(void)
{
    DF_TextMode *st;

    ASSERT(testenv_init());
    st = &df_screen_context()->df_screen_state;

    /* SHOW_CURSOR p1 = insert flag -> shape rect */
    df_msg_send(NULL, SHOW_CURSOR, 1, 0);
    pump(2);
    ASSERT_EQ(0, st->cursor_x0);
    ASSERT_EQ(8, st->cursor_x1);
    ASSERT_EQ(13, st->cursor_y0);
    ASSERT_EQ(16, st->cursor_y1);

    df_msg_send(NULL, SHOW_CURSOR, 0, 0);
    pump(2);
    ASSERT_EQ(0, st->cursor_x0);
    ASSERT_EQ(8, st->cursor_x1);
    ASSERT_EQ(0, st->cursor_y0);
    ASSERT_EQ(16, st->cursor_y1);

    /* blink phase toggles on the monotonic clock */
    df_msg_send(NULL, SHOW_CURSOR, 1, 0);
    pump(2);
    {
        bool phase = df_screen_cursor_blink_on();
        int i, flipped = 0;
        for (i = 0; i < 60 && !flipped; i++) {
            usleep(50000);
            pump(1);
            flipped = df_screen_cursor_blink_on() != phase;
        }
        ASSERT(flipped);
    }

    usleep(100000);
    PASS();
}

SUITE(cursor_shape)
{
    RUN_TEST(cursor_shape_and_blink);
}
