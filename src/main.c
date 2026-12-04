/* main.c - Simple test program for D-Flat VGA emulation */

#include "dflat.h"
#include <stdio.h>

/* Stub functions for disabled components - matching dflat.h signatures */
char DFlatApplication[128] = "D-Flat Application";

BOOL DisplayHelp(WINDOW wnd, char *topic) {
    /* Not implemented yet */
    return FALSE;
}

void UnLoadHelpFile(void) {
    /* Not implemented yet */
}

void PrepFileMenu(void *w, struct Menu *mnu) {
    /* Not implemented yet */
}

void PrepEditMenu(void *w, struct Menu *mnu) {
    /* Not implemented yet */
}

void PrepSearchMenu(void *w, struct Menu *mnu) {
    /* Not implemented yet */
}

void PrepWindowMenu(void *w, struct Menu *mnu) {
    /* Not implemented yet */
}

char *ClassNames[] = {
    "Unknown"
};

int HelpBoxProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    return 0;
}

/* Main test function */
int main(int argc, char *argv[]) {
    /* Initialize VGA emulation */
    if (!vga_init("D-Flat VGA Test")) {
        printf("Failed to initialize VGA emulation\n");
        return 1;
    }

    printf("D-Flat VGA emulation initialized successfully\n");
    printf("Screen: %dx%d\n", vga_get_width(), vga_get_height());

    /* Test basic operations */
    vga_clear_screen();
    vga_write_string("Hello, D-Flat!", 10, 30, VGA_ATTR(VGA_WHITE, VGA_BLUE));
    vga_set_cursor(12, 35);
    vga_set_cursor_visible(true);

    /* Event loop - run for a few seconds */
    int frames = 0;
    while (!vga_should_close() && frames < 100) {
        vga_process_events();
        frames++;
    }

    /* Cleanup */
    vga_shutdown();
    printf("Test completed\n");
    return 0;
}
