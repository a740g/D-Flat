/* zoom_test.c - headless verification of integer display zoom math.
   Scratch test (not in HEADLESS_TESTS). */
#include <stdio.h>
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"

TEST zoom_and_cell_size(void)
{
    ASSERT(testenv_init());

    /* default state: 80x25 grid on 640x400, zoom 1 */
    ASSERT_EQ(1, df_screen_get_zoom());
    ASSERT_EQ(80, df_screen_context()->df_screen_state.width);
    ASSERT_EQ(1, df_screen_context()->render_scale);

    /* zoom 2: grid dims stay 80x25 (no window -> no resize event),
       render_scale must become 2 and letterbox must center the
       80*8*2 x 25*16*2 = 1280x800 grid... on a 640x400 screen the
       base scale clamps to 1, so render_scale = 1*2 = 2 and the grid
       overflows (clipped) — expected without a real window resize. */
    ASSERT(df_screen_set_zoom(2));
    ASSERT_EQ(2, df_screen_get_zoom());
    ASSERT_EQ(2, df_screen_context()->render_scale);
    ASSERT_EQ(80, df_screen_context()->df_screen_state.width);
    ASSERT_EQ(25, df_screen_context()->df_screen_state.height);

    /* metrics consistency: grid pixel extent = cols*8*render_scale;
       ox centers it (may go negative when grid exceeds screen) */
    {
        int gw = df_screen_context()->df_screen_state.width * 8 * df_screen_context()->render_scale;
        int gh = df_screen_context()->df_screen_state.height * 16 * df_screen_context()->render_scale;
        ASSERT_EQ((640 - gw) / 2, df_screen_context()->render_ox);
        ASSERT_EQ((400 - gh) / 2, df_screen_context()->render_oy);
    }

    /* invalid values rejected */
    ASSERT_FALSE(df_screen_set_zoom(0));
    ASSERT_FALSE(df_screen_set_zoom(-3));
    ASSERT_EQ(2, df_screen_get_zoom());

    /* back to 1 */
    ASSERT(df_screen_set_zoom(1));
    ASSERT_EQ(1, df_screen_context()->render_scale);

    /* zoom 3 sanity */
    ASSERT(df_screen_set_zoom(3));
    ASSERT_EQ(3, df_screen_context()->render_scale);
    ASSERT_EQ(80, df_screen_context()->df_screen_state.width);

    /* cell size: headless (no window) sets the grid directly and
       clamps below the 80x25 minimum */
    ASSERT(df_screen_set_cell_size(100, 30));
    ASSERT_EQ(100, df_screen_context()->df_screen_state.width);
    ASSERT_EQ(30, df_screen_context()->df_screen_state.height);
    ASSERT(df_screen_set_cell_size(10, 5));
    ASSERT_EQ(80, df_screen_context()->df_screen_state.width);
    ASSERT_EQ(25, df_screen_context()->df_screen_state.height);


    PASS();
}

SUITE(zoom)
{
    RUN_TEST(zoom_and_cell_size);
}
