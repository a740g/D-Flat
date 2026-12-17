/* cursor_test.c - text cursor blink phase and insert/overwrite
   shape. SHOW_CURSOR's p1 carries the insert-mode flag (nonzero =
   insert bar, zero = overwrite block); the blink phase advances
   from the monotonic clock once per vga_render_display. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>
#include <unistd.h>

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

TEST cursor_shape_and_blink(void)
{
    VGA_TextMode *st;

    ASSERT(vga_init("cursor_test"));
    ASSERT(init_messages());
    st = &g_vga_renderer->vga_state;

    /* SHOW_CURSOR p1 = insert flag -> shape rect */
    SendMessage(NULL, SHOW_CURSOR, 1, 0);
    pump(2);
    ASSERT_EQ(0, st->cursor_x0);
    ASSERT_EQ(8, st->cursor_x1);
    ASSERT_EQ(13, st->cursor_y0);
    ASSERT_EQ(16, st->cursor_y1);

    SendMessage(NULL, SHOW_CURSOR, 0, 0);
    pump(2);
    ASSERT_EQ(0, st->cursor_x0);
    ASSERT_EQ(8, st->cursor_x1);
    ASSERT_EQ(0, st->cursor_y0);
    ASSERT_EQ(16, st->cursor_y1);

    /* blink phase toggles on the monotonic clock */
    SendMessage(NULL, SHOW_CURSOR, 1, 0);
    pump(2);
    {
        bool phase = vga_cursor_blink_on();
        int i, flipped = 0;
        for (i = 0; i < 60 && !flipped; i++) {
            usleep(50000);
            pump(1);
            flipped = vga_cursor_blink_on() != phase;
        }
        ASSERT(flipped);
    }

    usleep(100000);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(cursor_shape_and_blink);
    GREATEST_MAIN_END();
}
