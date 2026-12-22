/* editbox_test.c - headless verification of editbox editing semantics
   driven through real KEYBOARD/COMMAND messages: character insert and
   overwrite, forward/backward delete, block-delete undo, the
   single-slot undo limitation, and read-only gating. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include <string.h>

/* one application window is shared by all tests: df_app_state()->window
   is a singleton, so each TEST must not create its own */
static WINDOW g_app;

static WINDOW mkbox(int top, int attrib) {
    return df_window_create(EDITBOX, "EB", 0, top, 8, 40, NULL, g_app, NULL,
                            SHADOW | MINMAXBOX | CONTROLBOX | MOVEABLE | HASBORDER | SIZEABLE | attrib | VISIBLE);
}

static void type_str(WINDOW eb, const char *s) {
    while (*s)
        df_msg_send(eb, KEYBOARD, *s++, 0);
}

TEST insert_overwrite_and_backspace(void) {
    WINDOW eb = mkbox(0, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "abc", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    /* insert mode: 'X' at col 0 pushes the rest right */
    eb->InsertMode = true;
    df_msg_send(eb, KEYBOARD, HOME, 0);
    df_msg_send(eb, KEYBOARD, 'X', 0);
    ASSERT_STR_EQ("Xabc", df_window_text(eb));

    /* overwrite mode: 'Y' at col 0 replaces 'X' */
    eb->InsertMode = false;
    df_msg_send(eb, KEYBOARD, HOME, 0);
    df_msg_send(eb, KEYBOARD, 'Y', 0);
    ASSERT_STR_EQ("Yabc", df_window_text(eb));

    /* RUBOUT (Ctrl+H) deletes the char before the cursor. Typing at
       end-of-text leaves the editbox's trailing-'\n' sentinel, so the
       buffer is "Yabc\n". */
    df_msg_send(eb, KEYBOARD, END, 0);
    df_msg_send(eb, KEYBOARD, 'Z', 0); /* "YabcZ\n", cursor after Z */
    df_msg_send(eb, KEYBOARD, RUBOUT, 0);
    ASSERT_STR_EQ("Yabc\n", df_window_text(eb));
    PASS();
}

TEST forward_delete(void) {
    WINDOW eb = mkbox(14, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "abc", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    df_msg_send(eb, KEYBOARD, HOME, 0);
    df_msg_send(eb, KEYBOARD, DEL, 0);
    ASSERT_STR_EQ("bc", df_window_text(eb));

    df_msg_send(eb, KEYBOARD, DEL, 0);
    ASSERT_STR_EQ("c", df_window_text(eb));
    PASS();
}

TEST block_delete_then_undo_restores(void) {
    WINDOW eb = mkbox(28, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "hello world", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    /* mark cols 0-5 ("hello"), type over the block -> deletes it */
    df_textbox_mark_block(eb, 0, 0, 0, 5);
    df_msg_send(eb, KEYBOARD, 'x', 0);
    ASSERT_STR_EQ("x world", df_window_text(eb));
    ASSERT(eb->DeletedText != NULL);

    /* undo pastes the deleted text at the *cursor* (col 1, after the
       typed 'x'), not at the original deletion point — the current
       single-slot undo has no position memory */
    df_msg_send(eb, COMMAND, ID_UNDO, 0);
    ASSERT_STR_EQ("xhello world", df_window_text(eb));
    ASSERT(eb->DeletedText == NULL);
    PASS();
}

TEST undo_restores_only_latest_delete(void) {
    WINDOW eb = mkbox(42, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "aaa bbb ccc", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    /* delete "aaa" (cols 0-3) with DEL on the marked block */
    df_textbox_mark_block(eb, 0, 0, 0, 3);
    df_msg_send(eb, KEYBOARD, DEL, 0);
    ASSERT_STR_EQ(" bbb ccc", df_window_text(eb));

    /* delete "bbb" (now cols 1-3) - overwrites the single undo slot */
    df_textbox_mark_block(eb, 0, 1, 0, 4);
    df_msg_send(eb, KEYBOARD, DEL, 0);
    ASSERT_STR_EQ("  ccc", df_window_text(eb));

    /* undo restores only "bbb" at the cursor (col 1); "aaa" is gone */
    df_msg_send(eb, COMMAND, ID_UNDO, 0);
    ASSERT_STR_EQ(" bbb ccc", df_window_text(eb));

    /* a second undo is a no-op: the slot was consumed */
    df_msg_send(eb, COMMAND, ID_UNDO, 0);
    ASSERT_STR_EQ(" bbb ccc", df_window_text(eb));
    PASS();
}

TEST ctrl_z_undo_via_keyboard(void) {
    WINDOW eb = mkbox(56, 0);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "hello world", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    df_textbox_mark_block(eb, 0, 6, 0, 11); /* "world" */
    df_msg_send(eb, KEYBOARD, 'x', 0);
    ASSERT_STR_EQ("hello x\n", df_window_text(eb));

    /* Ctrl+Z routes through KeyboardMsg to ID_UNDO; the deleted text
       is pasted back at the cursor, ahead of the '\n' sentinel */
    df_msg_send(eb, KEYBOARD, CTRL_Z, CTRLKEY);
    ASSERT_STR_EQ("hello xworld\n", df_window_text(eb));
    PASS();
}

TEST readonly_blocks_typing(void) {
    WINDOW eb;
    bool saved = df_editbox_state()->global_readonly;

    eb = mkbox(70, READONLY);
    ASSERT(eb != NULL);
    df_msg_send(eb, SETTEXT, (PARAM) "abc", 0);
    df_msg_send(eb, SETFOCUS, true, 0);

    df_editbox_state()->global_readonly = true;
    df_msg_send(eb, KEYBOARD, END, 0);
    type_str(eb, "X");
    ASSERT_STR_EQ("abc", df_window_text(eb));

    /* cursor keys still work in read-only mode */
    df_msg_send(eb, KEYBOARD, HOME, 0);
    ASSERT_EQ(0, eb->CurrCol);

    df_editbox_state()->global_readonly = saved;
    PASS();
}

SUITE(editbox) {
    g_app = testenv_app();

    RUN_TEST(insert_overwrite_and_backspace);
    RUN_TEST(forward_delete);
    RUN_TEST(block_delete_then_undo_restores);
    RUN_TEST(undo_restores_only_latest_delete);
    RUN_TEST(ctrl_z_undo_via_keyboard);
    RUN_TEST(readonly_blocks_typing);
}
