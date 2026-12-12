/* zoom_test.c - headless verification of integer display zoom math.
   Scratch test (not in HEADLESS_TESTS). */
#include <stdio.h>
#include "vga_emu.h"

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

int main(void)
{
    if (!vga_init("zoom_test")) { printf("FAIL - vga_init\n"); return 1; }

    /* default state: 80x25 grid on 640x400, zoom 1 */
    CHECK(vga_get_zoom() == 1, "initial zoom is 1");
    CHECK(g_vga_renderer->vga_state.width == 80, "initial cols 80");
    CHECK(g_vga_renderer->render_scale == 1, "initial render_scale 1");

    /* zoom 2: grid dims stay 80x25 (no window -> no resize event),
       render_scale must become 2 and letterbox must center the
       80*8*2 x 25*16*2 = 1280x800 grid... on a 640x400 screen the
       base scale clamps to 1, so render_scale = 1*2 = 2 and the grid
       overflows (clipped) — expected without a real window resize. */
    CHECK(vga_set_zoom(2), "set zoom 2 accepted");
    CHECK(vga_get_zoom() == 2, "zoom reads back 2");
    CHECK(g_vga_renderer->render_scale == 2, "render_scale doubled to 2");
    CHECK(g_vga_renderer->vga_state.width == 80, "cols unchanged at 80");
    CHECK(g_vga_renderer->vga_state.height == 25, "rows unchanged at 25");

    /* metrics consistency: grid pixel extent = cols*8*render_scale;
       ox centers it (may go negative when grid exceeds screen) */
    {
        int gw = g_vga_renderer->vga_state.width * 8 * g_vga_renderer->render_scale;
        int gh = g_vga_renderer->vga_state.height * 16 * g_vga_renderer->render_scale;
        CHECK(g_vga_renderer->render_ox == (640 - gw) / 2, "ox centers grid");
        CHECK(g_vga_renderer->render_oy == (400 - gh) / 2, "oy centers grid");
    }

    /* invalid values rejected */
    CHECK(!vga_set_zoom(0), "zoom 0 rejected");
    CHECK(!vga_set_zoom(-3), "negative zoom rejected");
    CHECK(vga_get_zoom() == 2, "zoom unchanged after rejects");

    /* back to 1 */
    CHECK(vga_set_zoom(1), "set zoom 1 accepted");
    CHECK(g_vga_renderer->render_scale == 1, "render_scale back to 1");

    /* zoom 3 sanity */
    CHECK(vga_set_zoom(3), "set zoom 3 accepted");
    CHECK(g_vga_renderer->render_scale == 3, "render_scale 3");
    CHECK(g_vga_renderer->vga_state.width == 80, "cols still 80 at zoom 3");

    /* cell size: headless (no window) sets the grid directly and
       clamps below the 80x25 minimum */
    CHECK(vga_set_cell_size(100, 30), "set cell size 100x30");
    CHECK(g_vga_renderer->vga_state.width == 100, "cols now 100");
    CHECK(g_vga_renderer->vga_state.height == 30, "rows now 30");
    CHECK(vga_set_cell_size(10, 5), "set cell size 10x5 accepted");
    CHECK(g_vga_renderer->vga_state.width == 80, "cols clamped to 80");
    CHECK(g_vga_renderer->vga_state.height == 25, "rows clamped to 25");

    vga_shutdown();
    if (fails) { printf("%d FAILURES\n", fails); return 1; }
    printf("all zoom tests passed\n");
    return 0;
}
