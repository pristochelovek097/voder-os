#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "syscalls.h"

int main(void) {
    printf("Starting Native GUI Application...\n");
    
    // Draw background
    draw_rect(50, 50, 500, 350, 0x222222);
    
    // Draw title bar
    draw_rect(52, 52, 496, 25, 0x0055AA);
    
    // Draw content area
    draw_rect(52, 77, 496, 321, 0xFFFFFF);
    
    // Draw a button
    draw_rect(200, 200, 100, 40, 0xDDDDDD);
    
    // Draw inner shadow for button
    draw_rect(202, 202, 96, 36, 0xEEEEEE);
    
    printf("GUI Application is running (press enter to exit)\n");
    
    // Wait for enter
    char buf[10];
    read(0, buf, sizeof(buf));
    
    // Clear screen (rough approximation)
    draw_rect(0, 0, 800, 600, 0x000000);
    /* Add explicit exit syscall because we don't have a standard C library runtime (_start) yet */
    _exit(0);
    return 0;
}
