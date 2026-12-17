/* valuebox_test.c - headless verification of the VALUEBOX class:
   VALUERANGE constraints, Up/Dn/PgUp/PgDn stepping, numeric character
   filtering, clamping, and the dialog-level value helpers. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>
#include <string.h>

#define ID_VAL    100
#define ID_VAL2   101

static WINDOW dlgwnd;

static int ValProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == CREATE_WINDOW)
        dlgwnd = wnd;
    return DefaultWndProc(wnd, msg, p1, p2);
}

DIALOGBOX(ValDlg)
    DB_TITLE("Value Test", 4, 2, 10, 30)
    CONTROL(VALUEBOX, NULL, 2, 2, 1, 12, ID_VAL)
    CONTROL(VALUEBOX, NULL, 2, 4, 1, 12, ID_VAL2)
    CONTROL(BUTTON,   Ok,  16, 6, 1,  8, ID_OK)
ENDDB

static WINDOW ControlWin(int cmd)
{
    return ControlWindow(&ValDlg, cmd);
}

static BOOL TextIs(WINDOW wnd, const char *expect)
{
    /* the edit buffer stores edited lines newline-terminated while
       SETTEXT keeps raw text; compare up to the first newline */
    size_t n;
    if (wnd->text == NULL)
        return FALSE;
    n = strcspn(wnd->text, "\n");
    return strlen(expect) == n && strncmp(wnd->text, expect, n) == 0;
}

TEST valuebox_constraints_and_stepping(void)
{
    WINDOW app, cwnd, cwnd2, standalone;
    VALUERANGE range, got;
    double v;
    int i;

    ASSERT(vga_init("valuebox_test"));
    ASSERT(init_messages());

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    ASSERT(app != NULL);

    /* ---------- dialog with two VALUEBOX controls ---------- */
    DialogBox(app, &ValDlg, FALSE, ValProc);
    for (i = 0; i < 3; i++)
        dispatch_message();

    ASSERT(dlgwnd != NULL);
    cwnd  = ControlWin(ID_VAL);
    cwnd2 = ControlWin(ID_VAL2);
    ASSERT(cwnd != NULL);
    ASSERT_EQ(VALUEBOX, GetClass(cwnd));
    ASSERT(cwnd2 != NULL);

    /* ---------- unconstrained valuebox = plain editbox ----- */
    SendMessage(cwnd2, SETTEXT, (PARAM) "3.25", 0);
    ASSERT(TextIs(cwnd2, "3.25"));
    ASSERT(GetWindowValue(cwnd2, &v));
    ASSERT_EQ_FMT(3.25, v, "%g");
    SendMessage(cwnd2, KEYBOARD, 'a', 0);
    ASSERT(cwnd2->text != NULL && strchr(cwnd2->text, 'a') != NULL);
    ASSERT(!GetWindowValue(cwnd2, &v));

    /* ---------- constrained integer valuebox ---------------- */
    range.Min = 0; range.Max = 100; range.Step = 5; range.Integer = TRUE;
    PutItemRange(dlgwnd, ID_VAL, &range);
    ASSERT(GetItemRange(dlgwnd, ID_VAL, &got));
    ASSERT_EQ(0, got.Min);
    ASSERT_EQ(100, got.Max);
    ASSERT_EQ(5, got.Step);
    ASSERT(got.Integer);

    PutItemValue(dlgwnd, ID_VAL, 50);
    ASSERT(TextIs(cwnd, "50"));
    ASSERT(GetItemValue(dlgwnd, ID_VAL, &v));
    ASSERT_EQ_FMT(50.0, v, "%g");

    /* stepping keys */
    SendMessage(cwnd, KEYBOARD, UP, 0);
    ASSERT(TextIs(cwnd, "55"));
    SendMessage(cwnd, KEYBOARD, DN, 0);
    ASSERT(TextIs(cwnd, "50"));
    SendMessage(cwnd, KEYBOARD, PGUP, 0);
    ASSERT(TextIs(cwnd, "100"));
    SendMessage(cwnd, KEYBOARD, PGDN, 0);
    ASSERT(TextIs(cwnd, "0"));
    for (i = 0; i < 25; i++)
        SendMessage(cwnd, KEYBOARD, DN, 0);
    ASSERT(TextIs(cwnd, "0"));

    /* character filtering: letters and '.' rejected, digits ok */
    SendMessage(cwnd, KEYBOARD, 'a', 0);
    ASSERT(TextIs(cwnd, "0"));
    SendMessage(cwnd, KEYBOARD, '.', 0);
    ASSERT(TextIs(cwnd, "0"));
    SendMessage(cwnd, KEYBOARD, '7', 0);
    ASSERT(TextIs(cwnd, "07"));

    /* Ctrl/Alt + Up must not step (passes to editbox instead) */
    SendMessage(cwnd, KEYBOARD, UP, CTRLKEY);
    ASSERT(TextIs(cwnd, "07"));

    /* clamping on programmatic set */
    PutItemValue(dlgwnd, ID_VAL, 999);
    ASSERT(TextIs(cwnd, "100"));
    PutItemValue(dlgwnd, ID_VAL, -5);
    ASSERT(TextIs(cwnd, "0"));

    /* validation on dialog OK path (in-range only; out-of-range
       would raise a modal MessageBox which cannot run headless) */
    ASSERT(CheckItemValue(dlgwnd, ID_VAL));

    /* ---------- double-valued range -------------------------- */
    {
        VALUERANGE dr = { -1.5, 2.5, 0.5, FALSE };
        PutItemRange(dlgwnd, ID_VAL, &dr);
        PutItemValue(dlgwnd, ID_VAL, 1.0);
        SendMessage(cwnd, KEYBOARD, UP, 0);
        ASSERT(TextIs(cwnd, "1.5"));
        SendMessage(cwnd, KEYBOARD, 'e', 0);
        ASSERT(cwnd->text != NULL && strchr(cwnd->text, 'e') != NULL);
        PutItemValue(dlgwnd, ID_VAL, 1.0);
        SendMessage(cwnd, KEYBOARD, '.', 0);
        ASSERT(GetItemValue(dlgwnd, ID_VAL, &v));
        ASSERT_EQ_FMT(1.0, v, "%g");
    }

    /* ---------- standalone VALUEBOX window ------------------- */
    standalone = CreateWindow(VALUEBOX, "standalone",
                              5, 5, 1, 12,
                              NULL, app, NULL,
                              SHADOW | VISIBLE);
    ASSERT(standalone != NULL);
    {
        VALUERANGE sr = { 10, 20, 1, TRUE };
        SetValueRange(standalone, &sr);
        SetWindowValue(standalone, 15);
        SendMessage(standalone, KEYBOARD, UP, 0);
        ASSERT(TextIs(standalone, "16"));
        SendMessage(standalone, KEYBOARD, PGDN, 0);
        ASSERT(TextIs(standalone, "10"));
        ASSERT(GetValueRange(standalone) != NULL);
        SetValueRange(standalone, NULL);
        ASSERT(GetValueRange(standalone) == NULL);
    }

    /* ---------- text helpers treat VALUEBOX like EDITBOX ------ */
    {
        char tbuf[32];
        PutItemText(dlgwnd, ID_VAL, "42");
        GetItemText(dlgwnd, ID_VAL, tbuf, sizeof tbuf);
        ASSERT_STR_EQ("42", tbuf);
    }

    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(valuebox_constraints_and_stepping);
    GREATEST_MAIN_END();
}
