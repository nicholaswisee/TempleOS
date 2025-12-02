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
#include "header/stdlib/string.h"
#include "header/memory/paging.h"

// ...existing code for print_hex and test_paging...

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    initialize_filesystem_ext2();
    gdt_install_tss();
    set_tss_register();

    // Debug: Show we got here
    framebuffer_print(0, 0, "Kernel started, loading shell...", 0xA, 0);

    // Allocate first 4 MiB virtual memory
    bool alloc_ok = paging_allocate_user_page_frame(&_paging_kernel_page_directory, (uint8_t*) 0);
    if (!alloc_ok) {
        framebuffer_print(1, 0, "Failed to allocate user page!", 0xC, 0);
        while(true);
    }
    framebuffer_print(1, 0, "User page allocated at 0x0", 0xA, 0);

    // Write shell into memory
    struct EXT2DriverRequest request = {
        .buf                   = (uint8_t*) 0,
        .name                  = "shell",
        .parent_inode          = 1,
        .buffer_size           = 0x100000,
        .name_len              = 5,
        .is_directory          = false,  // Make sure this is set!
    };
    
    framebuffer_print(2, 0, "Calling read()...", 0xF, 0);
    
    int8_t read_result = read(request);
    
    framebuffer_print(3, 0, "Read result: ", 0xF, 0);
    if (read_result == 0) {
        framebuffer_print(3, 13, "SUCCESS", 0xA, 0);
    } else {
        char err_str[4] = {0};
        if (read_result < 0) {
            err_str[0] = '-';
            err_str[1] = '0' + (-read_result);
        } else {
            err_str[0] = '0' + read_result;
        }
        framebuffer_print(3, 13, err_str, 0xC, 0);
        
        // Print what each error means
        framebuffer_print(4, 0, "Error meanings:", 0xE, 0);
        framebuffer_print(5, 0, " 1 = Not a file (is directory)", 0x7, 0);
        framebuffer_print(6, 0, " 2 = Not enough buffer", 0x7, 0);
        framebuffer_print(7, 0, " 3 = Not found", 0x7, 0);
        framebuffer_print(8, 0, "-1 = Unknown/Invalid", 0x7, 0);
        
        while(true);
    }

    // Set TSS $esp pointer and jump into shell 
    framebuffer_print(4, 0, "Jumping to user mode...", 0xA, 0);
    set_tss_kernel_current_stack();
    kernel_execute_user_program((uint8_t*) 0);

    while (true);
}