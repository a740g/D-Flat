/* saveself_test.c - regression tests for SAVESELF video-save
 * invalidation. Runs headless (DFLAT_HEADLESS): the text grid is
 * the only state under test, so no display is required.
 *
 * Covers the artifact family fixed in normal.c/video.c:
 *   - a window repainting in place under a SAVESELF window must
 *     invalidate the saved background, or HIDE_WINDOW restores
 *     stale pixels (PutVideoBuffer) instead of repainting
 *     (PaintOverLappers)
 *   - a text-grid resize must invalidate saved buffers even when
 *     nothing wrote to the covered cells
 */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>

static int failures = 0;

#define CHECK(cond, msg)                                              \
    do {                                                              \
        if (cond) {                                                   \
            printf("ok   - %s\n", msg);                                \
        } else {                                                      \
            printf("FAIL - %s\n", msg);                               \
            failures++;                                               \
        }                                                             \
    } while (0)

/* wa is a plain NORMAL window whose client text is driven by the
   wa_text global. msg 9998 changes the text without repainting;
   msg 9999 changes it and repaints. */
static char wa_text[64] = "HELLO";

/* application menu hooks referenced by lib/src/menus.c */
void PrepFileMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepEditMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepSearchMenu(void *w, struct Menu *mnu) { (void)w; (void)mnu; }

/* Real DIALOG windows with DialogProc and child controls, like the
   file-open and help dialogs. Created with VISIBLE|SAVESELF to get
   the same video-save behavior as a modal DialogBox (which adds
   SAVESELF when Modal is TRUE). */
DIALOGBOX(T4FileDB)
    DB_TITLE("Open", 6, 8, 12, 40)
    CONTROL(EDITBOX, NULL, 2, 2, 1, 30, 101)
    CONTROL(LISTBOX, NULL, 2, 4, 6, 30, 102)
    CONTROL(BUTTON, " ~OK~ ", 2, 11, 1, 8, 103)
ENDDB

DIALOGBOX(T4HelpDB)
    DB_TITLE("Help", 10, 10, 6, 20)
    CONTROL(TEXTBOX, NULL, 1, 1, 3, 18, 104)
ENDDB

/* memopad-style document window: EDITBOX class, scrollbars, shadow */
static char doc_text[2048];

static int WaProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    if (msg == (MESSAGE)9998 || msg == (MESSAGE)9999) {
        strncpy(wa_text, (const char *)p1, sizeof(wa_text) - 1);
        wa_text[sizeof(wa_text) - 1] = '\0';
        if (msg == (MESSAGE)9999)
            SendMessage(wnd, PAINT, 0, TRUE);
        return TRUE;
    }
    switch (msg) {
    case PAINT:
        rtn = DefaultWndProc(wnd, msg, p1, p2);
        wputs(wnd, wa_text, 0, 1);
        return rtn;
    default:
        return DefaultWndProc(wnd, msg, p1, p2);
    }
}

/* dlg_proc paints a recognizable fill so we can tell whose pixels
   remain after the windows close */
static int DlgProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    switch (msg) {
    case PAINT:
        rtn = DefaultWndProc(wnd, msg, p1, p2);
        wputs(wnd, "DLG", 0, 1);
        return rtn;
    default:
        return DefaultWndProc(wnd, msg, p1, p2);
    }
}

