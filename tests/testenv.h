/* testenv.h - shared lazily-initialized test environment for the
   D-Flat greatest suites. vga + the message pump + the singleton
   application window are created on first use so suites run
   correctly in any filtered subset (-s/-t/-x) and in any order. */
#ifndef DF_TESTENV_H
#define DF_TESTENV_H

#include "dflat.h"

#ifdef __cplusplus
extern "C" {
#endif

/* df_screen_init + df_msg_init, once per process. Returns nonzero on
   success; safe to call from every TEST. */
int testenv_init(void);

/* The shared APPLICATION window: returns df_app_state()->window,
   creating a plain APPLICATION window if none exists yet
   (dfwrap's dfApplication may have created it already). */
WINDOW testenv_app(void);

/* df_msg_dispatch() n times. */
void testenv_pump(int n);

/* Close every window under df_app_state()->window and drain the message
   queue, so each suite starts with a clean desktop. No-op when the
   environment was never initialized. */
void testenv_reset(void);

#ifdef __cplusplus
}
#endif

#endif
