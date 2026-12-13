/* click_test.c - headless verification of the centralized click
   model: a CLICK is synthesized only when the press and release
   land inside the same window, and controls activate on CLICK
   rather than on press. Drives real LEFT_BUTTON/BUTTON_RELEASED
   events through collect_events via vga_test_mouse. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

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
    return DefaultWndProc(wnd, msg, p1, p2);
}

DIALOGBOX(ClickDlg)
    DB_TITLE("Click Test", 4, 2, 12, 34)
    CONTROL(BUTTON,   "OK",   2, 2, 1, 10, ID_BTN)
    CONTROL(CHECKBOX, "Check",2, 4, 1, 10, ID_CHK)
ENDDB

static WINDOW ControlWin(int cmd)
{
    return ControlWindow(&ClickDlg, cmd);
}

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

/* press at the center of w, then release at (rx,ry) */
static void clickat(WINDOW w, int rx, int ry)
{
    int cx = (GetLeft(w) + GetRight(w)) / 2;
    int cy = (GetTop(w) + GetBottom(w)) / 2;
    vga_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
    pump(1);
    vga_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
    if (rx >= 0)
        vga_test_mouse(0, (uint16_t)ry, (uint16_t)rx);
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
    int cx = (GetLeft(w) + GetRight(w)) / 2;
    int cy = (GetTop(w) + GetBottom(w)) / 2;
    vga_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
    pump(1);
    vga_test_mouse(1, (uint16_t)ry, (uint16_t)rx);
    pump(1);
    vga_test_mouse(0, (uint16_t)ry, (uint16_t)rx);
    pump(2);
}

/* count shading cells (chars >= 128) and label letters on w's row
   plus the given row offset (0 = face row, 1 = shadow row);
   *col receives the screen column of the first label letter */
