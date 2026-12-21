/* testenv.c - shared lazily-initialized test environment. See
   testenv.h. */
#include "testenv.h"
#include "df_screen.h"

static int env_ready;

int testenv_init(void)
{
    if (!env_ready) {
        if (!df_screen_init("dflat-tests") || !init_messages())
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
    app = ApplicationWindow;
    if (app == NULL) {
        set_initializing(true);
        app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                           NULL, NULL, NULL, VISIBLE);
        set_initializing(false);
    }
    return app;
}

void testenv_pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

void testenv_reset(void)
{
    WINDOW child;
    int i;
    if (!env_ready || ApplicationWindow == NULL)
        return;
    /* Drain pending messages first: the queue may still hold
       messages addressed to windows we are about to close, and
       delivering them afterwards would be a use-after-free. */
    for (i = 0; i < 30; i++)
        dispatch_message();
    /* Close only the app's direct children: CloseWindowMsg cascades
       to descendants itself, in the order each window's proc expects
       (e.g. a combobox closes its drop-down listbox before the
       listbox is freed). The app's own menu/status bars are skipped
       -- they are internal windows the app recreates on SCREEN_RESIZED
       and would be use-after-free'd by CreateMenu/CreateStatusBar. */
    child = FirstWindow(ApplicationWindow);
    while (child != NULL) {
        WINDOW next = NextWindow(child);
        if (child != ApplicationWindow->MenuBarWnd &&
                child != ApplicationWindow->StatusBar)
            SendMessage(child, CLOSE_WINDOW, true, 0);
        child = next;
    }
    for (i = 0; i < 30; i++)
        dispatch_message();
}
