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
#include "header/process/process.h"
#include "header/process/scheduler.h"
#include "header/driver/speaker.h"

void kernel_setup(void) {
    uint32_t esp;
    asm volatile("mov %%esp, %0" : "=r"(esp));
    if (esp < 0xC0000000) {
        esp += 0xC0000000;
        asm volatile("mov %0, %%esp" : : "r"(esp));
    }
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    initialize_filesystem_ext2();
    gdt_install_tss();
    set_tss_register();


    // Allocate first 4 MiB virtual memory
    struct PageDirectoryEntryFlag user_flag = {
        .present_bit         = 1,
        .write_bit           = 1,
        .user_supervisor_bit = 1,  // User accessible
        .use_pagesize_4_mb   = 1,
    };
    update_page_directory_entry(
        &_paging_kernel_page_directory,
        (void*) 0x0,          // physical address
        (void*) 0x0,          // virtual address
        user_flag
    );
    // uint8_t* shell_buffer = (uint8_t*) 0x100000;

    // Write shell into memory
    struct EXT2DriverRequest request = {
        .buf                   = (void*) 0x0,
        .name                  = "shell",
        .parent_inode          = 1,
        .buffer_size           = 0x3000,
        .name_len              = 5,
        .is_directory          = false,  // Make sure this is set!
    };

    // int32_t ret = process_create_user_process(request);


    // test manual loading shell 
    // read(request);
    // set_tss_kernel_current_stack();
    // kernel_execute_user_program((uint8_t*) 0);


    
    // process_create_user_process(request);
    // paging_use_page_directory(_process_list[0].context.page_directory_virtual_addr);
    // kernel_execute_user_program((void*) 0x0);
    set_tss_kernel_current_stack();
    // kernel_execute_user_program((void*) 0x0);

    process_create_user_process(request); 
    scheduler_init();     
    // scheduler_switch_to_next_process(); 
    paging_use_page_directory(_process_list[0].context.page_directory_virtual_addr);
    process_context_switch(_process_list[0].context);

    while (true);
}
