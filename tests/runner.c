/* runner.c - single test driver for the D-Flat test suite.

   Each tests source file contributes one SUITE (named after the
   file). greatest's command-line filters select what runs, e.g.:

       dflat_tests                 # everything
       dflat_tests -s filedlg      # suites whose name contains "filedlg"
       dflat_tests -t normalize    # tests whose name contains it
       dflat_tests -l              # list tests without running
       dflat_tests -h              # help
*/
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"

SUITE_EXTERN(bars);
SUITE_EXTERN(classifyargs);
SUITE_EXTERN(click);
SUITE_EXTERN(colors);
SUITE_EXTERN(cursor_shape);
SUITE_EXTERN(cursorkeys);
SUITE_EXTERN(dfwrap);
SUITE_EXTERN(editbox);
SUITE_EXTERN(editfunc);
SUITE_EXTERN(filedlg);
SUITE_EXTERN(helpclick);
SUITE_EXTERN(inactive_menu);
SUITE_EXTERN(menukb);
SUITE_EXTERN(minimal);
SUITE_EXTERN(minmax);
SUITE_EXTERN(necorner);
SUITE_EXTERN(negmove);
SUITE_EXTERN(saveself);
SUITE_EXTERN(scrollbox);
SUITE_EXTERN(sysmenuclose);
SUITE_EXTERN(valuebox);
SUITE_EXTERN(wheel);
SUITE_EXTERN(zoom);

GREATEST_MAIN_DEFS();

#define RUN_SUITE_CLEAN(S)                                                                                                                                     \
    do {                                                                                                                                                       \
        testenv_reset();                                                                                                                                       \
        RUN_SUITE(S);                                                                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    GREATEST_MAIN_BEGIN();

    /* dfwrap's dfApplication reads df_app_state()->args during app construction */
    df_app_state()->args = argv;

    /* inactive_menu creates its own APPLICATION window (it needs a
       custom proc to count COMMAND messages). It must run BEFORE
       dfwrap: once dfwrap's dfApplication exists it owns the
       df_app_state()->window singleton, so inactive_menu's window would
       orphan dfwrap's window tree where testenv_reset() cannot
       reach it. Run first, its window is left empty and harmless. */
    RUN_SUITE(inactive_menu);

    /* dfwrap runs next: it creates the dfApplication window, which
       then serves as the shared df_app_state()->window for every other
       suite via testenv_app(). In filtered runs that exclude it, the
       first GUI suite creates a plain APPLICATION window instead. */
    RUN_SUITE_CLEAN(dfwrap);

    RUN_SUITE_CLEAN(bars);
    RUN_SUITE_CLEAN(classifyargs);
    RUN_SUITE_CLEAN(click);
    RUN_SUITE_CLEAN(colors);
    RUN_SUITE_CLEAN(cursor_shape);
    RUN_SUITE_CLEAN(cursorkeys);
    RUN_SUITE_CLEAN(editbox);
    RUN_SUITE_CLEAN(editfunc);
    RUN_SUITE_CLEAN(filedlg);
    RUN_SUITE_CLEAN(helpclick);
    RUN_SUITE_CLEAN(menukb);
    RUN_SUITE_CLEAN(minimal);
    RUN_SUITE_CLEAN(minmax);
    RUN_SUITE_CLEAN(necorner);
    RUN_SUITE_CLEAN(negmove);
    RUN_SUITE_CLEAN(saveself);
    RUN_SUITE_CLEAN(scrollbox);
    RUN_SUITE_CLEAN(sysmenuclose);
    RUN_SUITE_CLEAN(valuebox);
    RUN_SUITE_CLEAN(wheel);
    RUN_SUITE_CLEAN(zoom);

    GREATEST_MAIN_END();
}
