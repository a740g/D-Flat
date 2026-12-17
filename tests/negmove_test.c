/* negmove_test.c - scratch repro: window dragged partially off
 * the left/top edges must still paint its visible portion. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
#include <stdio.h>
#include <string.h>

void PrepFileMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepEditMenu(void *w, struct Menu *mnu)   { (void)w; (void)mnu; }
void PrepSearchMenu(void *w, struct Menu *mnu) { (void)w; (void)mnu; }

static int cellch(int row, int col)
{
    return (int)(vga_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

static int cellattr(int row, int col)
{
    return (int)(vga_read_char((uint16_t)row, (uint16_t)col) >> 8);
}

static void dumpattr(int r, int c1, int c2)
{
    int c;
    for (c = c1; c <= c2; c++)
        printf("%02x ", cellattr(r, c));
    putchar('\n');
}

static void dump(int r1, int c1, int r2, int c2)
{
    int r, c;
    for (r = r1; r <= r2; r++) {
        for (c = c1; c <= c2; c++) {
            int ch = cellch(r, c);
            putchar(ch >= 32 && ch < 127 ? ch : '.');
        }
        putchar('\n');
    }
}

TEST window_moved_partially_offscreen(void)
{
    WINDOW app, eb;
    char *text;
    int i;

    ASSERT(vga_init("negmove_test"));
    ASSERT(init_messages());

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    eb = CreateWindow(EDITBOX, "EB",
                      20, 5, 10, 40,
                      NULL, app, NULL,
                      SHADOW | MINMAXBOX | CONTROLBOX |
                      MOVEABLE | HASBORDER | SIZEABLE |
                      MULTILINE | VISIBLE);
    set_initializing(FALSE);
    ASSERT(app != NULL);
    ASSERT(eb != NULL);

    /* fill with recognizable lines */
    text = DFmalloc(4096);
    text[0] = '\0';
    for (i = 0; i < 30; i++) {
        char line[64];
        snprintf(line, sizeof line, "LINE%02d-ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", i);
        strcat(text, line);
        strcat(text, "\n");
    }
    SendMessage(eb, SETTEXT, (PARAM)text, 0);
    SendMessage(eb, SETFOCUS, TRUE, 0);
    SendMessage(eb, PAINT, 0, TRUE);

    printf("=== before move (rows 3-16, cols 18-62) ===\n");
    dump(3, 18, 16, 62);
    printf("pre-move wasCleared=%d\n", eb->wasCleared);

    /* sanity: does NORMAL's PAINT handler run at positive coords?
       wasCleared should be FALSE before this, TRUE after if it does */
    eb->wasCleared = FALSE;
    SendMessage(eb, PAINT, 0, TRUE);
    printf("after positive PAINT: wasCleared=%d\n", eb->wasCleared);
    eb->wasCleared = FALSE;

    /* mostly off left: lf=-30, width 40 -> cols 0..9 visible */
    SendMessage(eb, MOVE, -30, 5);
    printf("after MOVE: visible=%d wasCleared=%d\n",
           isVisible(eb), eb->wasCleared);
    SendMessage(eb, PAINT, 0, TRUE);
    SendMessage(eb, BORDER, 0, 0);
    printf("after PAINT: wasCleared=%d\n", eb->wasCleared);

    printf("visible=%d wasCleared=%d cond=%d\n",
           isVisible(eb), eb->wasCleared, eb->condition);
    printf("=== after MOVE(-30,5) lf=%d rt=%d tp=%d bt=%d ===\n",
           GetLeft(eb), GetRight(eb), GetTop(eb), GetBottom(eb));
    dump(0, 0, 24, 79);

    /* the window keeps its negative origin and stays visible */
    ASSERT(GetLeft(eb) == -30);
    ASSERT(isVisible(eb));

    /* off the top edge as well */
    SendMessage(eb, MOVE, 20, -3);
    SendMessage(eb, PAINT, 0, TRUE);
    SendMessage(eb, BORDER, 0, 0);
    printf("=== after MOVE(20,-3) lf=%d rt=%d tp=%d bt=%d ===\n",
           GetLeft(eb), GetRight(eb), GetTop(eb), GetBottom(eb));
    dump(0, 15, 12, 65);
    ASSERT(GetTop(eb) == -3);

    /* shadow check: back on screen, then slightly off left.
       shadow row = bt+1, shadow col = rt+1 */
    /* marker under the shadow row so the dimmed copy is visible */
    for (i = 0; i < SCREENWIDTH; i++)
        PutVideoChar(i, GetBottom(eb)+1, 'X');
    SendMessage(eb, MOVE, 20, 5);
    SendMessage(eb, PAINT, 0, TRUE);
    for (i = 0; i < SCREENWIDTH; i++)
        PutVideoChar(i, GetBottom(eb)+1, 'X');
    SendMessage(eb, BORDER, 0, 0);
    printf("=== on-screen lf=20: row bt+1=%d cols %d..%d ===\n",
           GetBottom(eb)+1, GetLeft(eb), GetRight(eb)+1);
    dump(GetBottom(eb)+1, GetLeft(eb), GetBottom(eb)+1, GetRight(eb)+1);
    dumpattr(GetBottom(eb)+1, GetLeft(eb), GetRight(eb)+1);

    SendMessage(eb, MOVE, -3, 5);
    SendMessage(eb, PAINT, 0, TRUE);
    for (i = 0; i < SCREENWIDTH; i++)
        PutVideoChar(i, GetBottom(eb)+1, 'X');
    SendMessage(eb, BORDER, 0, 0);
    printf("=== lf=-3: row bt+1=%d cols 0..%d ===\n",
           GetBottom(eb)+1, GetRight(eb)+1);
    dump(GetBottom(eb)+1, 0, GetBottom(eb)+1, GetRight(eb)+1);
    dumpattr(GetBottom(eb)+1, 0, GetRight(eb)+1);
    /* right-edge shadow column at rt+1 */
    printf("shadow col %d attrs rows %d..%d:\n", GetRight(eb)+1,
           GetTop(eb)+1, GetBottom(eb)-1);
    for (i = GetTop(eb)+1; i <= GetBottom(eb)-1; i++)
        printf("row %d: %02x\n", i, cellattr(i, GetRight(eb)+1));

    /* simulate a live drag: grab titlebar, move mouse */
    SendMessage(eb, MOVE, 20, 5);
    SendMessage(eb, PAINT, 0, TRUE);
    SendMessage(eb, BORDER, 0, 0);
    printf("=== pre-drag lf=%d tp=%d ===\n", GetLeft(eb), GetTop(eb));
    dump(4, 18, 8, 40);
    /* click on titlebar row (tp=5) at col lf+5=25, then drag to (10,8) */
    SendMessage(eb, LEFT_BUTTON, 25, 5);
    printf("WindowMoving=%d\n", WindowMoving);
    SendMessage(eb, MOUSE_MOVED, 10, 8);
    printf("=== after drag MOUSE_MOVED(10,8): lf=%d tp=%d ===\n",
           GetLeft(eb), GetTop(eb));
    dump(6, 8, 12, 30);
    /* release */
    SendMessage(eb, BUTTON_RELEASED, 10, 8);
    printf("WindowMoving=%d lf=%d tp=%d\n",
           WindowMoving, GetLeft(eb), GetTop(eb));

    /* simulate a live resize drag: grab bottom-right corner
       (rt=%d, bt=%d) then drag to (55,20) */
    printf("pre-size rt=%d bt=%d wd=%d ht=%d\n",
           GetRight(eb), GetBottom(eb), WindowWidth(eb), WindowHeight(eb));
    SendMessage(eb, LEFT_BUTTON, GetRight(eb), GetBottom(eb));
    printf("WindowSizing=%d\n", WindowSizing);
    SendMessage(eb, MOUSE_MOVED, 55, 20);
    printf("=== after size MOUSE_MOVED(55,20): rt=%d bt=%d wd=%d ht=%d ===\n",
           GetRight(eb), GetBottom(eb), WindowWidth(eb), WindowHeight(eb));
    dump(7, 5, 21, 57);
    SendMessage(eb, BUTTON_RELEASED, 55, 20);
    printf("WindowSizing=%d rt=%d bt=%d\n",
           WindowSizing, GetRight(eb), GetBottom(eb));

    vga_shutdown();
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(window_moved_partially_offscreen);
    GREATEST_MAIN_END();
}
