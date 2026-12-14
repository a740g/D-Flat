/* cursor_test.c - text cursor blink phase and insert/overwrite
   shape. SHOW_CURSOR's p1 carries the insert-mode flag (nonzero =
   insert bar, zero = overwrite block); the blink phase advances
   from the monotonic clock once per vga_render_display. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

int main(void)
{
    VGA_TextMode *st;

    if (!vga_init("cursor_test")) return 1;
    if (!init_messages()) return 1;
    st = &g_vga_renderer->vga_state;

    /* SHOW_CURSOR p1 = insert flag -> shape rect */
    SendMessage(NULL, SHOW_CURSOR, 1, 0);
    pump(2);
    CHECK(st->cursor_x0 == 0 && st->cursor_x1 == 8 &&
          st->cursor_y0 == 13 && st->cursor_y1 == 16,
          "insert mode shows bottom band shape");

    SendMessage(NULL, SHOW_CURSOR, 0, 0);
    pump(2);
    CHECK(st->cursor_x0 == 0 && st->cursor_x1 == 8 &&
          st->cursor_y0 == 0 && st->cursor_y1 == 16,
          "overwrite mode shows full block shape");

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
        CHECK(flipped, "cursor blink phase toggles");
    }

    usleep(100000);

    if (fails == 0)
        printf("all cursor tests passed\n");
    return fails ? 1 : 0;
}
