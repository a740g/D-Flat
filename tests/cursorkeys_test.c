/* cursorkeys_test.c - headless verification of editbox cursor-key
   semantics: goal-column memory across vertical moves, Windows-style
   collapse of an active selection before cursor movement, and
   single-line up/down mapping to left/right. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>
#include <string.h>

void PrepFileMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepEditMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepSearchMenu(void *w, struct Menu *mnu) { (void)w; (void)mnu; }

/* one application window is shared by all tests: ApplicationWindow
   is a singleton, so each TEST must not create its own */
static WINDOW g_app;

static WINDOW mkbox(int multiline, int top)
{
    return CreateWindow(EDITBOX, "EB",
                        0, top, 12, 32,
                        NULL, g_app, NULL,
                        SHADOW | MINMAXBOX | CONTROLBOX |
                        MOVEABLE | HASBORDER | SIZEABLE |
                        (multiline ? MULTILINE : 0) | VISIBLE);
}

TEST multiline_goal_column(void)
{
    WINDOW eb;

    /* lines: "aaaaa"(5) "bb"(2) "ccccc"(5) */
    eb = mkbox(TRUE, 0);
    ASSERT(eb != NULL);
    SendMessage(eb, SETTEXT, (PARAM)"aaaaa\nbb\nccccc\n", 0);
    SendMessage(eb, SETFOCUS, TRUE, 0);

    SendMessage(eb, KEYBOARD, END, 0);      /* line0 col5 */
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 5);

    SendMessage(eb, KEYBOARD, DN, 0);       /* short line clamps to 2 */
    ASSERT(eb->CurrLine == 1 && eb->CurrCol == 2);
    SendMessage(eb, KEYBOARD, DN, 0);       /* goal column restores 5 */
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 5);
    SendMessage(eb, KEYBOARD, UP, 0);
    SendMessage(eb, KEYBOARD, UP, 0);
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 5);

    /* a horizontal move clears the goal */
    SendMessage(eb, KEYBOARD, BS, 0);       /* col4, goal cleared */
    SendMessage(eb, KEYBOARD, DN, 0);       /* new goal = 4 */
    SendMessage(eb, KEYBOARD, DN, 0);
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 4);
    PASS();
}

TEST selection_collapses_before_cursor_move(void)
{
    WINDOW eb;

    eb = mkbox(TRUE, 0);
    ASSERT(eb != NULL);
    SendMessage(eb, SETTEXT, (PARAM)"aaaaa\nbb\nccccc\n", 0);
    SendMessage(eb, SETFOCUS, TRUE, 0);

    /* mark (0,2)-(1,1); plain FWD collapses to the end, no move */
    MarkTextBlock(eb, 0, 2, 1, 1);
    SendMessage(eb, KEYBOARD, FWD, 0);
    ASSERT(eb->CurrLine == 1 && eb->CurrCol == 1);
    ASSERT_FALSE(TextBlockMarked(eb));

    /* mark again; DN collapses to end then moves down one line */
    MarkTextBlock(eb, 0, 2, 1, 1);
    SendMessage(eb, KEYBOARD, DN, 0);
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 1);

    /* reversed marks; BS collapses to the start, no move */
    MarkTextBlock(eb, 1, 1, 0, 2);
    SendMessage(eb, KEYBOARD, BS, 0);
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 2);
    ASSERT_FALSE(TextBlockMarked(eb));
    PASS();
}

TEST single_line_up_down_as_left_right(void)
{
    WINDOW eb2;
    int i;

    eb2 = mkbox(FALSE, 14);
    ASSERT(eb2 != NULL);
    SendMessage(eb2, SETTEXT, (PARAM)"hello world", 0);
    SendMessage(eb2, SETFOCUS, TRUE, 0);
    SendMessage(eb2, KEYBOARD, HOME, 0);
    for (i = 0; i < 5; i++)
        SendMessage(eb2, KEYBOARD, FWD, 0);
    ASSERT_EQ(5, eb2->CurrCol);
    SendMessage(eb2, KEYBOARD, DN, 0);
    ASSERT_EQ(6, eb2->CurrCol);
    SendMessage(eb2, KEYBOARD, UP, 0);
    ASSERT_EQ(5, eb2->CurrCol);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    if (!vga_init("cursorkeys_test") || !init_messages())
        return EXIT_FAILURE;
    set_initializing(TRUE);
    g_app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                         NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (g_app == NULL)
        return EXIT_FAILURE;

    RUN_TEST(multiline_goal_column);
    RUN_TEST(selection_collapses_before_cursor_move);
    RUN_TEST(single_line_up_down_as_left_right);
    GREATEST_MAIN_END();
}
