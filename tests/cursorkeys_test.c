/* cursorkeys_test.c - headless verification of editbox cursor-key
   semantics: goal-column memory across vertical moves, Windows-style
   collapse of an active selection before cursor movement, and
   single-line up/down mapping to left/right. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <string.h>

void PrepFileMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepEditMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepSearchMenu(void *w, struct Menu *mnu) { (void)w; (void)mnu; }

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

static WINDOW mkbox(WINDOW app, int multiline, int top)
{
    return CreateWindow(EDITBOX, "EB",
                        0, top, 12, 32,
                        NULL, app, NULL,
                        SHADOW | MINMAXBOX | CONTROLBOX |
                        MOVEABLE | HASBORDER | SIZEABLE |
                        (multiline ? MULTILINE : 0) | VISIBLE);
}

int main(void)
{
    WINDOW app, eb, eb2;
    int i;

    if (!vga_init("cursorkeys_test")) return 1;
    if (!init_messages()) return 1;

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }

    /* ---------- multiline: goal column ---------- */
    eb = mkbox(app, TRUE, 0);
    if (!eb) { printf("FAIL create eb\n"); return 1; }
    /* lines: "aaaaa"(5) "bb"(2) "ccccc"(5) */
    SendMessage(eb, SETTEXT, (PARAM)"aaaaa\nbb\nccccc\n", 0);
    SendMessage(eb, SETFOCUS, TRUE, 0);

    SendMessage(eb, KEYBOARD, END, 0);      /* line0 col5 */
    CHECK(eb->CurrLine == 0 && eb->CurrCol == 5, "end key to col 5");

    SendMessage(eb, KEYBOARD, DN, 0);       /* short line clamps to 2 */
    CHECK(eb->CurrLine == 1 && eb->CurrCol == 2,
        "dn clamps cursor to short line");
    SendMessage(eb, KEYBOARD, DN, 0);       /* goal column restores 5 */
    CHECK(eb->CurrLine == 2 && eb->CurrCol == 5,
        "dn restores goal column on longer line");
    SendMessage(eb, KEYBOARD, UP, 0);
    SendMessage(eb, KEYBOARD, UP, 0);
    CHECK(eb->CurrLine == 0 && eb->CurrCol == 5,
        "up restores goal column too");

    /* a horizontal move clears the goal */
    SendMessage(eb, KEYBOARD, BS, 0);       /* col4, goal cleared */
    SendMessage(eb, KEYBOARD, DN, 0);       /* new goal = 4 */
    SendMessage(eb, KEYBOARD, DN, 0);
    CHECK(eb->CurrLine == 2 && eb->CurrCol == 4,
        "horizontal move resets goal column");

    /* ---------- selection collapse ---------- */
    /* mark (0,2)-(1,1); plain FWD collapses to the end, no move */
    MarkTextBlock(eb, 0, 2, 1, 1);
    SendMessage(eb, KEYBOARD, FWD, 0);
    CHECK(eb->CurrLine == 1 && eb->CurrCol == 1,
        "fwd collapses selection to its end");
    CHECK(!TextBlockMarked(eb), "block cleared by collapse");

    /* mark again; DN collapses to end then moves down one line */
    MarkTextBlock(eb, 0, 2, 1, 1);
    SendMessage(eb, KEYBOARD, DN, 0);
    CHECK(eb->CurrLine == 2 && eb->CurrCol == 1,
        "dn collapses to end then moves down");

    /* reversed marks; BS collapses to the start, no move */
    MarkTextBlock(eb, 1, 1, 0, 2);
    SendMessage(eb, KEYBOARD, BS, 0);
    CHECK(eb->CurrLine == 0 && eb->CurrCol == 2,
        "bs collapses reversed selection to its start");
    CHECK(!TextBlockMarked(eb), "reversed block cleared");

    /* ---------- single-line: up/down act as left/right ---------- */
    eb2 = mkbox(app, FALSE, 14);
    if (!eb2) { printf("FAIL create eb2\n"); return 1; }
    SendMessage(eb2, SETTEXT, (PARAM)"hello world", 0);
    SendMessage(eb2, SETFOCUS, TRUE, 0);
    SendMessage(eb2, KEYBOARD, HOME, 0);
    for (i = 0; i < 5; i++)
        SendMessage(eb2, KEYBOARD, FWD, 0);
    CHECK(eb2->CurrCol == 5, "single-line cursor at col 5");
    SendMessage(eb2, KEYBOARD, DN, 0);
    CHECK(eb2->CurrCol == 6, "single-line down moves right");
    SendMessage(eb2, KEYBOARD, UP, 0);
    CHECK(eb2->CurrCol == 5, "single-line up moves left");

    printf(fails ? "FAILED %d checks\n" : "all cursorkeys tests passed\n",
           fails);
    return fails != 0;
}
