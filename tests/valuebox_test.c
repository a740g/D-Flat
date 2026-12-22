/* valuebox_test.c - headless verification of the VALUEBOX class:
   VALUERANGE constraints, Up/Dn/PgUp/PgDn stepping, numeric character
   filtering, clamping, and the dialog-level value helpers. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>

#define ID_VAL    100
#define ID_VAL2   101

static WINDOW dlgwnd;

static int ValProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == CREATE_WINDOW)
        dlgwnd = wnd;
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

DIALOGBOX(ValDlg)
    DB_TITLE("Value Test", 4, 2, 10, 30)
    CONTROL(VALUEBOX, NULL, 2, 2, 1, 12, ID_VAL)
    CONTROL(VALUEBOX, NULL, 2, 4, 1, 12, ID_VAL2)
    CONTROL(BUTTON,   Ok,  16, 6, 1,  8, ID_OK)
ENDDB

static WINDOW ControlWin(int cmd)
{
    return df_dial_control_window(&ValDlg, cmd);
}

static bool TextIs(WINDOW wnd, const char *expect)
{
    /* the edit buffer stores edited lines newline-terminated while
       SETTEXT keeps raw text; compare up to the first newline */
    size_t n;
    if (wnd->text == NULL)
        return false;
    n = strcspn(wnd->text, "\n");
    return strlen(expect) == n && strncmp(wnd->text, expect, n) == 0;
}

TEST valuebox_constraints_and_stepping(void)
{
    WINDOW app, cwnd, cwnd2, standalone;
    VALUERANGE range, got;
    double v;
    int i;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);

    /* ---------- dialog with two VALUEBOX controls ---------- */
    df_dial_dialog(app, &ValDlg, false, ValProc);
    for (i = 0; i < 3; i++)
        df_msg_dispatch();

    ASSERT(dlgwnd != NULL);
    cwnd  = ControlWin(ID_VAL);
    cwnd2 = ControlWin(ID_VAL2);
    ASSERT(cwnd != NULL);
    ASSERT_EQ(VALUEBOX, df_window_class(cwnd));
    ASSERT(cwnd2 != NULL);

    /* ---------- unconstrained valuebox = plain editbox ----- */
    df_msg_send(cwnd2, SETTEXT, (PARAM) "3.25", 0);
    ASSERT(TextIs(cwnd2, "3.25"));
    ASSERT(df_valuebox_get_window_value(cwnd2, &v));
    ASSERT_EQ_FMT(3.25, v, "%g");
    df_msg_send(cwnd2, KEYBOARD, 'a', 0);
    ASSERT(cwnd2->text != NULL && strchr(cwnd2->text, 'a') != NULL);
    ASSERT(!df_valuebox_get_window_value(cwnd2, &v));

    /* ---------- constrained integer valuebox ---------------- */
    range.Min = 0; range.Max = 100; range.Step = 5; range.Integer = true;
    df_dial_put_range(dlgwnd, ID_VAL, &range);
    ASSERT(df_dial_get_range(dlgwnd, ID_VAL, &got));
    ASSERT_EQ(0, got.Min);
    ASSERT_EQ(100, got.Max);
    ASSERT_EQ(5, got.Step);
    ASSERT(got.Integer);

    df_dial_put_value(dlgwnd, ID_VAL, 50);
    ASSERT(TextIs(cwnd, "50"));
    ASSERT(df_dial_get_value(dlgwnd, ID_VAL, &v));
    ASSERT_EQ_FMT(50.0, v, "%g");

    /* stepping keys */
    df_msg_send(cwnd, KEYBOARD, UP, 0);
    ASSERT(TextIs(cwnd, "55"));
    df_msg_send(cwnd, KEYBOARD, DN, 0);
    ASSERT(TextIs(cwnd, "50"));
    df_msg_send(cwnd, KEYBOARD, PGUP, 0);
    ASSERT(TextIs(cwnd, "100"));
    df_msg_send(cwnd, KEYBOARD, PGDN, 0);
    ASSERT(TextIs(cwnd, "0"));
    for (i = 0; i < 25; i++)
        df_msg_send(cwnd, KEYBOARD, DN, 0);
    ASSERT(TextIs(cwnd, "0"));

    /* character filtering: letters and '.' rejected, digits ok */
    df_msg_send(cwnd, KEYBOARD, 'a', 0);
    ASSERT(TextIs(cwnd, "0"));
    df_msg_send(cwnd, KEYBOARD, '.', 0);
    ASSERT(TextIs(cwnd, "0"));
    df_msg_send(cwnd, KEYBOARD, '7', 0);
    ASSERT(TextIs(cwnd, "07"));

    /* Ctrl/Alt + Up must not step (passes to editbox instead) */
    df_msg_send(cwnd, KEYBOARD, UP, CTRLKEY);
    ASSERT(TextIs(cwnd, "07"));

    /* clamping on programmatic set */
    df_dial_put_value(dlgwnd, ID_VAL, 999);
    ASSERT(TextIs(cwnd, "100"));
    df_dial_put_value(dlgwnd, ID_VAL, -5);
    ASSERT(TextIs(cwnd, "0"));

    /* validation on dialog OK path (in-range only; out-of-range
       would raise a modal MessageBox which cannot run headless) */
    ASSERT(df_dial_check_value(dlgwnd, ID_VAL));

    /* ---------- double-valued range -------------------------- */
    {
        VALUERANGE dr = { -1.5, 2.5, 0.5, false };
        df_dial_put_range(dlgwnd, ID_VAL, &dr);
        df_dial_put_value(dlgwnd, ID_VAL, 1.0);
        df_msg_send(cwnd, KEYBOARD, UP, 0);
        ASSERT(TextIs(cwnd, "1.5"));
        df_msg_send(cwnd, KEYBOARD, 'e', 0);
        ASSERT(cwnd->text != NULL && strchr(cwnd->text, 'e') != NULL);
        df_dial_put_value(dlgwnd, ID_VAL, 1.0);
        df_msg_send(cwnd, KEYBOARD, '.', 0);
        ASSERT(df_dial_get_value(dlgwnd, ID_VAL, &v));
        ASSERT_EQ_FMT(1.0, v, "%g");
    }

    /* ---------- standalone VALUEBOX window ------------------- */
    standalone = df_window_create(VALUEBOX, "standalone",
                              5, 5, 1, 12,
                              NULL, app, NULL,
                              SHADOW | VISIBLE);
    ASSERT(standalone != NULL);
    {
        VALUERANGE sr = { 10, 20, 1, true };
        df_valuebox_set_range(standalone, &sr);
        df_valuebox_set_window_value(standalone, 15);
        df_msg_send(standalone, KEYBOARD, UP, 0);
        ASSERT(TextIs(standalone, "16"));
        df_msg_send(standalone, KEYBOARD, PGDN, 0);
        ASSERT(TextIs(standalone, "10"));
        ASSERT(df_valuebox_get_range(standalone) != NULL);
        df_valuebox_set_range(standalone, NULL);
        ASSERT(df_valuebox_get_range(standalone) == NULL);
    }

    /* ---------- text helpers treat VALUEBOX like EDITBOX ------ */
    {
        char tbuf[32];
        df_dial_put_text(dlgwnd, ID_VAL, "42");
        df_dial_get_text(dlgwnd, ID_VAL, tbuf, sizeof tbuf);
        ASSERT_STR_EQ("42", tbuf);
    }

    PASS();
}

SUITE(valuebox)
{
    RUN_TEST(valuebox_constraints_and_stepping);
}
