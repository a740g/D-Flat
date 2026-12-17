/* editfunc_test.c - headless verification of the editbox text-block
   helpers ported from upstream D-Flat: UpCaseMarked, DownCaseMarked,
   StatsForMarked. Scratch structural test; only the window fields the
   helpers touch are populated. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "dflat.h"
#include "greatest.h"

static struct window *mkedit(const char *s, unsigned int *tp, int wlines)
{
    struct window *w = calloc(1, sizeof *w);
    w->text = malloc(strlen(s) + 1);
    strcpy(w->text, s);
    w->TextPointers = tp;
    w->wlines = wlines;
    return w;
}

TEST upcase_marked_range(void)
{
    /* "hello\nworld\nfoo\n" -> line offsets 0,6,12 */
    static unsigned int tp[4];
    struct window *w;

    tp[0] = 0; tp[1] = 6; tp[2] = 12; tp[3] = 0;

    /* mark from line0 col1 ('e') to line1 col3 ('l' excl -> covers
       "ello\nwor") */
    w = mkedit("hello\nworld\nfoo\n", tp, 3);
    w->BlkBegLine = 0; w->BlkBegCol = 1;
    w->BlkEndLine = 1; w->BlkEndCol = 3;
    UpCaseMarked(w);
    ASSERT_STR_EQ("hELLO\nWORld\nfoo\n", w->text);
    free(w->text); free(w);
    PASS();
}

TEST upcase_marked_reversed_ends(void)
{
    static unsigned int tp[4];
    struct window *w;

    tp[0] = 0; tp[1] = 6; tp[2] = 12; tp[3] = 0;

    w = mkedit("hello\nworld\nfoo\n", tp, 3);
    w->BlkBegLine = 1; w->BlkBegCol = 3;
    w->BlkEndLine = 0; w->BlkEndCol = 1;
    UpCaseMarked(w);
    ASSERT_STR_EQ("hELLO\nWORld\nfoo\n", w->text);
    free(w->text); free(w);
    PASS();
}

TEST downcase_marked_range(void)
{
    static unsigned int tp[4];
    struct window *w;

    tp[0] = 0; tp[1] = 6; tp[2] = 12; tp[3] = 0;

    w = mkedit("HeLLo\nWoRlD\n", tp, 2);
    tp[1] = 6;
    w->BlkBegLine = 0; w->BlkBegCol = 0;
    w->BlkEndLine = 1; w->BlkEndCol = 5;
    DownCaseMarked(w);
    ASSERT_STR_EQ("hello\nworld\n", w->text);
    free(w->text); free(w);
    PASS();
}

TEST stats_for_marked(void)
{
    static unsigned int tp[4];
    struct window *w;
    unsigned b = 0, wd = 0, ln = 0;

    tp[0] = 0; tp[1] = 8; tp[2] = 12; tp[3] = 0;

    w = mkedit("one two\nthree four five\n", tp, 2);
    w->BlkBegLine = 0; w->BlkBegCol = 0;
    w->BlkEndLine = 1; w->BlkEndCol = 15; /* whole text minus NUL */
    StatsForMarked(w, &b, &wd, &ln);
    ASSERT_EQ(23u, b);
    ASSERT_EQ(5u, wd);
    ASSERT_EQ(1u, ln);

    /* unmarked block -> all zero */
    b = wd = ln = 9;
    ClearTextBlock(w);
    StatsForMarked(w, &b, &wd, &ln);
    ASSERT_EQ(0u, b);
    ASSERT_EQ(0u, wd);
    ASSERT_EQ(0u, ln);

    free(w->text); free(w);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(upcase_marked_range);
    RUN_TEST(upcase_marked_reversed_ends);
    RUN_TEST(downcase_marked_range);
    RUN_TEST(stats_for_marked);
    GREATEST_MAIN_END();
}
