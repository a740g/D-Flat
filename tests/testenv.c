/* testenv.c - shared lazily-initialized test environment. See
   testenv.h. */
#include "testenv.h"
#include "df_screen.h"

static int env_ready;

int testenv_init(void)
{
    if (!env_ready) {
        if (!df_screen_init("dflat-tests") || !df_msg_init())
            return 0;
        env_ready = 1;
    }
    return 1;
}

WINDOW testenv_app(void)
{
    WINDOW app;
    if (!testenv_init())
        return NULL;
    app = df_app_state()->window;
    if (app == NULL) {
        df_msg_set_initializing(true);
        app = df_window_create(APPLICATION, NULL, 0, 0, -1, -1,
                           NULL, NULL, NULL, VISIBLE);
        df_msg_set_initializing(false);
    }
    return app;
}

void testenv_pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

void testenv_reset(void)
{
    WINDOW child;
    int i;
    if (!env_ready || df_app_state()->window == NULL)
        return;
    /* Drain pending messages first: the queue may still hold
       messages addressed to windows we are about to close, and
       delivering them afterwards would be a use-after-free. */
    for (i = 0; i < 30; i++)
        df_msg_dispatch();
    /* Close only the app's direct children: CloseWindowMsg cascades
       to descendants itself, in the order each window's proc expects
       (e.g. a combobox closes its drop-down listbox before the
       listbox is freed). The app's own menu/status bars are skipped
       -- they are internal windows the app recreates on SCREEN_RESIZED
       and would be use-after-free'd by CreateMenu/CreateStatusBar. */
    child = df_window_first_child(df_app_state()->window);
    while (child != NULL) {
        WINDOW next = df_window_next_sibling(child);
        if (child != df_app_state()->window->MenuBarWnd &&
                child != df_app_state()->window->StatusBar)
            df_msg_send(child, CLOSE_WINDOW, true, 0);
        child = next;
    }
    for (i = 0; i < 30; i++)
        df_msg_dispatch();
}
