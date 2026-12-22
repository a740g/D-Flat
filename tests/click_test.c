/* click_test.c - headless verification of the centralized click
   model: a CLICK is synthesized only when the press and release
   land inside the same window, and controls activate on CLICK
   rather than on press. Drives real LEFT_BUTTON/BUTTON_RELEASED
   events through collect_events via df_screen_test_mouse. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <unistd.h>

#define ID_BTN   DF_FIRST_APP_COMMAND
#define ID_CHK   (DF_FIRST_APP_COMMAND + 1)

static int CmdCount;
static int LastCmd;

static int ClickProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND && (int)p1 >= DF_FIRST_APP_COMMAND &&
            (int)p2 == 0)    {
        CmdCount++;
        LastCmd = (int)p1;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

DIALOGBOX(ClickDlg)
    DB_TITLE("Click Test", 4, 2, 12, 34)
    CONTROL(BUTTON,   "OK",   2, 2, 1, 10, ID_BTN)
    CONTROL(CHECKBOX, "Check",2, 4, 1, 10, ID_CHK)
ENDDB

static WINDOW ControlWin(int cmd)
{
    return df_dial_control_window(&ClickDlg, cmd);
}

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

/* press at the center of w, then release at (rx,ry) */
static void clickat(WINDOW w, int rx, int ry)
{
    int cx = (df_window_left(w) + df_window_right(w)) / 2;
    int cy = (df_window_top(w) + df_window_bottom(w)) / 2;
    df_screen_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
    pump(1);
    df_screen_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
    if (rx >= 0)
        df_screen_test_mouse(0, (uint16_t)ry, (uint16_t)rx);
    pump(2);
}

/* press at center of w and release at the same spot */
static void clickin(WINDOW w)
{
    clickat(w, -1, -1);
}

/* press at center of w, drag to (rx,ry) while held, release there */
static void clickdrag(WINDOW w, int rx, int ry)
{
    int cx = (df_window_left(w) + df_window_right(w)) / 2;
    int cy = (df_window_top(w) + df_window_bottom(w)) / 2;
    df_screen_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
    pump(1);
    df_screen_test_mouse(1, (uint16_t)ry, (uint16_t)rx);
    pump(1);
    df_screen_test_mouse(0, (uint16_t)ry, (uint16_t)rx);
    pump(2);
}

/* count shading cells (chars >= 128) and label letters on w's row
   plus the given row offset (0 = face row, 1 = shadow row);
   *col receives the screen column of the first label letter */
static void facecells(WINDOW w, int rowoff, int *blk, int *lbl,
                      int *col)
{
    int r = df_window_top(w) + rowoff, c;
    *blk = *lbl = 0;
    *col = -1;
    for (c = df_window_left(w); c <= df_window_right(w) + 1; c++)    {
        unsigned ch = df_screen_read_char((uint16_t)r, (uint16_t)c) & 0xFF;
        if (ch >= 128)
            (*blk)++;
        else if (ch == 'O' || ch == 'K')    {
            (*lbl)++;
            if (*col < 0)
                *col = c;
        }
    }
}

static WINDOW mkwin(WINDOW app, const char *t)
{
    return df_window_create(NORMAL, t,
                        2, 12, 8, 30,
                        NULL, app, NULL,
                        SHADOW | MINMAXBOX | HASTITLEBAR |
                        MOVEABLE | HASBORDER | VISIBLE);
}

