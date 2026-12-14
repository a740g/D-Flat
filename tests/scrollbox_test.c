/* scrollbox_test.c - scrollbar thumb drags must stay inside the
   track. MOUSE_TRAVEL clamps the reported cursor position to the
   scrollbar column/row band, so the thumb cannot be yanked over
   the arrow buttons or off the end of the track. Drives real
   mouse events through collect_events via vga_test_mouse. */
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

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

static uint16_t cell_at(int row, int col)
{
    return vga_read_char((uint16_t)row, (uint16_t)col);
}

int main(void)
{
    WINDOW app, tb;
    static char text[8192];
    int i;
    int sbarx, hbar_y, thumb_y, thumb_x;
    uint16_t upcell, dncell, lfcell, rtcell;

    if (!vga_init("scrollbox_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }
    pump(2);

    /* 14x40 bordered textbox: client 12x38, plenty of text both ways */
    tb = CreateWindow(TEXTBOX, NULL, 5, 4, 14, 40,
                      NULL, app, NULL,
                      VISIBLE | HASBORDER | VSCROLLBAR | HSCROLLBAR);
    if (!tb) { printf("FAIL create textbox\n"); return 1; }

    text[0] = '\0';
    for (i = 0; i < 60; i++) {
        char ln[64];
        sprintf(ln, "text line %02d\n", i);
        strcat(text, ln);
    }
    strcat(text, "a-very-wide-line-that-needs-horizontal-scrolling-0123456789abcdefghijklmnopqrstuvwxyz\n");
    SendMessage(tb, SETTEXT, (PARAM)text, 0);
    pump(3);

    CHECK(tb->wlines > ClientHeight(tb), "enough lines to scroll");
    CHECK(tb->textwidth > ClientWidth(tb), "wide enough line to h-scroll");

    sbarx  = GetLeft(tb) + WindowWidth(tb) - 1;
    hbar_y = GetTop(tb) + WindowHeight(tb) - 1;

    /* ---------- vertical thumb drag ---------- */
    thumb_y = GetTop(tb) + tb->VScrollBox + 1;
    upcell  = cell_at(GetTop(tb) + 1, sbarx);   /* up arrow cell */
    dncell  = cell_at(GetTop(tb) + ClientHeight(tb), sbarx);

    vga_test_mouse(1, (uint16_t)thumb_y, (uint16_t)sbarx);
    pump(1);
    CHECK(VSliding, "vertical drag armed on thumb press");

    /* a mid-track thumb position maps to the proportional line,
       not a coarse tick jump */
    {
        int k = ClientHeight(tb)/2;
        int denom = ClientHeight(tb)-3;
        int pagelen = tb->wlines - ClientHeight(tb);
        int expect = denom > 0 ?
            ((k-1)*pagelen + denom/2)/denom : 0;
        vga_test_mouse(1, (uint16_t)(GetTop(tb)+k+1),
                       (uint16_t)sbarx);
        pump(2);
        CHECK(tb->VScrollBox == k && tb->wtop == expect,
              "thumb position maps proportionally");
    }

    /* yank far above the window: reported y clamps to track top */
    vga_test_mouse(1, 0, (uint16_t)sbarx);
    pump(2);
    CHECK(tb->VScrollBox == 1,
          "thumb clamped at top of track");
    CHECK(cell_at(GetTop(tb) + 1, sbarx) == upcell,
          "up arrow not overwritten during drag");

    /* yank far below: clamps to track bottom */
    vga_test_mouse(1, 24, (uint16_t)sbarx);
    pump(2);
    CHECK(tb->VScrollBox == ClientHeight(tb) - 2,
          "thumb clamped at bottom of track");
    CHECK(cell_at(GetTop(tb) + ClientHeight(tb), sbarx) == dncell,
          "down arrow not overwritten during drag");

    /* the content must scroll live with the thumb, before release */
    CHECK(tb->wtop == tb->wlines - ClientHeight(tb),
          "content scrolls during drag");
    CHECK((cell_at(GetTop(tb) + 1, GetLeft(tb) + 11) & 0xFF) ==
          (unsigned char)TextLine(tb, tb->wtop)[10],
          "top line repainted during drag");

    vga_test_mouse(0, 24, (uint16_t)sbarx);
    pump(2);
    CHECK(!VSliding, "vertical drag released");

    /* ---------- horizontal thumb drag ---------- */
    thumb_x = GetLeft(tb) + tb->HScrollBox + 1;
    lfcell  = cell_at(hbar_y, GetLeft(tb) + 1);
    rtcell  = cell_at(hbar_y, GetLeft(tb) + WindowWidth(tb) - 2);

    vga_test_mouse(1, (uint16_t)hbar_y, (uint16_t)thumb_x);
    pump(1);
    CHECK(HSliding, "horizontal drag armed on thumb press");

    /* mid-track horizontal position maps proportionally too */
    {
        int k = ClientWidth(tb)/2;
        int denom = ClientWidth(tb)-3;
        int pagewidth = tb->textwidth - ClientWidth(tb);
        int expect = denom > 0 ?
            ((k-1)*pagewidth + denom/2)/denom : 0;
        vga_test_mouse(1, (uint16_t)hbar_y,
                       (uint16_t)(GetLeft(tb)+k+1));
        pump(2);
        CHECK(tb->HScrollBox == k && tb->wleft == expect,
              "h-thumb position maps proportionally");
    }

    vga_test_mouse(1, (uint16_t)hbar_y, 0);
    pump(2);
    CHECK(tb->HScrollBox == 1,
          "h-thumb clamped at left of track");
    CHECK(cell_at(hbar_y, GetLeft(tb) + 1) == lfcell,
          "left arrow not overwritten during drag");

    vga_test_mouse(1, (uint16_t)hbar_y, 79);
    pump(2);
    CHECK(tb->HScrollBox == ClientWidth(tb) - 2,
          "h-thumb clamped at right of track");
    CHECK(cell_at(hbar_y, GetLeft(tb) + WindowWidth(tb) - 2) == rtcell,
          "right arrow not overwritten during drag");
    CHECK(tb->wleft == tb->textwidth - ClientWidth(tb),
          "h-content scrolls during drag");

    vga_test_mouse(0, (uint16_t)hbar_y, 79);
    pump(2);
    CHECK(!HSliding, "horizontal drag released");

    usleep(100000);

    if (fails == 0)
        printf("all scrollbox tests passed\n");
    return fails ? 1 : 0;
}
