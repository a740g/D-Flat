/* Key-event test: prints RGFW_key values for injected keystrokes.
   Windows-only; compile with -DRGFW_IMPLEMENTATION. */
#include <stdio.h>
#include <stdbool.h>
#define RGFWDEF
#include "RGFW.h"

int main(int argc, char *argv[]) {
    const char *title = argc > 1 ? argv[1] : "KeyTest";
    if (RGFW_init("KeyTest", 0) < 0) { fprintf(stderr, "init failed\n"); return 1; }
    RGFW_window *win = RGFW_createWindow(title, 100, 100, 320, 200,
                                         RGFW_windowCenter);
    if (!win) { fprintf(stderr, "no window\n"); return 1; }
    RGFW_window_setEnabledEvents(win, RGFW_keyEventsFlag |
        RGFW_windowEventsFlag | RGFW_windowCloseFlag);
    RGFW_window_setExitKey(win, RGFW_keyNULL);
    printf("ready\n");
    fflush(stdout);
    RGFW_event event;
    while (RGFW_window_shouldClose(win) == RGFW_FALSE) {
        RGFW_pollEvents();
        while (RGFW_window_checkEvent(win, &event) == RGFW_TRUE) {
            if (event.type == RGFW_keyPressed)
                printf("keyPressed value=%d mod=%d\n",
                       (int)event.key.value, (int)event.key.mod);
            else if (event.type == RGFW_keyReleased)
                printf("keyReleased value=%d\n", (int)event.key.value);
            fflush(stdout);
        }
    }
    RGFW_window_close(win);
    return 0;
}