TEST click_model_button_and_checkbox(void)
{
    WINDOW app, btn, chk, doc;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);

    /* ---------- modeless dialog with BUTTON + CHECKBOX -------- */
    df_dial_dialog(app, &ClickDlg, false, ClickProc);
    pump(3);
    btn = ControlWin(ID_BTN);
    chk = ControlWin(ID_CHK);
    ASSERT(btn != NULL);
    ASSERT_EQ(BUTTON, df_window_class(btn));
    ASSERT(chk != NULL);
    ASSERT_EQ(CHECKBOX, df_window_class(chk));
    CmdCount = 0;   /* ignore any command posted during dialog setup */

    /* ---------- press + release inside: CLICK fires ----------- */
    clickin(btn);
    ASSERT_EQ(1, CmdCount);
    ASSERT_EQ(ID_BTN, LastCmd);

    /* wait out the double-click window before the next same-spot
       click (a too-fast second click is a DOUBLE_CLICK, not a
       fresh press) */
    usleep(300000);

    /* ---------- press inside, release outside: no CLICK ------- */
    {
        int ox = df_window_left(btn) - 1;
        if (ox < 1) ox = df_window_right(btn) + 1;
        clickat(btn, ox, (df_window_top(btn) + df_window_bottom(btn)) / 2);
    }
    ASSERT_EQ(1, CmdCount);

    usleep(300000);

    /* ---------- press inside, drag outside, release: no CLICK - */
    clickdrag(btn, df_window_left(btn) - 1 < 1 ? df_window_right(btn) + 1
                                      : df_window_left(btn) - 1,
                   (df_window_top(btn) + df_window_bottom(btn)) / 2);
    ASSERT_EQ(1, CmdCount);

    usleep(300000);

    /* ---------- pressed face follows the hover while held ------ */
    {
        int bx = (df_window_left(btn) + df_window_right(btn)) / 2;
        int by = (df_window_top(btn) + df_window_bottom(btn)) / 2;
        int ox = df_window_left(btn) - 1;
        int blk, lbl, col, upcol;
        if (ox < 1) ox = df_window_right(btn) + 1;

        /* up-state baseline: label on the face row, shadow below
           (the right shadow column at GetRight+1 counts as shading) */
        facecells(btn, 0, &blk, &lbl, &upcol);
        ASSERT(lbl >= 2);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT(blk > 0);

        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        ASSERT(lbl >= 2);
        ASSERT_EQ(0, blk);
        ASSERT_EQ(upcol + 1, col);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT_EQ(0, blk);
        ASSERT_EQ(0, lbl);
        ASSERT_EQ(' ',
                  df_screen_read_char((uint16_t)df_window_top(btn),
                                (uint16_t)df_window_left(btn)) & 0xFF);

        /* drag off while still holding: up face, no command yet */
        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)ox);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        ASSERT(lbl >= 2);
        ASSERT_EQ(upcol, col);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT(blk > 0);
        ASSERT_EQ(1, CmdCount);

        /* drag back on while still holding: pressed face again */
        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        ASSERT(lbl >= 2);
        ASSERT_EQ(upcol + 1, col);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT_EQ(0, blk);
        ASSERT_EQ(0, lbl);

        /* release outside: stays up, no command */
        df_screen_test_mouse(0, (uint16_t)by, (uint16_t)ox);
        pump(2);
        facecells(btn, 0, &blk, &lbl, &col);
        ASSERT(lbl >= 2);
        ASSERT_EQ(upcol, col);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT(blk > 0);
        ASSERT_EQ(1, CmdCount);
    }

    usleep(300000);

    /* ---------- disabled button: press shows no feedback ------ */
    {
        int bx = (df_window_left(btn) + df_window_right(btn)) / 2;
        int by = (df_window_top(btn) + df_window_bottom(btn)) / 2;
        int blk, lbl, col, upcol;

        df_dial_control_setting(&ClickDlg, ID_BTN, BUTTON, OFF);
        pump(1);
        ASSERT(btn->ct != NULL);
        ASSERT_EQ(OFF, btn->ct->setting);
        facecells(btn, 0, &blk, &lbl, &upcol);

        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        ASSERT_EQ(upcol, col);
        facecells(btn, 1, &blk, &lbl, &col);
        ASSERT(blk > 0);

        df_screen_test_mouse(0, (uint16_t)by, (uint16_t)bx);
        pump(2);
        ASSERT_EQ(1, CmdCount);

        /* focus must not land on the disabled button either */
        df_msg_send(chk, SETFOCUS, true, 0);
        pump(1);
        ASSERT_EQ(chk, df_window_state()->focus);
        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        df_screen_test_mouse(0, (uint16_t)by, (uint16_t)bx);
        pump(2);
        ASSERT_EQ(chk, df_window_state()->focus);

        df_dial_control_setting(&ClickDlg, ID_BTN, BUTTON, ON);
        pump(1);
        ASSERT(btn->ct != NULL);
        ASSERT_EQ(ON, btn->ct->setting);

        /* a focused button that becomes disabled loses focus */
        df_msg_send(btn, SETFOCUS, true, 0);
        pump(1);
        ASSERT_EQ(btn, df_window_state()->focus);
        df_dial_control_setting(&ClickDlg, ID_BTN, BUTTON, OFF);
        pump(1);
        ASSERT(df_window_state()->focus != btn);
        ASSERT_EQ(chk, df_window_state()->focus);
        df_dial_control_setting(&ClickDlg, ID_BTN, BUTTON, ON);
        pump(1);
    }

    usleep(300000);

    /* ---------- checkbox toggles on CLICK, not on press ------- */
    ASSERT(chk->ct != NULL);
    ASSERT_EQ(OFF, chk->ct->setting);
    clickin(chk);
    ASSERT(chk->ct != NULL);
    ASSERT_EQ(ON, chk->ct->setting);

    usleep(300000);

    /* press inside / release outside: no toggle */
    {
        int ox = df_window_left(chk) - 1;
        if (ox < 1) ox = df_window_right(chk) + 1;
        clickat(chk, ox, (df_window_top(chk) + df_window_bottom(chk)) / 2);
    }
    ASSERT(chk->ct != NULL);
    ASSERT_EQ(ON, chk->ct->setting);

    /* ---------- titlebar minimize box: CLICK, not press ------- */
    doc = mkwin(app, "doc");
    ASSERT(doc != NULL);
    {
        int mx = df_window_left(doc) + df_window_width(doc) - 3;
        int my = df_window_top(doc);
        int ox = df_window_left(doc) + 1;
        int oy = df_window_bottom(doc) + 2;

        /* press on the minimize box, release outside: nothing */
        df_screen_test_mouse(1, (uint16_t)my, (uint16_t)mx);
        pump(1);
        df_screen_test_mouse(0, (uint16_t)oy, (uint16_t)ox);
        pump(2);
        ASSERT_EQ(ISRESTORED, doc->condition);

        usleep(300000);

        /* press on the minimize box, release inside: minimizes */
        df_screen_test_mouse(1, (uint16_t)my, (uint16_t)mx);
        pump(1);
        df_screen_test_mouse(0, (uint16_t)my, (uint16_t)mx);
        pump(2);
        ASSERT_EQ(ISMINIMIZED, doc->condition);

        df_msg_send(doc, RESTORE, 0, 0);
        pump(1);
    }

    /* ---------- drag from button onto a titlebar: no move ---- */
    /* press on the button, drag across a normal window's titlebar
       while still holding, then release: the titlebar must not see
       a fresh press (no df_window_state()->moving, no CLICK anywhere) */
    {
        RECT before = df_window_rect(doc);
        int tx = df_window_left(doc) + 5;
        int ty = df_window_top(doc);
        int bx = (df_window_left(btn) + df_window_right(btn)) / 2;
        int by = (df_window_top(btn) + df_window_bottom(btn)) / 2;

        df_screen_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        df_screen_test_mouse(1, (uint16_t)ty, (uint16_t)tx);
        pump(1);
        ASSERT_FALSE(df_window_state()->moving);
        df_screen_test_mouse(0, (uint16_t)ty, (uint16_t)tx);
        pump(2);
        ASSERT_EQ(before.lf, df_window_rect(doc).lf);
        ASSERT_EQ(before.tp, df_window_rect(doc).tp);
        ASSERT_EQ(1, CmdCount);
    }

    PASS();
}

SUITE(click)
{
    RUN_TEST(click_model_button_and_checkbox);
}
