/* necorner_test.c - trace every df_video_putch to the NE corner cell of a
   YesNoBox-style dialog, to identify what writes (or fails to write)
   the top-right corner character. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>

/* We intercept by wrapping the test around df_msgbox_generic.
   Because df_msgbox_generic runs a modal loop, we need to hook into
   the dialog creation.  Instead we create the same dialog manually,
   pump a few messages, then read the NE corner cell directly. */


static WINDOW g_app;

static WINDOW make_msgbox(WINDOW app, uint16_t *necell)
{
    char *msg = "Exit Memopad?";
    int buttonct = 2;
    int mh = df_msgbox_height(msg);   /* 1 */
    int mw = df_msgbox_width(msg);    /* 14 */
    int bw = buttonct * 8 + buttonct + 2;  /* 20 */
    int ttlw = 2;
    df_msg_dialog()->dwnd.title = NULL;
    df_msg_dialog()->ctl[0].dwnd.h = mh;
    df_msg_dialog()->ctl[0].dwnd.w = df_max(df_max(mw, bw), ttlw);
    df_msg_dialog()->dwnd.h = df_msg_dialog()->ctl[0].dwnd.h + 6;
    df_msg_dialog()->dwnd.w = df_msg_dialog()->ctl[0].dwnd.w + 4;
    df_msg_dialog()->ctl[1].dwnd.x = (df_msg_dialog()->dwnd.w - 20) / 2;
    df_msg_dialog()->ctl[2].dwnd.x = df_msg_dialog()->ctl[1].dwnd.x + 10;
    df_msg_dialog()->ctl[2].Class  = BUTTON;
    df_msg_dialog()->ctl[1].dwnd.y = df_msg_dialog()->dwnd.h - 4;
    df_msg_dialog()->ctl[2].dwnd.y = df_msg_dialog()->dwnd.h - 4;
    df_msg_dialog()->ctl[0].itext  = msg;
    df_msg_dialog()->ctl[1].itext  = "  ~Yes  ";
    df_msg_dialog()->ctl[2].itext  = "  ~No   ";
    df_msg_dialog()->ctl[1].command = ID_OK;
    df_msg_dialog()->ctl[2].command = ID_CANCEL;
    df_msg_dialog()->ctl[1].isetting = ON;
    df_msg_dialog()->ctl[2].isetting = ON;

    int dlgh = df_msg_dialog()->dwnd.h;
    int dlgw = df_msg_dialog()->dwnd.w;
    int dlgy = (df_screen_get_height() - dlgh) / 2;
    int dlgx = (df_screen_get_width()  - dlgw) / 2;

    printf("dialog: pos=(%d,%d) size=(%d wide x %d tall)\n",
           dlgx, dlgy, dlgw, dlgh);
    printf("NE corner should be at screen (%d, %d)\n",
           dlgx + dlgw - 1, dlgy);

    WINDOW dlg = df_window_create(MESSAGEBOX, NULL,
                              dlgx, dlgy, dlgh, dlgw,
                              df_msg_dialog(), app, df_msgbox_yesno_proc,
                              VISIBLE | SHADOW | HASBORDER |
                              NOCLIP | MOVEABLE | CONTROLBOX);
    if (dlg == NULL) return NULL;
    /* df_msgbox_yesno_proc CREATE_WINDOW clears CONTROLBOX and sets class */
    printf("--- Before SHOW_WINDOW ---\n");
    int ne_col2 = df_window_left(dlg) + df_window_width(dlg) - 1;
    int ne_row2 = df_window_top(dlg);
    {
        uint16_t c0 = df_screen_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE before show: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    df_msg_send(dlg, SHOW_WINDOW, 0, 0);
    {
        uint16_t c0 = df_screen_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after SHOW_WINDOW: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    df_msg_dispatch();
    {
        uint16_t c0 = df_screen_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after dispatch 1: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    df_msg_dispatch();
    {
        uint16_t c0 = df_screen_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after dispatch 2: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
        /* the border paint itself must produce the corner glyph;
           without the TopLine clamp a stale line-buffer byte
           overwrites it (usually a space) */
        *necell = c0;
    }

    return dlg;
}

TEST ne_corner_box_drawing_char(void)
{
    WINDOW dlg;
    uint16_t necell = 0;
    int ne_col, ne_row;
    uint16_t cell, shcell, lncell;
    unsigned char ch, att;

    ASSERT(testenv_init());

    g_app = testenv_app();
    ASSERT(g_app != NULL);

    df_msg_dispatch();

    dlg = make_msgbox(g_app, &necell);
    ASSERT(dlg != NULL);

    ne_col = df_window_left(dlg) + df_window_width(dlg) - 1;
    ne_row = df_window_top(dlg);

    printf("app visible=%d  dlg visible=%d\n",
           df_window_is_visible(g_app), df_window_is_visible(dlg));
    printf("app rect: lf=%d tp=%d rt=%d bt=%d\n",
           df_window_left(g_app), df_window_top(g_app), df_window_right(g_app), df_window_bottom(g_app));
    printf("dlg rect: lf=%d tp=%d rt=%d bt=%d  wd=%d ht=%d\n",
           df_window_left(dlg), df_window_top(dlg), df_window_right(dlg), df_window_bottom(dlg),
           df_window_width(dlg), df_window_height(dlg));

    ASSERT((necell & 0xFF) != ' ');

    printf("df_video_putch test at NE corner:\n");
    df_video_state()->foreground = WHITE; df_video_state()->background = RED;
    df_video_putch(dlg, 0xBB, df_window_width(dlg)-1, 0);
    {
        uint16_t c2 = df_screen_read_char((uint16_t)ne_row, (uint16_t)ne_col);
        printf("after df_video_putch: char=0x%02X (%d) attr=0x%02X\n",
               c2 & 0xFF, c2 & 0xFF, (c2 >> 8) & 0xFF);
    }

    cell = df_screen_read_char((uint16_t)ne_row, (uint16_t)ne_col);
    ch  = cell & 0xFF;
    att = (cell >> 8) & 0xFF;

    printf("NE corner cell: char=0x%02X (%d '%c') attr=0x%02X\n",
           ch, ch, (ch >= 32 && ch < 127) ? ch : '?', att);

    /* NE = 0xBF=191 (unfocused) or FOCUS_NE = 0xBB=187 (focused) */
    ASSERT(ch == 0xBF || ch == 0xBB);

    /* Also read the cell one to its right (shadow col 0) */
    shcell = df_screen_read_char((uint16_t)ne_row, (uint16_t)(ne_col+1));
    printf("Shadow col cell: char=0x%02X (%d) attr=0x%02X\n",
           shcell & 0xFF, shcell & 0xFF, (shcell >> 8) & 0xFF);

    /* Read the cell one to the left of NE (last dash of top line) */
    lncell = df_screen_read_char((uint16_t)ne_row, (uint16_t)(ne_col-1));
    printf("Last dash cell:  char=0x%02X (%d) attr=0x%02X\n",
           lncell & 0xFF, lncell & 0xFF, (lncell >> 8) & 0xFF);

    df_msg_dialog()->ctl[2].Class = 0;

    PASS();
}

SUITE(necorner)
{
    RUN_TEST(ne_corner_box_drawing_char);
}
