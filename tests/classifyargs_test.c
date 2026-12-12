/* classifyargs_test.c - headless verification of ClassifyArgs():
   /option vs file argument splitting, `--` end-of-options, and
   the heuristic that keeps existing files containing slashes
   out of the option list. */
#include "dflat.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

int main(void)
{
    char *fa[8], *oa[8];
    int nopts, nfiles;

    /* plain files only */
    {
        char *av[] = {"prog", "a.txt", "b.txt"};
        nopts = ClassifyArgs(3, av, fa, oa);
        CHECK(nopts == 0, "no options reported");
        CHECK(fa[0] == av[1] && fa[1] == av[2], "files preserved in order");
    }

    /* options collected without the leading slash, files kept */
    {
        char *av[] = {"prog", "/R", "-B", "/?", "doc.txt"};
        nopts = ClassifyArgs(5, av, fa, oa);
        CHECK(nopts == 3, "three options counted");
        CHECK(strcmp(oa[0], "R") == 0 &&
              strcmp(oa[1], "B") == 0 &&
              strcmp(oa[2], "?") == 0, "option letters stripped");
        CHECK(fa[0] == av[4], "file arg preserved");
    }

    /* bare slash and double dash are not options */
    {
        char *av[] = {"prog", "/", "--", "x"};
        nopts = ClassifyArgs(4, av, fa, oa);
        CHECK(nopts == 0, "lone slashes not options");
        CHECK(fa[0] == av[1] && fa[1] == av[3], "files after -- kept");
    }

    /* -- stops option parsing; later /R is a file */
    {
        char *av[] = {"prog", "/R", "--", "/I", "f"};
        nopts = ClassifyArgs(5, av, fa, oa);
        CHECK(nopts == 1, "only pre--- option counted");
        CHECK(strcmp(oa[0], "R") == 0, "pre--- option is R");
        CHECK(fa[0] == av[3] && fa[1] == av[4], "post--- args are files");
    }

    /* args not starting with / or - are always files,
       even if they contain slashes */
    {
        char *av[] = {"prog", "./sub/dir/file", "/R"};
        nopts = ClassifyArgs(3, av, fa, oa);
        CHECK(fa[0] == av[1], "relative path is a file");
        CHECK(nopts == 1 && strcmp(oa[0], "R") == 0,
              "/R still an option");
    }

    printf(fails ? "%d failures\n" : "all classifyargs tests passed\n", fails);
    return fails != 0;
}