/* cell character at absolute text-grid position */
static int cellch(int row, int col)
{
    return (int)(vga_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

/* FillProc paints the whole client area with the character stored
   in wnd->extension, like a real document window repainting its
   content on every PAINT. */
static int FillProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    if (msg == PAINT) {
        char ch = *(char *)wnd->extension;
        char line[256];
        int x, y;
        rtn = DefaultWndProc(wnd, msg, p1, p2);
        for (x = 0; x < ClientWidth(wnd) && x < (int)sizeof(line); x++)
            line[x] = ch;
        line[x < (int)sizeof(line) ? x : (int)sizeof(line)-1] = '\0';
        for (y = 0; y < ClientHeight(wnd); y++)
            wputs(wnd, line, 0, y);
        return rtn;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

int main(void)
{
    WINDOW app, wa, ws, ws2;
    WINDOW wa1, wa2, wa3, dlg, hw;
    WINDOW fdlg, hdlg, doc;
    int bg;

    if (!vga_init("saveself_test")) {
        printf("FAIL - vga_init\n");
        return 1;
    }
    if (!init_messages()) {
        printf("FAIL - init_messages\n");
        return 1;
    }

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    wa = CreateWindow(NORMAL, NULL, 5, 5, 10, 30,
                      NULL, NULL, WaProc, VISIBLE);
    set_initializing(FALSE);

    CHECK(app != NULL && wa != NULL, "windows created");
    if (app == NULL || wa == NULL)
        return 1;

    /* wa paints "HELLO" at absolute row 6, cols 5-9 */
    SendMessage(wa, SETFOCUS, TRUE, 0);
    CHECK(cellch(6, 5) == 'H' && cellch(6, 9) == 'O',
          "underlying window painted HELLO");

    /* --- test 1: in-place repaint under a SAVESELF window --- */
    /* ws covers rows 6-9, cols 7-18: its save captures the 'L','L','O'
       cells of HELLO plus blanks */
    ws = CreateWindow(NORMAL, NULL, 7, 6, 4, 12,
                      NULL, NULL, NULL, VISIBLE | SAVESELF);
    CHECK(ws != NULL, "SAVESELF window created");
    CHECK(ws->videosave != NULL, "videosave captured on show");

    /* repaint wa with new text: writes land under ws and must
       invalidate its saved buffer */
    SendMessage(wa, (MESSAGE)9999, (PARAM)"WORLD", 0);
    CHECK(ws->videosave == NULL,
          "underlying repaint invalidated videosave");

    SendMessage(ws, HIDE_WINDOW, 0, 0);
    CHECK(cellch(6, 7) == 'R' && cellch(6, 9) == 'D',
          "hide repainted current content, not stale save");

    /* --- test 2: text-grid resize invalidates saved buffers --- */
    strcpy(wa_text, "HELLO");
    SendMessage(wa, PAINT, 0, TRUE);

    ws2 = CreateWindow(NORMAL, NULL, 7, 6, 4, 12,
                       NULL, NULL, NULL, VISIBLE | SAVESELF);
    CHECK(ws2 != NULL && ws2->videosave != NULL,
          "second SAVESELF window captured save");

    /* change the logical text WITHOUT repainting: only a repaint
       path can reveal the difference, so a stale PutVideoBuffer
       restore would show HELLO while PaintOverLappers shows WORLD */
    SendMessage(wa, (MESSAGE)9998, (PARAM)"WORLD", 0);

    /* resize the text grid: the saved buffer's SCREENWIDTH/HEIGHT
       snapshot no longer matches */
    CHECK(vga_set_size(100, 30), "grid resized to 100x30");

    SendMessage(ws2, HIDE_WINDOW, 0, 0);
    CHECK(cellch(6, 7) == 'R' && cellch(6, 9) == 'D',
          "hide after resize repainted, not stale restore");
    CHECK(ws2->videosave == NULL, "stale save discarded on hide");

    /* --- test 3: nested SAVESELF windows (file dialog + help) --- */
    /* ws3 covers wa's text; ws4 (the "help" dialog) covers part of
       ws3. Showing ws4 must invalidate ws3's saved background;
       hiding ws4 restores ws3's pixels; hiding ws3 must then
       repaint wa - not leave ws3's ghost. */
    strcpy(wa_text, "HELLO");
    SendMessage(wa, PAINT, 0, TRUE);

    ws = CreateWindow(NORMAL, NULL, 5, 6, 6, 20,
                      NULL, NULL, DlgProc, VISIBLE | SAVESELF);
    CHECK(ws != NULL && ws->videosave != NULL,
          "outer SAVESELF window captured save");
    ws2 = CreateWindow(NORMAL, NULL, 8, 8, 4, 10,
                       NULL, NULL, DlgProc, VISIBLE | SAVESELF);
    CHECK(ws2 != NULL && ws2->videosave != NULL,
          "inner SAVESELF window captured save");
    CHECK(ws->videosave == NULL,
          "inner show invalidated outer videosave");

    SendMessage(ws2, CLOSE_WINDOW, TRUE, 0);
    SendMessage(ws, CLOSE_WINDOW, TRUE, 0);
    /* wa's HELLO at row 6 cols 5-9 must be restored */
    CHECK(cellch(6, 5) == 'H' && cellch(6, 9) == 'O',
          "nested hide repainted underlying window, no ghost");

    /* --- test 4: sibling repaint after nested SAVESELF close ---
       A SAVESELF dialog (dlg) over several sibling windows, with a
       second SAVESELF window (hw, the "help" dialog) shown and
       closed over it. Showing hw invalidates dlg's saved background,
       so dlg's hide must use PaintOverLappers, which repaints every
       window in the ancestor subtrees that overlaps the dialog's
       former rect. */
    wa1 = CreateWindow(NORMAL, NULL, 2, 2, 20, 10,
                       (void *)"A", NULL, FillProc, VISIBLE);
    wa2 = CreateWindow(NORMAL, NULL, 4, 6, 20, 6,
                       (void *)"B", NULL, FillProc, VISIBLE);
    /* wa3 overlaps nothing relevant; it is the last sibling before
       the dialogs, so a HiddenWindow clobber leaves it as the
       reference rect for every later PaintOver */
    wa3 = CreateWindow(NORMAL, NULL, 60, 20, 15, 4,
                       (void *)"C", NULL, FillProc, VISIBLE);
    /* app background under where the dialog will sit (row 13 is
       covered by no sibling window) */
    bg = cellch(13, 7);
    dlg = CreateWindow(NORMAL, NULL, 6, 10, 8, 6,
                       NULL, NULL, DlgProc, VISIBLE | SAVESELF);
    CHECK(wa1 != NULL && wa2 != NULL && wa3 != NULL &&
          dlg != NULL && dlg->videosave != NULL,
          "test4 windows created, dialog save captured");

    /* the "help" dialog: SAVESELF, overlapping dlg */
    hw = CreateWindow(NORMAL, NULL, 8, 11, 6, 6,
                      NULL, NULL, DlgProc, VISIBLE | SAVESELF);
    CHECK(hw != NULL && hw->videosave != NULL,
          "help window captured save over dialog");
    CHECK(dlg->videosave == NULL,
          "help show invalidated dialog videosave");

    /* close the help window: its save restores the dialog pixels */
    SendMessage(hw, CLOSE_WINDOW, TRUE, 0);
    CHECK(cellch(11, 6) == 'D', "help close restored dialog pixels");

    /* close the file dialog: siblings must be repainted */
    SendMessage(dlg, CLOSE_WINDOW, TRUE, 0);
    /* rows 10-11 cols 6-13: wa2 is topmost -> 'B' */
    CHECK(cellch(10, 7) == 'B' && cellch(11, 7) == 'B' &&
          cellch(11, 6) == 'B',
          "dialog close repainted topmost sibling, no ghost");
    /* rows 12-15: only the application background remains */
    CHECK(cellch(13, 7) == bg && cellch(15, 7) == bg,
          "dialog close restored application background");
    /* wa1-only area must be untouched (col 3 is left of wa2) */
    CHECK(cellch(6, 3) == 'A', "uncovered sibling pixels intact");

    /* close test-4 windows so they don't pollute test 5's screen */
    SendMessage(wa1, CLOSE_WINDOW, TRUE, 0);
    SendMessage(wa2, CLOSE_WINDOW, TRUE, 0);
    SendMessage(wa3, CLOSE_WINDOW, TRUE, 0);

    /* --- test 5: real DIALOG windows (file dialog + help) ---
       Same scenario as test 4 but with actual DIALOG-class windows
       using DialogProc and child controls, matching the production
       file-open/help dialogs. The dialogs are created non-modally
       (so the test isn't blocked in a modal loop) and SAVESELF is
       added manually with a hide/show cycle to capture the video
       save, exactly as a modal DialogBox would. */
    /* memopad-style EDITBOX document window under the dialog area,
       filled with recognizable text */
    {
        int i;
        doc_text[0] = '\0';
        for (i = 0; i < 15; i++) {
            char ln[80];
            sprintf(ln, "document line %02d 0123456789abcdefghij\n", i);
            strcat(doc_text, ln);
        }
    }
    /* doc is deliberately narrower than the dialog: when the dialog
       closes, focus returns to the doc which repaints only its own
       client area - the part of the dialog it does not cover keeps
       whatever the (possibly poisoned) video save restored */
    doc = CreateWindow(EDITBOX, "doc", 4, 7, 16, 20,
                       NULL, NULL, NULL,
                       VISIBLE | SHADOW | HASBORDER | VSCROLLBAR |
                       HSCROLLBAR | MULTILINE);
    CHECK(doc != NULL, "editbox document window created");
    if (doc != NULL) {
        SendMessage(doc, SETTEXT, (PARAM)doc_text, 0);
        SendMessage(doc, PAINT, 0, TRUE);
    }
    /* sanity: document text is on screen before the dialog opens */
    CHECK(cellch(9, 5) == 'd', "document text painted before dialog");

    /* snapshot the screen region the dialog will cover so we can
       verify it is restored cell-for-cell (doc text + fills) */
    static char snap[24][80];
    {
        int r, c;
        for (r = 8; r <= 20; r++)
            for (c = 6; c <= 46; c++)
                snap[r][c] = (char)cellch(r, c);
    }
    fdlg = CreateWindow(DIALOG, "Open", 6, 8, 12, 40,
                        &T4FileDB, NULL, DialogProc, VISIBLE);
    CHECK(fdlg != NULL, "file-style dialog created");
    /* give it the modal-dialog SAVESELF behavior */
    AddAttribute(fdlg, SAVESELF);
    SendMessage(fdlg, HIDE_WINDOW, 0, 0);
    SendMessage(fdlg, SHOW_WINDOW, 0, 0);
    CHECK(fdlg->videosave != NULL, "file dialog videosave captured");
    hdlg = CreateWindow(DIALOG, "Help", 10, 10, 6, 20,
                        &T4HelpDB, NULL, DialogProc, VISIBLE);
    CHECK(hdlg != NULL, "help-style dialog created");
    AddAttribute(hdlg, SAVESELF);
    SendMessage(hdlg, HIDE_WINDOW, 0, 0);
    SendMessage(hdlg, SHOW_WINDOW, 0, 0);
    CHECK(hdlg->videosave != NULL, "help dialog videosave captured");
    CHECK(fdlg->videosave == NULL,
          "help dialog invalidated file dialog videosave");

    SendMessage(hdlg, CLOSE_WINDOW, TRUE, 0);

    /* Simulate the focus return that follows the help dialog
       closing in production: a file-dialog control receives
       SETFOCUS while inFocus is a window outside the dialog.
       ControlProc answers with SHOW_WINDOW on the dialog; if the
       dialog's videosave was freed (by the help dialog) the show
       must NOT recapture the dialog's own pixels as its save. */
    {
        WINDOW fc = ControlWindow(&T4FileDB, 101);
        CHECK(fc != NULL, "file dialog control found");
        inFocus = doc;   /* outside the dialog, like the doc window
                            that owned focus before the dialog opened */
        SendMessage(fc, SETFOCUS, TRUE, 0);
        CHECK(fdlg->videosave == NULL,
              "focus return did not recapture dialog pixels");
    }

    SendMessage(fdlg, CLOSE_WINDOW, TRUE, 0);

    /* every cell in the former dialog rect must match the snapshot:
       document text, sibling fills, or background - no ghost. The
       doc only repaints its own client area on focus return, so any
       poisoned save would leave dialog pixels in the uncovered
       right portion of the dialog rect */
    {
        int r, c, bad = 0;
        for (r = 8; r <= 20; r++)
            for (c = 6; c <= 46; c++)
                if (cellch(r, c) != (unsigned char)snap[r][c])
                    bad++;
        CHECK(bad == 0, "dialog area restored cell-for-cell, no ghost");
    }

    vga_set_size(80, 25);
    vga_shutdown();

    if (failures) {
        printf("%d FAILURE(S)\n", failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}
