/* necorner_test.c - trace every wputch to the NE corner cell of a
   YesNoBox-style dialog, to identify what writes (or fails to write)
   the top-right corner character. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>

/* We intercept by wrapping the test around GenericMessage.
   Because GenericMessage runs a modal loop, we need to hook into
   the dialog creation.  Instead we create the same dialog manually,
   pump a few messages, then read the NE corner cell directly. */

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

extern DBOX MsgBox;

static WINDOW make_msgbox(WINDOW app)
{
    char *msg = "Exit Memopad?";
    int buttonct = 2;
    int mh = MsgHeight(msg);   /* 1 */
    int mw = MsgWidth(msg);    /* 14 */
    int bw = buttonct * 8 + buttonct + 2;  /* 20 */
    int ttlw = 2;
    MsgBox.dwnd.title = NULL;
    MsgBox.ctl[0].dwnd.h = mh;
    MsgBox.ctl[0].dwnd.w = max(max(mw, bw), ttlw);
    MsgBox.dwnd.h = MsgBox.ctl[0].dwnd.h + 6;
    MsgBox.dwnd.w = MsgBox.ctl[0].dwnd.w + 4;
    MsgBox.ctl[1].dwnd.x = (MsgBox.dwnd.w - 20) / 2;
    MsgBox.ctl[2].dwnd.x = MsgBox.ctl[1].dwnd.x + 10;
    MsgBox.ctl[2].Class  = BUTTON;
    MsgBox.ctl[1].dwnd.y = MsgBox.dwnd.h - 4;
    MsgBox.ctl[2].dwnd.y = MsgBox.dwnd.h - 4;
    MsgBox.ctl[0].itext  = msg;
    MsgBox.ctl[1].itext  = "  ~Yes  ";
    MsgBox.ctl[2].itext  = "  ~No   ";
    MsgBox.ctl[1].command = ID_OK;
    MsgBox.ctl[2].command = ID_CANCEL;
    MsgBox.ctl[1].isetting = ON;
    MsgBox.ctl[2].isetting = ON;

    int dlgh = MsgBox.dwnd.h;
    int dlgw = MsgBox.dwnd.w;
    int dlgy = (SCREENHEIGHT - dlgh) / 2;
    int dlgx = (SCREENWIDTH  - dlgw) / 2;

    printf("dialog: pos=(%d,%d) size=(%d wide x %d tall)\n",
           dlgx, dlgy, dlgw, dlgh);
    printf("NE corner should be at screen (%d, %d)\n",
           dlgx + dlgw - 1, dlgy);

    WINDOW dlg = CreateWindow(MESSAGEBOX, NULL,
                              dlgx, dlgy, dlgh, dlgw,
                              &MsgBox, app, YesNoBoxProc,
                              VISIBLE | SHADOW | HASBORDER |
                              NOCLIP | MOVEABLE | CONTROLBOX);
    if (dlg == NULL) return NULL;
    /* YesNoBoxProc CREATE_WINDOW clears CONTROLBOX and sets class */
    printf("--- Before SHOW_WINDOW ---\n");
    int ne_col2 = GetLeft(dlg) + WindowWidth(dlg) - 1;
    int ne_row2 = GetTop(dlg);
    {
        uint16_t c0 = vga_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE before show: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    SendMessage(dlg, SHOW_WINDOW, 0, 0);
    {
        uint16_t c0 = vga_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after SHOW_WINDOW: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    dispatch_message();
    {
        uint16_t c0 = vga_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after dispatch 1: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
    }
    dispatch_message();
    {
        uint16_t c0 = vga_read_char((uint16_t)ne_row2, (uint16_t)ne_col2);
        printf("NE after dispatch 2: char=0x%02X attr=0x%02X\n", c0&0xFF, (c0>>8)&0xFF);
        /* the border paint itself must produce the corner glyph;
           without the TopLine clamp a stale line-buffer byte
           overwrites it (usually a space) */
        CHECK((c0 & 0xFF) != ' ',
              "NE corner painted by SHOW_WINDOW, not left as space");
    }

    return dlg;
}

int main(void)
{
    WINDOW app, dlg;

    if (!vga_init("necorner_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    dispatch_message();

    dlg = make_msgbox(app);
    if (!dlg) { printf("FAIL create dialog\n"); return 1; }

    int ne_col = GetLeft(dlg) + WindowWidth(dlg) - 1;
    int ne_row = GetTop(dlg);

    printf("app visible=%d  dlg visible=%d\n",
           isVisible(app), isVisible(dlg));
    printf("app rect: lf=%d tp=%d rt=%d bt=%d\n",
           GetLeft(app), GetTop(app), GetRight(app), GetBottom(app));
    printf("dlg rect: lf=%d tp=%d rt=%d bt=%d  wd=%d ht=%d\n",
           GetLeft(dlg), GetTop(dlg), GetRight(dlg), GetBottom(dlg),
           WindowWidth(dlg), WindowHeight(dlg));

    printf("wputch test at NE corner:\n");
    foreground = WHITE; background = RED;
    wputch(dlg, 0xBB, WindowWidth(dlg)-1, 0);
    {
        uint16_t c2 = vga_read_char((uint16_t)ne_row, (uint16_t)ne_col);
        printf("after wputch: char=0x%02X (%d) attr=0x%02X\n",
               c2 & 0xFF, c2 & 0xFF, (c2 >> 8) & 0xFF);
    }

    uint16_t cell = vga_read_char((uint16_t)ne_row, (uint16_t)ne_col);
    unsigned char ch  = cell & 0xFF;
    unsigned char att = (cell >> 8) & 0xFF;

    printf("NE corner cell: char=0x%02X (%d '%c') attr=0x%02X\n",
           ch, ch, (ch >= 32 && ch < 127) ? ch : '?', att);

    /* NE = 0xBF=191 (unfocused) or FOCUS_NE = 0xBB=187 (focused) */
    CHECK(ch == 0xBF || ch == 0xBB,
          "NE corner has correct box-drawing character");

    /* Also read the cell one to its right (shadow col 0) */
    uint16_t shcell = vga_read_char((uint16_t)ne_row, (uint16_t)(ne_col+1));
    printf("Shadow col cell: char=0x%02X (%d) attr=0x%02X\n",
           shcell & 0xFF, shcell & 0xFF, (shcell >> 8) & 0xFF);

    /* Read the cell one to the left of NE (last dash of top line) */
    uint16_t lncell = vga_read_char((uint16_t)ne_row, (uint16_t)(ne_col-1));
    printf("Last dash cell:  char=0x%02X (%d) attr=0x%02X\n",
           lncell & 0xFF, lncell & 0xFF, (lncell >> 8) & 0xFF);

    MsgBox.ctl[2].Class = 0;

    if (fails == 0)
        printf("all necorner tests passed\n");
    return fails ? 1 : 0;
}
