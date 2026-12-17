/* scrollbox_test.c - scrollbar thumb drags must stay inside the
   track. MOUSE_TRAVEL clamps the reported cursor position to the
   scrollbar column/row band, so the thumb cannot be yanked over
   the arrow buttons or off the end of the track. Drives real
   mouse events through collect_events via vga_test_mouse. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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

TEST scrollbar_thumb_drags_stay_in_track(void)
{
    WINDOW app, tb;
    static char text[8192];
    int i;
    int sbarx, hbar_y, thumb_y, thumb_x;
    uint16_t upcell, dncell, lfcell, rtcell;

    ASSERT(vga_init("scrollbox_test"));
    ASSERT(init_messages());

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    ASSERT(app != NULL);
    pump(2);

    /* 14x40 bordered textbox: client 12x38, plenty of text both ways */
    tb = CreateWindow(TEXTBOX, NULL, 5, 4, 14, 40,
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
    SendMessage(tb, SETTEXT, (PARAM)text, 0);
    pump(3);

    ASSERT(tb->wlines > ClientHeight(tb));
    ASSERT(tb->textwidth > ClientWidth(tb));

    sbarx  = GetLeft(tb) + WindowWidth(tb) - 1;
    hbar_y = GetTop(tb) + WindowHeight(tb) - 1;

    /* ---------- vertical thumb drag ---------- */
    thumb_y = GetTop(tb) + tb->VScrollBox + 1;
    upcell  = cell_at(GetTop(tb) + 1, sbarx);   /* up arrow cell */
    dncell  = cell_at(GetTop(tb) + ClientHeight(tb), sbarx);

    vga_test_mouse(1, (uint16_t)thumb_y, (uint16_t)sbarx);
    pump(1);
    ASSERT(VSliding);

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
        ASSERT_EQ(k, tb->VScrollBox);
        ASSERT_EQ(expect, tb->wtop);
    }

    /* yank far above the window: reported y clamps to track top */
    vga_test_mouse(1, 0, (uint16_t)sbarx);
    pump(2);
    ASSERT_EQ(1, tb->VScrollBox);
    ASSERT_EQ(upcell, cell_at(GetTop(tb) + 1, sbarx));

    /* yank far below: clamps to track bottom */
    vga_test_mouse(1, 24, (uint16_t)sbarx);
    pump(2);
    ASSERT_EQ(ClientHeight(tb) - 2, tb->VScrollBox);
    ASSERT_EQ(dncell, cell_at(GetTop(tb) + ClientHeight(tb), sbarx));

    /* the content must scroll live with the thumb, before release */
    ASSERT_EQ(tb->wlines - ClientHeight(tb), tb->wtop);
    ASSERT_EQ((unsigned char)TextLine(tb, tb->wtop)[10],
              cell_at(GetTop(tb) + 1, GetLeft(tb) + 11) & 0xFF);

    vga_test_mouse(0, 24, (uint16_t)sbarx);
    pump(2);
    ASSERT_FALSE(VSliding);

    /* ---------- horizontal thumb drag ---------- */
    thumb_x = GetLeft(tb) + tb->HScrollBox + 1;
    lfcell  = cell_at(hbar_y, GetLeft(tb) + 1);
    rtcell  = cell_at(hbar_y, GetLeft(tb) + WindowWidth(tb) - 2);

    vga_test_mouse(1, (uint16_t)hbar_y, (uint16_t)thumb_x);
    pump(1);
    ASSERT(HSliding);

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
        ASSERT_EQ(k, tb->HScrollBox);
        ASSERT_EQ(expect, tb->wleft);
    }

    vga_test_mouse(1, (uint16_t)hbar_y, 0);
    pump(2);
    ASSERT_EQ(1, tb->HScrollBox);
    ASSERT_EQ(lfcell, cell_at(hbar_y, GetLeft(tb) + 1));

    vga_test_mouse(1, (uint16_t)hbar_y, 79);
    pump(2);
    ASSERT_EQ(ClientWidth(tb) - 2, tb->HScrollBox);
    ASSERT_EQ(rtcell, cell_at(hbar_y, GetLeft(tb) + WindowWidth(tb) - 2));
    ASSERT_EQ(tb->textwidth - ClientWidth(tb), tb->wleft);

    vga_test_mouse(0, (uint16_t)hbar_y, 79);
    pump(2);
    ASSERT_FALSE(HSliding);

    usleep(100000);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(scrollbar_thumb_drags_stay_in_track);
    GREATEST_MAIN_END();
}
