/* negmove_test.c - scratch repro: window dragged partially off
 * the left/top edges must still paint its visible portion. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>

static int cellch(int row, int col) {
    return (int)(df_screen_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

static int cellattr(int row, int col) {
    return (int)(df_screen_read_char((uint16_t)row, (uint16_t)col) >> 8);
}

static void dumpattr(int r, int c1, int c2) {
    int c;
    for (c = c1; c <= c2; c++)
        printf("%02x ", cellattr(r, c));
    putchar('\n');
}

static void dump(int r1, int c1, int r2, int c2) {
    int r, c;
    for (r = r1; r <= r2; r++) {
        for (c = c1; c <= c2; c++) {
            int ch = cellch(r, c);
            putchar(ch >= 32 && ch < 127 ? ch : '.');
        }
        putchar('\n');
    }
}

TEST window_moved_partially_offscreen(void) {
    WINDOW app, cw, eb;
    char *text;
    int i;

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    /* parent the editbox to a plain container rather than the app
       window: app-level windows may not be moved above the menu
       bar, but child windows keep the offscreen freedom this test
       exercises */
    cw = df_window_create(NORMAL, NULL, 0, 0, df_screen_get_height(), df_screen_get_width(), NULL, app, NULL, VISIBLE);
    ASSERT(cw != NULL);
    df_msg_set_initializing(true);
    eb =
        df_window_create(EDITBOX, "EB", 20, 5, 10, 40, NULL, cw, NULL, SHADOW | MINMAXBOX | CONTROLBOX | MOVEABLE | HASBORDER | SIZEABLE | MULTILINE | VISIBLE);
    df_msg_set_initializing(false);
    ASSERT(eb != NULL);

    /* fill with recognizable lines */
    text = df_malloc(4096);
    text[0] = '\0';
    for (i = 0; i < 30; i++) {
        char line[64];
        snprintf(line, sizeof line, "LINE%02d-ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", i);
        strcat(text, line);
        strcat(text, "\n");
    }
    df_msg_send(eb, SETTEXT, (PARAM)text, 0);
    free(text);
    df_msg_send(eb, SETFOCUS, true, 0);
    df_msg_send(eb, PAINT, 0, true);

    printf("=== before move (rows 3-16, cols 18-62) ===\n");
    dump(3, 18, 16, 62);
    printf("pre-move wasCleared=%d\n", eb->wasCleared);

    /* sanity: does NORMAL's PAINT handler run at positive coords?
       wasCleared should be false before this, true after if it does */
    eb->wasCleared = false;
    df_msg_send(eb, PAINT, 0, true);
    printf("after positive PAINT: wasCleared=%d\n", eb->wasCleared);
    eb->wasCleared = false;

    /* mostly off left: lf=-30, width 40 -> cols 0..9 visible */
    df_msg_send(eb, MOVE, -30, 5);
    printf("after MOVE: visible=%d wasCleared=%d\n", df_window_is_visible(eb), eb->wasCleared);
    df_msg_send(eb, PAINT, 0, true);
    df_msg_send(eb, BORDER, 0, 0);
    printf("after PAINT: wasCleared=%d\n", eb->wasCleared);

    printf("visible=%d wasCleared=%d cond=%d\n", df_window_is_visible(eb), eb->wasCleared, eb->condition);
    printf("=== after MOVE(-30,5) lf=%d rt=%d tp=%d bt=%d ===\n", df_window_left(eb), df_window_right(eb), df_window_top(eb), df_window_bottom(eb));
    dump(0, 0, 24, 79);

    /* the window keeps its negative origin and stays visible */
    ASSERT(df_window_left(eb) == -30);
    ASSERT(df_window_is_visible(eb));

    /* off the top edge as well */
    df_msg_send(eb, MOVE, 20, -3);
    df_msg_send(eb, PAINT, 0, true);
    df_msg_send(eb, BORDER, 0, 0);
    printf("=== after MOVE(20,-3) lf=%d rt=%d tp=%d bt=%d ===\n", df_window_left(eb), df_window_right(eb), df_window_top(eb), df_window_bottom(eb));
    dump(0, 15, 12, 65);
    ASSERT(df_window_top(eb) == -3);

    /* shadow check: back on screen, then slightly off left.
       shadow row = bt+1, shadow col = rt+1 */
    /* marker under the shadow row so the dimmed copy is visible */
    for (i = 0; i < df_screen_get_width(); i++)
        df_video_put_char(i, df_window_bottom(eb) + 1, 'X');
    df_msg_send(eb, MOVE, 20, 5);
    df_msg_send(eb, PAINT, 0, true);
    for (i = 0; i < df_screen_get_width(); i++)
        df_video_put_char(i, df_window_bottom(eb) + 1, 'X');
    df_msg_send(eb, BORDER, 0, 0);
    printf("=== on-screen lf=20: row bt+1=%d cols %d..%d ===\n", df_window_bottom(eb) + 1, df_window_left(eb), df_window_right(eb) + 1);
    dump(df_window_bottom(eb) + 1, df_window_left(eb), df_window_bottom(eb) + 1, df_window_right(eb) + 1);
    dumpattr(df_window_bottom(eb) + 1, df_window_left(eb), df_window_right(eb) + 1);

    df_msg_send(eb, MOVE, -3, 5);
    df_msg_send(eb, PAINT, 0, true);
    for (i = 0; i < df_screen_get_width(); i++)
        df_video_put_char(i, df_window_bottom(eb) + 1, 'X');
    df_msg_send(eb, BORDER, 0, 0);
    printf("=== lf=-3: row bt+1=%d cols 0..%d ===\n", df_window_bottom(eb) + 1, df_window_right(eb) + 1);
    dump(df_window_bottom(eb) + 1, 0, df_window_bottom(eb) + 1, df_window_right(eb) + 1);
    dumpattr(df_window_bottom(eb) + 1, 0, df_window_right(eb) + 1);
    /* right-edge shadow column at rt+1 */
    printf("shadow col %d attrs rows %d..%d:\n", df_window_right(eb) + 1, df_window_top(eb) + 1, df_window_bottom(eb) - 1);
    for (i = df_window_top(eb) + 1; i <= df_window_bottom(eb) - 1; i++)
        printf("row %d: %02x\n", i, cellattr(i, df_window_right(eb) + 1));

    /* simulate a live drag: grab titlebar, move mouse */
    df_msg_send(eb, MOVE, 20, 5);
    df_msg_send(eb, PAINT, 0, true);
    df_msg_send(eb, BORDER, 0, 0);
    printf("=== pre-drag lf=%d tp=%d ===\n", df_window_left(eb), df_window_top(eb));
    dump(4, 18, 8, 40);
    /* click on titlebar row (tp=5) at col lf+5=25, then drag to (10,8) */
    df_msg_send(eb, LEFT_BUTTON, 25, 5);
    printf("df_window_state()->moving=%d\n", df_window_state()->moving);
    df_msg_send(eb, MOUSE_MOVED, 10, 8);
    printf("=== after drag MOUSE_MOVED(10,8): lf=%d tp=%d ===\n", df_window_left(eb), df_window_top(eb));
    dump(6, 8, 12, 30);
    /* release */
    df_msg_send(eb, BUTTON_RELEASED, 10, 8);
    printf("df_window_state()->moving=%d lf=%d tp=%d\n", df_window_state()->moving, df_window_left(eb), df_window_top(eb));

    /* simulate a live resize drag: grab bottom-right corner
       (rt=%d, bt=%d) then drag to (55,20) */
    printf("pre-size rt=%d bt=%d wd=%d ht=%d\n", df_window_right(eb), df_window_bottom(eb), df_window_width(eb), df_window_height(eb));
    df_msg_send(eb, LEFT_BUTTON, df_window_right(eb), df_window_bottom(eb));
    printf("df_window_state()->sizing=%d\n", df_window_state()->sizing);
    df_msg_send(eb, MOUSE_MOVED, 55, 20);
    printf("=== after size MOUSE_MOVED(55,20): rt=%d bt=%d wd=%d ht=%d ===\n", df_window_right(eb), df_window_bottom(eb), df_window_width(eb),
           df_window_height(eb));
    dump(7, 5, 21, 57);
    df_msg_send(eb, BUTTON_RELEASED, 55, 20);
    printf("df_window_state()->sizing=%d rt=%d bt=%d\n", df_window_state()->sizing, df_window_right(eb), df_window_bottom(eb));

    PASS();
}

SUITE(negmove) {
    RUN_TEST(window_moved_partially_offscreen);
}
