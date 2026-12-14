/* helpclick_test.c - reproduce "can't click anything" in a
   helpbox-style dialog: a dialog containing a TEXTBOX with
   VSCROLLBAR plus buttons, driven through real mouse events.
   Mirrors the HelpBox layout (text control + Close/Back/Prev/Next)
   without needing a loaded .hlp file. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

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
    return HelpTextProc(wnd, msg, p1, p2);
}

static int TestProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND && (int)p2 == 0)    {
        CmdCount++;
        LastCmd = (int)p1;
    }
    return DialogProc(wnd, msg, p1, p2);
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
        dispatch_message();
}

static WINDOW last_dlg(void)
{
    WINDOW w = FirstWindow(ApplicationWindow), d = NULL;
    while (w != NULL) { d = w; w = NextWindow(w); }
    return d;
}

int main(void)
{
    WINDOW app, txt;
    static char bigtext[8192];
    int i;

    if (!vga_init("helpclick_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }
    pump(2);

    bigtext[0] = '\0';
    for (i = 0; i < 60; i++) {
        char ln[64];
        sprintf(ln, "help text line %02d\n", i);
        strcat(bigtext, ln);
    }

    /* non-modal dialog: returns immediately, stays open */
    DialogBox(app, &HelpLikeDB, FALSE, TestProc);
    pump(3);

    txt = ControlWindow(&HelpLikeDB, ID_TXT);
    CHECK(txt != NULL, "text control created");
    if (!txt) return 1;
    SendMessage(txt, SETTEXT, (PARAM)bigtext, 0);
    AddAttribute(txt, VSCROLLBAR);
    SendMessage(txt, BORDER, 0, 0);
    pump(2);

    /* sanity: plain click on Close works before any drag */
    {
        WINDOW b = ControlWindow(&HelpLikeDB, ID_CLOSE);
        int cx = (GetLeft(b) + GetRight(b)) / 2;
        int cy = (GetTop(b) + GetBottom(b)) / 2;
        int before = CmdCount;
        vga_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
        pump(1);
        vga_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
        pump(2);
        CHECK(CmdCount == before + 1 && LastCmd == ID_CLOSE,
              "click on Close fires before drag");
    }

    /* reopen (Close sent CLOSE_WINDOW on the non-modal dialog) */
    DialogBox(app, &HelpLikeDB, FALSE, TestProc);
    pump(3);
    txt = ControlWindow(&HelpLikeDB, ID_TXT);
    CHECK(txt != NULL && isVisible(txt), "text control recreated");
    if (!txt) return 1;
    SendMessage(txt, SETTEXT, (PARAM)bigtext, 0);
    AddAttribute(txt, VSCROLLBAR);
    SendMessage(txt, BORDER, 0, 0);
    /* probe the wndproc chain: a click on the text must produce
       a CLICK message (keyword activation depends on it) */
    txt->wndproc = TextProbe;
    pump(2);

    /* plain click on the help text: press consumed -> CLICK sent */
    {
        int cx = GetLeft(txt) + 5;
        int cy = GetTop(txt) + 2;
        ClickCount = 0;
        vga_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
        pump(1);
        vga_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
        pump(2);
        CHECK(ClickCount == 1, "click on help text delivers CLICK");
    }

    /* drag the scrollbar thumb beyond the track, release far
       outside the window */
    {
        int sbarx = GetLeft(txt) + WindowWidth(txt) - 1;
        int thumby = GetTop(txt) + txt->VScrollBox + 1;
        vga_test_mouse(1, (uint16_t)thumby, (uint16_t)sbarx);
        pump(1);
        CHECK(VSliding, "thumb drag armed");
        vga_test_mouse(1, 0, 0);
        pump(2);
        CHECK(txt->VScrollBox == 1, "thumb clamped at top");
        vga_test_mouse(0, 0, 0);
        pump(2);
        CHECK(!VSliding, "drag released outside");
    }

    /* click Close again - the reported failure */
    {
        WINDOW b = ControlWindow(&HelpLikeDB, ID_CLOSE);
        int before = CmdCount;
        CHECK(b != NULL, "Close button still exists");
        if (b == NULL) return 1;
        {
            int cx = (GetLeft(b) + GetRight(b)) / 2;
            int cy = (GetTop(b) + GetBottom(b)) / 2;
            printf("clicking Close at (%d,%d)\n", cx, cy);
            vga_test_mouse(1, (uint16_t)cy, (uint16_t)cx);
            pump(1);
            vga_test_mouse(0, (uint16_t)cy, (uint16_t)cx);
            pump(3);
        }
        CHECK(CmdCount == before + 1 && LastCmd == ID_CLOSE,
              "click on Close fires after outside release");
    }

    usleep(100000);
    if (fails == 0)
        printf("all helpclick tests passed\n");
    return fails ? 1 : 0;
}
