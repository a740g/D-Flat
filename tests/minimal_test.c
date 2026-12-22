/* Minimal test to check static initialization */
#include "greatest.h"

TEST minimal_ok(void) {
    PASS();
}

SUITE(minimal) {
    RUN_TEST(minimal_ok);
}
