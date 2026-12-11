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

/* cell character at absolute text-grid position */
static int cellch(int row, int col)
{
    return (int)(vga_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

int main(void)
{
    WINDOW app, wa, ws, ws2;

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

    vga_set_size(80, 25);
    vga_shutdown();

    if (failures) {
        printf("%d FAILURE(S)\n", failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}
