/* color_test.c - verifies the 16+16 text color path: the cell
   attribute byte carries fg in bits 0-3 and bg in bits 4-7, so
   df_video_state()->background indices 8-15 (previously masked to 3 bits by the
   renderers) round-trip through the video layer intact. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include "video.h"

#define ROW 10
#define COL 20

/* df_video_put_char/df_video_get_char round-trip for attributes whose
   df_video_state()->background index is >= 8 (bit 7 of the attribute byte set) */
TEST color_attr_bg_high_nibble(void) {
    unsigned int v;
    int attr;

    ASSERT(testenv_init());

    /* WHITE on DARKGRAY: attr = 15 | (8 << 4) = 0x8F */
    attr = df_video_color(WHITE, DARKGRAY);
    ASSERT_EQ(0x8F, attr & 0xFF);
    df_video_put_char(COL, ROW, 'Q' | (attr << 8));
    v = df_video_get_char(COL, ROW);
    ASSERT_EQ('Q', v & 0xFF);
    ASSERT_EQ(attr, (int)((v >> 8) & 0xFF));

    /* extreme nibbles: fg=15, bg=15 -> attr 0xFF */
    attr = df_video_color(WHITE, WHITE);
    ASSERT_EQ(0xFF, attr & 0xFF);
    df_video_put_char(COL, ROW + 1, 'Z' | (attr << 8));
    v = df_video_get_char(COL, ROW + 1);
    ASSERT_EQ('Z', v & 0xFF);
    ASSERT_EQ(0xFF, (v >> 8) & 0xFF);

    /* low bg still works: fg=BLACK on LIGHTGRAY -> attr 0x70 */
    attr = df_video_color(BLACK, LIGHTGRAY);
    ASSERT_EQ(0x70, attr & 0xFF);
    df_video_put_char(COL, ROW + 2, 'L' | (attr << 8));
    v = df_video_get_char(COL, ROW + 2);
    ASSERT_EQ('L', v & 0xFF);
    ASSERT_EQ(0x70, (v >> 8) & 0xFF);

    PASS();
}

/* df_video_puts CHANGECOLOR/RESETCOLOR escapes must accept bg >= 8 and
   leave the expected attribute byte in the cells */
TEST color_changecolor_bg8(void) {
    WINDOW app, wnd;
    char s[32];
    int i;
    unsigned int v;

    ASSERT(testenv_init());
    app = testenv_app();
    ASSERT(app != NULL);

    /* borderless window so client coords == screen coords */
    wnd = df_window_create(NORMAL, "colortest", 5, 5, 3, 30, NULL, app, NULL, VISIBLE);
    ASSERT(wnd != NULL);
    testenv_pump(2);

    /* "AB" <chg WHITE on DARKGRAY> "CD" <reset> "EF" */
    i = 0;
    s[i++] = 'A';
    s[i++] = 'B';
    s[i++] = CHANGECOLOR;
    s[i++] = (char)(WHITE | 0x80);
    s[i++] = (char)(DARKGRAY | 0x80);
    s[i++] = 'C';
    s[i++] = 'D';
    s[i++] = RESETCOLOR;
    s[i++] = 'E';
    s[i++] = 'F';
    s[i] = '\0';

    df_video_state()->foreground = WHITE;
    df_video_state()->background = LIGHTGRAY;
    df_video_puts(wnd, s, 0, 0);

    /* A,B carry the default colors */
    v = df_screen_read_char(5, 5);
    ASSERT_EQ('A', v & 0xFF);
    ASSERT_EQ(df_video_color(WHITE, LIGHTGRAY), (int)((v >> 8) & 0xFF));

    /* C,D carry WHITE on DARKGRAY (bg index 8 -> attr 0x8F) */
    v = df_screen_read_char(5, 7);
    ASSERT_EQ('C', v & 0xFF);
    ASSERT_EQ(0x8F, (v >> 8) & 0xFF);
    v = df_screen_read_char(5, 8);
    ASSERT_EQ('D', v & 0xFF);
    ASSERT_EQ(0x8F, (v >> 8) & 0xFF);

    /* E,F are back to the default colors after RESETCOLOR */
    v = df_screen_read_char(5, 9);
    ASSERT_EQ('E', v & 0xFF);
    ASSERT_EQ(df_video_color(WHITE, LIGHTGRAY), (int)((v >> 8) & 0xFF));

    df_msg_send(wnd, CLOSE_WINDOW, 0, 0);
    testenv_pump(2);

    PASS();
}

/* df_screen_set_palette_color updates the entry df_screen_palette_rgb reports;
   out-of-range indices are ignored */
TEST color_set_palette_entry(void) {
    uint8_t pal[16][3];
    uint8_t orig[3];

    ASSERT(testenv_init());

    df_screen_palette_rgb(pal);
    orig[0] = pal[4][0];
    orig[1] = pal[4][1];
    orig[2] = pal[4][2];

    df_screen_set_palette_color(4, 1, 2, 3);
    df_screen_palette_rgb(pal);
    ASSERT_EQ(1, pal[4][0]);
    ASSERT_EQ(2, pal[4][1]);
    ASSERT_EQ(3, pal[4][2]);

    /* restore the CGA red for later suites */
    df_screen_set_palette_color(4, orig[0], orig[1], orig[2]);

    /* out-of-range indices are ignored */
    df_screen_set_palette_color(-1, 9, 9, 9);
    df_screen_set_palette_color(16, 9, 9, 9);
    df_screen_palette_rgb(pal);
    ASSERT_EQ(orig[0], pal[4][0]);

    PASS();
}

SUITE(colors) {
    RUN_TEST(color_attr_bg_high_nibble);
    RUN_TEST(color_changecolor_bg8);
    RUN_TEST(color_set_palette_entry);
}
