#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/stdlib/stdbool.h"
#include "header/text/framebuffer.h"
#include "header/cpu/interrupt.h"
#include "header/cpu/idt.h"
#include "header/driver/keyboard.h"
#include "header/driver/disk.h"
#include "header/cpu/portio.h"
#include "header/filesystem/ext2.h"


void kernel_setup(void) {
    // uint32_t a;
    // uint32_t volatile b = 0x0000BABE;
    // __asm__("mov $0xCAFE0000, %0" : "=r"(a));
	
	// load_gdt(&_gdt_gdtr);
	
	// framebuffer_clear();
	// framebuffer_write(3, 8,  'H', 0, 0xF);
    // framebuffer_write(3, 9,  'a', 0, 0xF);
    // framebuffer_write(3, 10, 'i', 0, 0xF);
    // framebuffer_write(3, 11, '!', 0, 0xF);
    // framebuffer_set_cursor(3, 10);
	
    // while (true) b += 1;

    load_gdt(&_gdt_gdtr);

    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    
    // int row = 0, col = 0;
    // keyboard_state_activate();
    // while (true) {
    //     char c;
    //     get_keyboard_buffer(&c);
    //     if (c) {
    //         // Handle backspace
    //         if (c == '\b') {
    //             if (col > 0) {
    //                 col--;
    //                 framebuffer_write(row, col, ' ', 0xF, 0); // Hapus karakter di layar
    //             }
    //         } 
    //         // Handle newline
    //         else if (c == '\n') {
    //             row++;
    //             col = 0;
    //         }
    //         // Handle karakter biasa
    //         else {
    //             framebuffer_write(row, col, c, 0xF, 0);
    //             if (col >= FRAMEBUFFER_WIDTH - 1) {
    //                 row++;
    //                 col = 0;
    //             } else {
    //                 col++;
    //             }
    //         }
    //         framebuffer_set_cursor(row, col);
    //     }
    // }
    // char my_data[512];
    // for (int i = 0; i < 512; i++){
    //     my_data[i]= 'A'; 
    // }

    // const char* message = "Hello from OS2025!";
    // for (int i = 0; message[i] != '\0'; i++) {
    //     my_data[i] = message[i];
    // }

    // write_blocks(my_data, 0, 1);
    initialize_filesystem_ext2();
    while(1);

}