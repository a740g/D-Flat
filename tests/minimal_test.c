/* Minimal test to check static initialization */
#include "greatest.h"

TEST minimal(void)
{
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(minimal);
    GREATEST_MAIN_END();
}
