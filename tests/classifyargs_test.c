/* classifyargs_test.c - headless verification of ClassifyArgs():
   /option vs file argument splitting, `--` end-of-options, and
   the heuristic that keeps existing files containing slashes
   out of the option list. */
#include "dflat.h"
#include "greatest.h"
#include <stdio.h>
#include <string.h>

TEST plain_files_only(void)
{
    char *fa[8], *oa[8];
    int nopts;
    char *av[] = {"prog", "a.txt", "b.txt"};
    nopts = ClassifyArgs(3, av, fa, oa);
    ASSERT_EQ(0, nopts);
    ASSERT(fa[0] == av[1] && fa[1] == av[2]);
    PASS();
}

TEST options_collected_files_kept(void)
{
    char *fa[8], *oa[8];
    int nopts;
    char *av[] = {"prog", "/R", "-B", "/?", "doc.txt"};
    nopts = ClassifyArgs(5, av, fa, oa);
    ASSERT_EQ(3, nopts);
    ASSERT_STR_EQ("R", oa[0]);
    ASSERT_STR_EQ("B", oa[1]);
    ASSERT_STR_EQ("?", oa[2]);
    ASSERT(fa[0] == av[4]);
    PASS();
}

TEST bare_slash_and_double_dash_not_options(void)
{
    char *fa[8], *oa[8];
    int nopts;
    char *av[] = {"prog", "/", "--", "x"};
    nopts = ClassifyArgs(4, av, fa, oa);
    ASSERT_EQ(0, nopts);
    ASSERT(fa[0] == av[1] && fa[1] == av[3]);
    PASS();
}

TEST double_dash_stops_option_parsing(void)
{
    char *fa[8], *oa[8];
    int nopts;
    char *av[] = {"prog", "/R", "--", "/I", "f"};
    nopts = ClassifyArgs(5, av, fa, oa);
    ASSERT_EQ(1, nopts);
    ASSERT_STR_EQ("R", oa[0]);
    ASSERT(fa[0] == av[3] && fa[1] == av[4]);
    PASS();
}

TEST non_slash_args_are_files(void)
{
    char *fa[8], *oa[8];
    int nopts;
    char *av[] = {"prog", "./sub/dir/file", "/R"};
    nopts = ClassifyArgs(3, av, fa, oa);
    ASSERT(fa[0] == av[1]);
    ASSERT_EQ(1, nopts);
    ASSERT_STR_EQ("R", oa[0]);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(plain_files_only);
    RUN_TEST(options_collected_files_kept);
    RUN_TEST(bare_slash_and_double_dash_not_options);
    RUN_TEST(double_dash_stops_option_parsing);
    RUN_TEST(non_slash_args_are_files);
    GREATEST_MAIN_END();
}
