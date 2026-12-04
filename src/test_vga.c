/* Simple test for VGA emulation */
#include "vga_emu.h"
#include <stdio.h>

int main(int argc, char *argv[]) {
    printf("Starting VGA test...\n");
    
    if (!vga_init("VGA Test")) {
        printf("VGA init failed\n");
        return 1;
    }
    
    printf("VGA init successful\n");
    printf("Screen: %dx%d\n", vga_get_width(), vga_get_height());
    
    vga_clear_screen();
    vga_write_string("Hello, VGA!", 10, 30, VGA_ATTR(VGA_WHITE, VGA_BLUE));
    
    int frames = 0;
    while (!vga_should_close() && frames < 100) {
        vga_process_events();
        frames++;
    }
    
    vga_shutdown();
    printf("Test completed\n");
    return 0;
}
