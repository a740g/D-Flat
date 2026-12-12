/* editfunc_test.c - headless verification of the editbox text-block
   helpers ported from upstream D-Flat: UpCaseMarked, DownCaseMarked,
   StatsForMarked. Scratch structural test; only the window fields the
   helpers touch are populated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "dflat.h"

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

static struct window *mkedit(const char *s, int *tp, int wlines)
{
    struct window *w = calloc(1, sizeof *w);
    w->text = malloc(strlen(s) + 1);
    strcpy(w->text, s);
    w->TextPointers = tp;
    w->wlines = wlines;
    return w;
}

int main(void)
{
    /* "hello\nworld\nfoo\n" -> line offsets 0,6,12 */
    static int tp[4];
    struct window *w;

    tp[0] = 0; tp[1] = 6; tp[2] = 12; tp[3] = 0;

    /* --- UpCaseMarked over a mid-block range --- */
    w = mkedit("hello\nworld\nfoo\n", tp, 3);
    /* mark from line0 col1 ('e') to line1 col3 ('l' excl -> covers
       "ello\nwor") */
    w->BlkBegLine = 0; w->BlkBegCol = 1;
    w->BlkEndLine = 1; w->BlkEndCol = 3;
    UpCaseMarked(w);
    CHECK(strcmp(w->text, "hELLO\nWORld\nfoo\n") == 0,
        "upcase transforms only the marked range");
    free(w->text); free(w);

    /* --- reversed marks are normalized --- */
    w = mkedit("hello\nworld\nfoo\n", tp, 3);
    w->BlkBegLine = 1; w->BlkBegCol = 3;
    w->BlkEndLine = 0; w->BlkEndCol = 1;
    UpCaseMarked(w);
    CHECK(strcmp(w->text, "hELLO\nWORld\nfoo\n") == 0,
        "upcase works with reversed block ends");
    free(w->text); free(w);

    /* --- DownCaseMarked --- */
    w = mkedit("HeLLo\nWoRlD\n", tp, 2);
    tp[1] = 6;
    w->BlkBegLine = 0; w->BlkBegCol = 0;
    w->BlkEndLine = 1; w->BlkEndCol = 5;
    DownCaseMarked(w);
    CHECK(strcmp(w->text, "hello\nworld\n") == 0,
        "downcase transforms the marked range");
    free(w->text); free(w);

    /* --- StatsForMarked counts lines/words/bytes --- */
    w = mkedit("one two\nthree four five\n", tp, 2);
    tp[1] = 8;
    w->BlkBegLine = 0; w->BlkBegCol = 0;
    w->BlkEndLine = 1; w->BlkEndCol = 15; /* whole text minus NUL */
    {
        unsigned b = 0, wd = 0, ln = 0;
        StatsForMarked(w, &b, &wd, &ln);
        CHECK(b == 23, "stats byte count");
        CHECK(wd == 5, "stats word count");
        CHECK(ln == 1, "stats newline count");
    }
    /* unmarked block -> all zero */
    {
        unsigned b = 9, wd = 9, ln = 9;
        ClearTextBlock(w);
        StatsForMarked(w, &b, &wd, &ln);
        CHECK(b == 0 && wd == 0 && ln == 0,
            "stats empty without a marked block");
    }
    free(w->text); free(w);

    if (fails) { printf("%d FAILURES\n", fails); return 1; }
    printf("all editfunc tests passed\n");
    return 0;
}
