/* valuebox_test.c - headless verification of the VALUEBOX class:
   VALUERANGE constraints, Up/Dn/PgUp/PgDn stepping, numeric character
   filtering, clamping, and the dialog-level value helpers. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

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

static WINDOW ControlWin(enum commands cmd)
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

int main(void)
{
    WINDOW app, cwnd, cwnd2, standalone;
    VALUERANGE range, got;
    double v;
    int i;

    if (!vga_init("valuebox_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    /* ---------- dialog with two VALUEBOX controls ---------- */
    DialogBox(app, &ValDlg, FALSE, ValProc);
    for (i = 0; i < 3; i++)
        dispatch_message();

    CHECK(dlgwnd != NULL, "modeless dialog created");
    cwnd  = ControlWin(ID_VAL);
    cwnd2 = ControlWin(ID_VAL2);
    CHECK(cwnd != NULL && GetClass(cwnd) == VALUEBOX,
          "VALUEBOX control created");
    CHECK(cwnd2 != NULL, "second VALUEBOX control created");

    /* ---------- unconstrained valuebox = plain editbox ----- */
    SendMessage(cwnd2, SETTEXT, (PARAM) "3.25", 0);
    CHECK(TextIs(cwnd2, "3.25"), "unconstrained SetWindowValue text");
    CHECK(GetWindowValue(cwnd2, &v) && v == 3.25,
          "GetWindowValue parses unconstrained text");
    SendMessage(cwnd2, KEYBOARD, 'a', 0);
    CHECK(cwnd2->text != NULL && strchr(cwnd2->text, 'a') != NULL,
          "unconstrained valuebox accepts letters");
    CHECK(!GetWindowValue(cwnd2, &v),
          "GetWindowValue rejects non-numeric text");

    /* ---------- constrained integer valuebox ---------------- */
    range.Min = 0; range.Max = 100; range.Step = 5; range.Integer = TRUE;
    PutItemRange(dlgwnd, ID_VAL, &range);
    CHECK(GetItemRange(dlgwnd, ID_VAL, &got) &&
          got.Min == 0 && got.Max == 100 && got.Step == 5 && got.Integer,
          "PutItemRange/GetItemRange round-trip");

    PutItemValue(dlgwnd, ID_VAL, 50);
    CHECK(TextIs(cwnd, "50"), "PutItemValue sets text");
    CHECK(GetItemValue(dlgwnd, ID_VAL, &v) && v == 50.0,
          "GetItemValue reads value");

    /* stepping keys */
    SendMessage(cwnd, KEYBOARD, UP, 0);
    CHECK(TextIs(cwnd, "55"), "UP steps value by Step");
    SendMessage(cwnd, KEYBOARD, DN, 0);
    CHECK(TextIs(cwnd, "50"), "DN steps value back");
    SendMessage(cwnd, KEYBOARD, PGUP, 0);
    CHECK(TextIs(cwnd, "100"), "PGUP jumps to Max");
    SendMessage(cwnd, KEYBOARD, PGDN, 0);
    CHECK(TextIs(cwnd, "0"), "PGDN jumps to Min");
    for (i = 0; i < 25; i++)
        SendMessage(cwnd, KEYBOARD, DN, 0);
    CHECK(TextIs(cwnd, "0"), "DN clamps at Min");

    /* character filtering: letters and '.' rejected, digits ok */
    SendMessage(cwnd, KEYBOARD, 'a', 0);
    CHECK(TextIs(cwnd, "0"), "letter swallowed in integer mode");
    SendMessage(cwnd, KEYBOARD, '.', 0);
    CHECK(TextIs(cwnd, "0"), "decimal point swallowed in integer mode");
    SendMessage(cwnd, KEYBOARD, '7', 0);
    CHECK(TextIs(cwnd, "07"), "digit accepted in integer mode");

    /* Ctrl/Alt + Up must not step (passes to editbox instead) */
    SendMessage(cwnd, KEYBOARD, UP, CTRLKEY);
    CHECK(TextIs(cwnd, "07"), "Ctrl+Up does not step");

    /* clamping on programmatic set */
    PutItemValue(dlgwnd, ID_VAL, 999);
    CHECK(TextIs(cwnd, "100"), "PutItemValue clamps to Max");
    PutItemValue(dlgwnd, ID_VAL, -5);
    CHECK(TextIs(cwnd, "0"), "PutItemValue clamps to Min");

    /* validation on dialog OK path (in-range only; out-of-range
       would raise a modal MessageBox which cannot run headless) */
    CHECK(CheckItemValue(dlgwnd, ID_VAL),
          "CheckItemValue accepts in-range value");

    /* ---------- double-valued range -------------------------- */
    {
        VALUERANGE dr = { -1.5, 2.5, 0.5, FALSE };
        PutItemRange(dlgwnd, ID_VAL, &dr);
        PutItemValue(dlgwnd, ID_VAL, 1.0);
        SendMessage(cwnd, KEYBOARD, UP, 0);
        CHECK(TextIs(cwnd, "1.5"), "real Step produces 1.5");
        SendMessage(cwnd, KEYBOARD, 'e', 0);
        CHECK(cwnd->text != NULL && strchr(cwnd->text, 'e') != NULL,
              "exponent char accepted in real mode");
        PutItemValue(dlgwnd, ID_VAL, 1.0);
        SendMessage(cwnd, KEYBOARD, '.', 0);
        CHECK(GetItemValue(dlgwnd, ID_VAL, &v) && v == 1.0,
              "decimal point accepted in real mode");
    }

    /* ---------- standalone VALUEBOX window ------------------- */
    standalone = CreateWindow(VALUEBOX, "standalone",
                              5, 5, 1, 12,
                              NULL, app, NULL,
                              SHADOW | VISIBLE);
    CHECK(standalone != NULL, "standalone VALUEBOX created");
    if (standalone)    {
        VALUERANGE sr = { 10, 20, 1, TRUE };
        SetValueRange(standalone, &sr);
        SetWindowValue(standalone, 15);
        SendMessage(standalone, KEYBOARD, UP, 0);
        CHECK(TextIs(standalone, "16"), "standalone UP steps");
        SendMessage(standalone, KEYBOARD, PGDN, 0);
        CHECK(TextIs(standalone, "10"), "standalone PGDN to Min");
        CHECK(GetValueRange(standalone) != NULL, "GetValueRange non-NULL");
        SetValueRange(standalone, NULL);
        CHECK(GetValueRange(standalone) == NULL, "SetValueRange NULL clears");
    }

    /* ---------- text helpers treat VALUEBOX like EDITBOX ------ */
    {
        char tbuf[32];
        PutItemText(dlgwnd, ID_VAL, "42");
        GetItemText(dlgwnd, ID_VAL, tbuf, sizeof tbuf);
        CHECK(strcmp(tbuf, "42") == 0, "PutItemText/GetItemText on VALUEBOX");
    }

    if (fails == 0)
        printf("all valuebox tests passed\n");
    return fails ? 1 : 0;
}
