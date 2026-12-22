/* scrollbox_test.c - scrollbar thumb drags must stay inside the
   track. MOUSE_TRAVEL clamps the reported cursor position to the
   scrollbar column/row band, so the thumb cannot be yanked over
   the arrow buttons or off the end of the track. Drives real
   mouse events through collect_events via df_screen_test_mouse. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

static uint16_t cell_at(int row, int col)
{
    return df_screen_read_char((uint16_t)row, (uint16_t)col);
}

TEST scrollbar_thumb_drags_stay_in_track(void)
{
    WINDOW app, tb;
    static char text[8192];
    int i;
    int sbarx, hbar_y, thumb_y, thumb_x;
    uint16_t upcell, dncell, lfcell, rtcell;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    /* 14x40 bordered textbox: client 12x38, plenty of text both ways */
    tb = df_window_create(TEXTBOX, NULL, 5, 4, 14, 40,
                      NULL, app, NULL,
                      VISIBLE | HASBORDER | VSCROLLBAR | HSCROLLBAR);
    ASSERT(tb != NULL);

    text[0] = '\0';
    for (i = 0; i < 60; i++) {
        char ln[64];
        sprintf(ln, "text line %02d\n", i);
        strcat(text, ln);
    }
    strcat(text, "a-very-wide-line-that-needs-horizontal-scrolling-0123456789abcdefghijklmnopqrstuvwxyz\n");
    df_msg_send(tb, SETTEXT, (PARAM)text, 0);
    pump(3);

    ASSERT(tb->wlines > df_window_client_height(tb));
    ASSERT(tb->textwidth > df_window_client_width(tb));

    sbarx  = df_window_left(tb) + df_window_width(tb) - 1;
    hbar_y = df_window_top(tb) + df_window_height(tb) - 1;

    /* ---------- vertical thumb drag ---------- */
    thumb_y = df_window_top(tb) + tb->VScrollBox + 1;
    upcell  = cell_at(df_window_top(tb) + 1, sbarx);   /* up arrow cell */
    dncell  = cell_at(df_window_top(tb) + df_window_client_height(tb), sbarx);

    df_screen_test_mouse(1, (uint16_t)thumb_y, (uint16_t)sbarx);
    pump(1);
    ASSERT(df_textbox_state()->vsliding);

    /* a mid-track thumb position maps to the proportional line,
       not a coarse tick jump */
    {
        int k = df_window_client_height(tb)/2;
        int denom = df_window_client_height(tb)-3;
        int pagelen = tb->wlines - df_window_client_height(tb);
        int expect = denom > 0 ?
            ((k-1)*pagelen + denom/2)/denom : 0;
        df_screen_test_mouse(1, (uint16_t)(df_window_top(tb)+k+1),
                       (uint16_t)sbarx);
        pump(2);
        ASSERT_EQ(k, tb->VScrollBox);
        ASSERT_EQ(expect, tb->wtop);
    }

    /* yank far above the window: reported y clamps to track top */
    df_screen_test_mouse(1, 0, (uint16_t)sbarx);
    pump(2);
    ASSERT_EQ(1, tb->VScrollBox);
    ASSERT_EQ(upcell, cell_at(df_window_top(tb) + 1, sbarx));

    /* yank far below: clamps to track bottom */
    df_screen_test_mouse(1, 24, (uint16_t)sbarx);
    pump(2);
    ASSERT_EQ(df_window_client_height(tb) - 2, tb->VScrollBox);
    ASSERT_EQ(dncell, cell_at(df_window_top(tb) + df_window_client_height(tb), sbarx));

    /* the content must scroll live with the thumb, before release */
    ASSERT_EQ(tb->wlines - df_window_client_height(tb), tb->wtop);
    ASSERT_EQ((unsigned char)df_window_text_line(tb, tb->wtop)[10],
              cell_at(df_window_top(tb) + 1, df_window_left(tb) + 11) & 0xFF);

    df_screen_test_mouse(0, 24, (uint16_t)sbarx);
    pump(2);
    ASSERT_FALSE(df_textbox_state()->vsliding);

    /* ---------- horizontal thumb drag ---------- */
    thumb_x = df_window_left(tb) + tb->HScrollBox + 1;
    lfcell  = cell_at(hbar_y, df_window_left(tb) + 1);
    rtcell  = cell_at(hbar_y, df_window_left(tb) + df_window_width(tb) - 2);

    df_screen_test_mouse(1, (uint16_t)hbar_y, (uint16_t)thumb_x);
    pump(1);
    ASSERT(df_textbox_state()->hsliding);

    /* mid-track horizontal position maps proportionally too */
    {
        int k = df_window_client_width(tb)/2;
        int denom = df_window_client_width(tb)-3;
        int pagewidth = tb->textwidth - df_window_client_width(tb);
        int expect = denom > 0 ?
            ((k-1)*pagewidth + denom/2)/denom : 0;
        df_screen_test_mouse(1, (uint16_t)hbar_y,
                       (uint16_t)(df_window_left(tb)+k+1));
        pump(2);
        ASSERT_EQ(k, tb->HScrollBox);
        ASSERT_EQ(expect, tb->wleft);
    }

    df_screen_test_mouse(1, (uint16_t)hbar_y, 0);
    pump(2);
    ASSERT_EQ(1, tb->HScrollBox);
    ASSERT_EQ(lfcell, cell_at(hbar_y, df_window_left(tb) + 1));

    df_screen_test_mouse(1, (uint16_t)hbar_y, 79);
    pump(2);
    ASSERT_EQ(df_window_client_width(tb) - 2, tb->HScrollBox);
    ASSERT_EQ(rtcell, cell_at(hbar_y, df_window_left(tb) + df_window_width(tb) - 2));
    ASSERT_EQ(tb->textwidth - df_window_client_width(tb), tb->wleft);

    df_screen_test_mouse(0, (uint16_t)hbar_y, 79);
    pump(2);
    ASSERT_FALSE(df_textbox_state()->hsliding);

    usleep(100000);
    PASS();
}

SUITE(scrollbox)
{
    RUN_TEST(scrollbar_thumb_drags_stay_in_track);
}
