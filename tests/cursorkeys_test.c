/* cursorkeys_test.c - headless verification of editbox cursor-key
   semantics: goal-column memory across vertical moves, Windows-style
   collapse of an active selection before cursor movement, and
   single-line up/down mapping to left/right. */
#include "dflat.h"
#include "df_screen.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>


/* one application window is shared by all tests: df_app_state()->window
   is a singleton, so each TEST must not create its own */
static WINDOW g_app;

static WINDOW mkbox(int multiline, int top)
{
    return df_window_create(EDITBOX, "EB",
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
    eb = mkbox(true, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM)"aaaaa\nbb\nccccc\n", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    df_msg_send(eb, KEYBOARD, END, 0);      /* line0 col5 */
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 5);

    df_msg_send(eb, KEYBOARD, DN, 0);       /* short line clamps to 2 */
    ASSERT(eb->CurrLine == 1 && eb->CurrCol == 2);
    df_msg_send(eb, KEYBOARD, DN, 0);       /* goal column restores 5 */
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 5);
    df_msg_send(eb, KEYBOARD, UP, 0);
    df_msg_send(eb, KEYBOARD, UP, 0);
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 5);

    /* a horizontal move clears the goal */
    df_msg_send(eb, KEYBOARD, BS, 0);       /* col4, goal cleared */
    df_msg_send(eb, KEYBOARD, DN, 0);       /* new goal = 4 */
    df_msg_send(eb, KEYBOARD, DN, 0);
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 4);
    PASS();
}

TEST selection_collapses_before_cursor_move(void)
{
    WINDOW eb;

    eb = mkbox(true, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM)"aaaaa\nbb\nccccc\n", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    /* mark (0,2)-(1,1); plain FWD collapses to the end, no move */
    df_textbox_mark_block(eb, 0, 2, 1, 1);
    df_msg_send(eb, KEYBOARD, FWD, 0);
    ASSERT(eb->CurrLine == 1 && eb->CurrCol == 1);
    ASSERT_FALSE(df_window_text_block_marked(eb));

    /* mark again; DN collapses to end then moves down one line */
    df_textbox_mark_block(eb, 0, 2, 1, 1);
    df_msg_send(eb, KEYBOARD, DN, 0);
    ASSERT(eb->CurrLine == 2 && eb->CurrCol == 1);

    /* reversed marks; BS collapses to the start, no move */
    df_textbox_mark_block(eb, 1, 1, 0, 2);
    df_msg_send(eb, KEYBOARD, BS, 0);
    ASSERT(eb->CurrLine == 0 && eb->CurrCol == 2);
    ASSERT_FALSE(df_window_text_block_marked(eb));
    PASS();
}

TEST single_line_up_down_as_left_right(void)
{
    WINDOW eb2;
    int i;

    eb2 = mkbox(false, 14);
    ASSERT(eb2 != NULL);
    df_msg_send(eb2, SETTEXT, (PARAM)"hello world", 0);
    df_msg_send(eb2, SETFOCUS, true, 0);
    df_msg_send(eb2, KEYBOARD, HOME, 0);
    for (i = 0; i < 5; i++)
        df_msg_send(eb2, KEYBOARD, FWD, 0);
    ASSERT_EQ(5, eb2->CurrCol);
    df_msg_send(eb2, KEYBOARD, DN, 0);
    ASSERT_EQ(6, eb2->CurrCol);
    df_msg_send(eb2, KEYBOARD, UP, 0);
    ASSERT_EQ(5, eb2->CurrCol);
    PASS();
}

SUITE(cursorkeys)
{
    g_app = testenv_app();

    RUN_TEST(multiline_goal_column);
    RUN_TEST(selection_collapses_before_cursor_move);
    RUN_TEST(single_line_up_down_as_left_right);
}
