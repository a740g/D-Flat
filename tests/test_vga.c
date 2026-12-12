/* Simple test for VGA emulation */
#include "vga_emu.h"
#include <stdio.h>

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    printf("Starting VGA test...\n");
    fflush(stdout);

    if (!vga_init("VGA Test")) {
        printf("VGA init failed\n");
        return 1;
    }

    printf("VGA init successful\n");
    printf("Screen: %dx%d\n", vga_get_width(), vga_get_height());
    fflush(stdout);

    vga_clear_screen();
    vga_write_string("Hello, VGA!", 10, 30, VGA_ATTR(VGA_WHITE, VGA_BLUE));

    while (!vga_should_close()) {
        vga_process_events();
        vga_render_display();
    }

    vga_shutdown();
    printf("Test completed\n");
    return 0;
}