static void facecells(WINDOW w, int rowoff, int *blk, int *lbl,
                      int *col)
{
    int r = GetTop(w) + rowoff, c;
    *blk = *lbl = 0;
    *col = -1;
    for (c = GetLeft(w); c <= GetRight(w) + 1; c++)    {
        unsigned ch = vga_read_char((uint16_t)r, (uint16_t)c) & 0xFF;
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
    return CreateWindow(NORMAL, t,
                        2, 12, 8, 30,
                        NULL, app, NULL,
                        SHADOW | MINMAXBOX | HASTITLEBAR |
                        MOVEABLE | HASBORDER | VISIBLE);
}

int main(void)
{
    WINDOW app, btn, chk, doc;

    if (!vga_init("click_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    /* ---------- modeless dialog with BUTTON + CHECKBOX -------- */
    DialogBox(app, &ClickDlg, FALSE, ClickProc);
    pump(3);
    btn = ControlWin(ID_BTN);
    chk = ControlWin(ID_CHK);
    CHECK(btn != NULL && GetClass(btn) == BUTTON,
          "BUTTON control created");
    CHECK(chk != NULL && GetClass(chk) == CHECKBOX,
          "CHECKBOX control created");
    if (!btn || !chk) return 1;
    CmdCount = 0;   /* ignore any command posted during dialog setup */

    /* ---------- press + release inside: CLICK fires ----------- */
    clickin(btn);
    CHECK(CmdCount == 1 && LastCmd == ID_BTN,
          "click inside button fires COMMAND once");

    /* wait out the double-click window before the next same-spot
       click (a too-fast second click is a DOUBLE_CLICK, not a
       fresh press) */
    usleep(300000);

    /* ---------- press inside, release outside: no CLICK ------- */
    {
        int ox = GetLeft(btn) - 1;
        if (ox < 1) ox = GetRight(btn) + 1;
        clickat(btn, ox, (GetTop(btn) + GetBottom(btn)) / 2);
    }
    CHECK(CmdCount == 1,
          "press inside / release outside does not fire COMMAND");

    usleep(300000);

    /* ---------- press inside, drag outside, release: no CLICK - */
    clickdrag(btn, GetLeft(btn) - 1 < 1 ? GetRight(btn) + 1
                                      : GetLeft(btn) - 1,
                   (GetTop(btn) + GetBottom(btn)) / 2);
    CHECK(CmdCount == 1,
          "press-drag-release outside does not fire COMMAND");

    usleep(300000);

    /* ---------- pressed face follows the hover while held ------ */
    {
        int bx = (GetLeft(btn) + GetRight(btn)) / 2;
        int by = (GetTop(btn) + GetBottom(btn)) / 2;
        int ox = GetLeft(btn) - 1;
        int blk, lbl, col, upcol;
        if (ox < 1) ox = GetRight(btn) + 1;

        /* up-state baseline: label on the face row, shadow below
           (the right shadow column at GetRight+1 counts as shading) */
        facecells(btn, 0, &blk, &lbl, &upcol);
        CHECK(lbl >= 2, "up button shows its label");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk > 0, "up button shows its drop shadow");

        vga_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        CHECK(lbl >= 2 && blk == 0,
              "pressed button keeps label on face row");
        CHECK(col == upcol + 1,
              "pressed button shifts right one cell");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk == 0 && lbl == 0,
              "pressed button hides its drop shadow");
        CHECK((vga_read_char((uint16_t)GetTop(btn),
                             (uint16_t)GetLeft(btn)) & 0xFF) == ' ',
              "pressed button vacates its left column");

        /* drag off while still holding: up face, no command yet */
        vga_test_mouse(1, (uint16_t)by, (uint16_t)ox);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        CHECK(lbl >= 2 && col == upcol,
              "dragging off restores the up face");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk > 0, "dragging off restores the drop shadow");
        CHECK(CmdCount == 1, "drag-off fires no command");

        /* drag back on while still holding: pressed face again */
        vga_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        CHECK(lbl >= 2 && col == upcol + 1,
              "dragging back on re-presses the button");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk == 0 && lbl == 0,
              "re-pressed button still hides its shadow");

        /* release outside: stays up, no command */
        vga_test_mouse(0, (uint16_t)by, (uint16_t)ox);
        pump(2);
        facecells(btn, 0, &blk, &lbl, &col);
        CHECK(lbl >= 2 && col == upcol,
              "release outside leaves the up face");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk > 0, "release outside restores the drop shadow");
        CHECK(CmdCount == 1,
              "visual drag cycle fires no command");
    }

    usleep(300000);

    /* ---------- disabled button: press shows no feedback ------ */
    {
        int bx = (GetLeft(btn) + GetRight(btn)) / 2;
        int by = (GetTop(btn) + GetBottom(btn)) / 2;
        int blk, lbl, col, upcol;

        ControlSetting(&ClickDlg, ID_BTN, BUTTON, OFF);
        pump(1);
        CHECK(btn->ct != NULL && btn->ct->setting == OFF,
              "button disabled");
        facecells(btn, 0, &blk, &lbl, &upcol);

        vga_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        facecells(btn, 0, &blk, &lbl, &col);
        CHECK(col == upcol, "disabled button does not shift on press");
        facecells(btn, 1, &blk, &lbl, &col);
        CHECK(blk > 0, "disabled button keeps its drop shadow");

        vga_test_mouse(0, (uint16_t)by, (uint16_t)bx);
        pump(2);
        CHECK(CmdCount == 1,
              "disabled button click fires no command");

        /* focus must not land on the disabled button either */
        SendMessage(chk, SETFOCUS, TRUE, 0);
        pump(1);
        CHECK(inFocus == chk, "focus moved to checkbox");
        vga_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        vga_test_mouse(0, (uint16_t)by, (uint16_t)bx);
        pump(2);
        CHECK(inFocus == chk,
              "disabled button refuses focus on click");

        ControlSetting(&ClickDlg, ID_BTN, BUTTON, ON);
        pump(1);
        CHECK(btn->ct != NULL && btn->ct->setting == ON,
              "button re-enabled");

        /* a focused button that becomes disabled loses focus */
        SendMessage(btn, SETFOCUS, TRUE, 0);
        pump(1);
        CHECK(inFocus == btn, "enabled button takes focus");
        ControlSetting(&ClickDlg, ID_BTN, BUTTON, OFF);
        pump(1);
        CHECK(inFocus != btn && inFocus == chk,
              "disabling a focused button moves focus on");
        ControlSetting(&ClickDlg, ID_BTN, BUTTON, ON);
        pump(1);
    }

    usleep(300000);

    /* ---------- checkbox toggles on CLICK, not on press ------- */
    CHECK(chk->ct != NULL && chk->ct->setting == OFF,
          "checkbox starts off");
    clickin(chk);
    CHECK(chk->ct != NULL && chk->ct->setting == ON,
          "click inside checkbox toggles on");

    usleep(300000);

    /* press inside / release outside: no toggle */
    {
        int ox = GetLeft(chk) - 1;
        if (ox < 1) ox = GetRight(chk) + 1;
        clickat(chk, ox, (GetTop(chk) + GetBottom(chk)) / 2);
    }
    CHECK(chk->ct != NULL && chk->ct->setting == ON,
          "release outside checkbox leaves it toggled on");

    /* ---------- titlebar minimize box: CLICK, not press ------- */
    doc = mkwin(app, "doc");
    CHECK(doc != NULL, "normal window created");
    if (doc)    {
        int mx = GetLeft(doc) + WindowWidth(doc) - 3;
        int my = GetTop(doc);
        int ox = GetLeft(doc) + 1;
        int oy = GetBottom(doc) + 2;

        /* press on the minimize box, release outside: nothing */
        vga_test_mouse(1, (uint16_t)my, (uint16_t)mx);
        pump(1);
        vga_test_mouse(0, (uint16_t)oy, (uint16_t)ox);
        pump(2);
        CHECK(doc->condition == ISRESTORED,
              "minimize-box press/release-outside does not minimize");

        usleep(300000);

        /* press on the minimize box, release inside: minimizes */
        vga_test_mouse(1, (uint16_t)my, (uint16_t)mx);
        pump(1);
        vga_test_mouse(0, (uint16_t)my, (uint16_t)mx);
        pump(2);
        CHECK(doc->condition == ISMINIMIZED,
              "minimize-box click minimizes the window");

        SendMessage(doc, RESTORE, 0, 0);
        pump(1);
    }

    /* ---------- drag from button onto a titlebar: no move ---- */
    /* press on the button, drag across a normal window's titlebar
       while still holding, then release: the titlebar must not see
       a fresh press (no WindowMoving, no CLICK anywhere) */
    if (doc)    {
        RECT before = WindowRect(doc);
        int tx = GetLeft(doc) + 5;
        int ty = GetTop(doc);
        int bx = (GetLeft(btn) + GetRight(btn)) / 2;
        int by = (GetTop(btn) + GetBottom(btn)) / 2;

        vga_test_mouse(1, (uint16_t)by, (uint16_t)bx);
        pump(1);
        vga_test_mouse(1, (uint16_t)ty, (uint16_t)tx);
        pump(1);
        CHECK(!WindowMoving,
              "dragging across a titlebar does not start a move");
        vga_test_mouse(0, (uint16_t)ty, (uint16_t)tx);
        pump(2);
        CHECK(WindowRect(doc).lf == before.lf &&
              WindowRect(doc).tp == before.tp,
              "window did not move during button drag");
        CHECK(CmdCount == 1,
              "drag-release on titlebar fires no command");
    }

    if (fails == 0)
        printf("all click tests passed\n");
    return fails ? 1 : 0;
}
