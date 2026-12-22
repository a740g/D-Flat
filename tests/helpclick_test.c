/* helpclick_test.c - reproduce "can't click anything" in a
   helpbox-style dialog: a dialog containing a TEXTBOX with
   VSCROLLBAR plus buttons, driven through real mouse events.
   Mirrors the HelpBox layout (text control + Close/Back/Prev/Next)
   without needing a loaded .hlp file. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define ID_TXT    DF_FIRST_APP_COMMAND
#define ID_CLOSE  (DF_FIRST_APP_COMMAND + 1)
#define ID_BACK   (DF_FIRST_APP_COMMAND + 2)
#define ID_PREV   (DF_FIRST_APP_COMMAND + 3)
#define ID_NEXT   (DF_FIRST_APP_COMMAND + 4)

static int CmdCount;
static int LastCmd;
static int ClickCount;

static int TextProbe(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == CLICK)
        ClickCount++;
    return df_help_text_proc(wnd, msg, p1, p2);
}

static int TestProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND && (int)p2 == 0)    {
        CmdCount++;
        LastCmd = (int)p1;
    }
    return df_dialog_wndproc(wnd, msg, p1, p2);
}

DIALOGBOX(HelpLikeDB)
    DB_TITLE("Test Help Topic", -1, -1, 16, 46)
    CONTROL(TEXTBOX, NULL,  2, 2, 10, 40, ID_TXT)
    CONTROL(BUTTON,  "  ~Close ", 4,  12, 1, 8, ID_CLOSE)
    CONTROL(BUTTON,  "  ~Back  ", 14, 12, 1, 8, ID_BACK)
    CONTROL(BUTTON,  "<< ~Prev ", 24, 12, 1, 8, ID_PREV)
    CONTROL(BUTTON,  " ~Next >>", 34, 12, 1, 8, ID_NEXT)
ENDDB

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

TEST help_dialog_clicks_after_scrollbar_drag(void)
{
    WINDOW app, txt;
    static char bigtext[8192];
    int i;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    bigtext[0] = '\0';
    for (i = 0; i < 60; i++) {
        char ln[64];
        sprintf(ln, "help text line %02d\n", i);
        strcat(bigtext, ln);
    }

    /* non-modal dialog: returns immediately, stays open */
    df_dial_dialog(app, &HelpLikeDB, false, TestProc);
    pump(3);

    txt = df_dial_control_window(&HelpLikeDB, ID_TXT);
    ASSERT(txt != NULL);
    df_msg_send(txt, SETTEXT, (PARAM)bigtext, 0);
    df_window_add_attrib(txt, VSCROLLBAR);
    df_msg_send(txt, BORDER, 0, 0);
    pump(2);

    /* sanity: plain click on Close works before any drag */
    {
        WINDOW b = df_dial_control_window(&HelpLikeDB, ID_CLOSE);
        int cx = (df_window_left(b) + df_window_right(b)) / 2;
        int cy = (df_window_top(b) + df_window_bottom(b)) / 2;
        int before = CmdCount;
        df_screen_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
        pump(1);
        df_screen_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
        pump(2);
        ASSERT_EQ(before + 1, CmdCount);
        ASSERT_EQ(ID_CLOSE, LastCmd);
    }

    /* reopen (Close sent CLOSE_WINDOW on the non-modal dialog) */
    df_dial_dialog(app, &HelpLikeDB, false, TestProc);
    pump(3);
    txt = df_dial_control_window(&HelpLikeDB, ID_TXT);
    ASSERT(txt != NULL);
    ASSERT(df_window_is_visible(txt));
    df_msg_send(txt, SETTEXT, (PARAM)bigtext, 0);
    df_window_add_attrib(txt, VSCROLLBAR);
    df_msg_send(txt, BORDER, 0, 0);
    /* probe the wndproc chain: a click on the text must produce
       a CLICK message (keyword activation depends on it) */
    txt->wndproc = TextProbe;
    pump(2);

    /* plain click on the help text: press consumed -> CLICK sent */
    {
        int cx = df_window_left(txt) + 5;
        int cy = df_window_top(txt) + 2;
        ClickCount = 0;
        df_screen_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
        pump(1);
        df_screen_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
        pump(2);
        ASSERT_EQ(1, ClickCount);
    }

    /* drag the scrollbar thumb beyond the track, release far
       outside the window */
    {
        int sbarx = df_window_left(txt) + df_window_width(txt) - 1;
        int thumby = df_window_top(txt) + txt->VScrollBox + 1;
        df_screen_test_mouse(1, (uint16_t)thumby, (uint16_t)sbarx);
        pump(1);
        ASSERT(df_textbox_state()->vsliding);
        df_screen_test_mouse(1, 0, 0);
        pump(2);
        ASSERT_EQ(1, txt->VScrollBox);
        df_screen_test_mouse(0, 0, 0);
        pump(2);
        ASSERT_FALSE(df_textbox_state()->vsliding);
    }

    /* click Close again - the reported failure */
    {
        WINDOW b = df_dial_control_window(&HelpLikeDB, ID_CLOSE);
        int before = CmdCount;
        ASSERT(b != NULL);
        {
            int cx = (df_window_left(b) + df_window_right(b)) / 2;
            int cy = (df_window_top(b) + df_window_bottom(b)) / 2;
            printf("clicking Close at (%d,%d)\n", cx, cy);
            df_screen_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
            pump(1);
            df_screen_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
            pump(3);
        }
        ASSERT_EQ(before + 1, CmdCount);
        ASSERT_EQ(ID_CLOSE, LastCmd);
    }

    usleep(100000);
    PASS();
}

SUITE(helpclick)
{
    RUN_TEST(help_dialog_clicks_after_scrollbar_drag);
}
