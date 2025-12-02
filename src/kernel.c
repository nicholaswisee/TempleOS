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

// Helper to print hex number
void print_hex(int row, int col, uint32_t value, uint8_t fg, uint8_t bg) {
    char hex_chars[] = "0123456789ABCDEF";
    char buffer[11] = "0x00000000";
    for (int i = 9; i >= 2; i--) {
        buffer[i] = hex_chars[value & 0xF];
        value >>= 4;
    }
    for (int i = 0; buffer[i] != '\0'; i++) {
        framebuffer_write(row, col + i, buffer[i], fg, bg);
    }
}

void test_paging(void) {
    int row = 2;
    
    // Test 1: Check if paging_allocate_check works
    framebuffer_print(row++, 0, "Test 1: paging_allocate_check(4MB)", 0xF, 0);
    bool can_alloc = paging_allocate_check(PAGE_FRAME_SIZE);
    if (can_alloc) {
        framebuffer_print(row++, 2, "PASS: Can allocate 4MB", 0xA, 0);
    } else {
        framebuffer_print(row++, 2, "FAIL: Cannot allocate 4MB", 0xC, 0);
    }
    
    // Test 2: Allocate a user page frame
    framebuffer_print(row++, 0, "Test 2: Allocate user page at 0x800000", 0xF, 0);
    void *test_vaddr = (void *)0x800000;  // 8MB virtual address
    bool alloc_result = paging_allocate_user_page_frame(&_paging_kernel_page_directory, test_vaddr);
    if (alloc_result) {
        framebuffer_print(row++, 2, "PASS: Page allocated", 0xA, 0);
        
        // Test 3: Try to write to allocated page
        framebuffer_print(row++, 0, "Test 3: Write to allocated page", 0xF, 0);
        volatile uint32_t *test_ptr = (volatile uint32_t *)test_vaddr;
        *test_ptr = 0xDEADBEEF;
        
        if (*test_ptr == 0xDEADBEEF) {
            framebuffer_print(row++, 2, "PASS: Read/Write works", 0xA, 0);
        } else {
            framebuffer_print(row++, 2, "FAIL: Read/Write mismatch", 0xC, 0);
        }
        
        // Test 4: Free the page
        framebuffer_print(row++, 0, "Test 4: Free user page", 0xF, 0);
        bool free_result = paging_free_user_page_frame(&_paging_kernel_page_directory, test_vaddr);
        if (free_result) {
            framebuffer_print(row++, 2, "PASS: Page freed", 0xA, 0);
        } else {
            framebuffer_print(row++, 2, "FAIL: Could not free page", 0xC, 0);
        }
    } else {
        framebuffer_print(row++, 2, "FAIL: Could not allocate page", 0xC, 0);
    }
    
    // Test 5: Create new page directory
    framebuffer_print(row++, 0, "Test 5: Create new page directory", 0xF, 0);
    struct PageDirectory *new_pd = paging_create_new_page_directory();
    if (new_pd != NULL) {
        framebuffer_print(row++, 2, "PASS: New page directory created at:", 0xA, 0);
        print_hex(row++, 4, (uint32_t)new_pd, 0xE, 0);
        
        // Test 6: Free the page directory
        framebuffer_print(row++, 0, "Test 6: Free page directory", 0xF, 0);
        bool free_pd = paging_free_page_directory(new_pd);
        if (free_pd) {
            framebuffer_print(row++, 2, "PASS: Page directory freed", 0xA, 0);
        } else {
            framebuffer_print(row++, 2, "FAIL: Could not free page directory", 0xC, 0);
        }
    } else {
        framebuffer_print(row++, 2, "FAIL: Could not create page directory", 0xC, 0);
    }
    
    framebuffer_print(row + 1, 0, "=== Paging tests complete ===", 0xB, 0);
}

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);           // 1. Load GDT first
    pic_remap();                     // 2. Remap PIC
    initialize_idt();                // 3. Setup IDT
    gdt_install_tss();               // 4. Install TSS base address
    set_tss_register();              // 5. Load TR register
    activate_keyboard_interrupt();   // 6. Enable keyboard
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    initialize_filesystem_ext2();
    framebuffer_print(0, 0, "=== init TSS complete ===", 0xB, 0);
    
    // ... rest of kernel
}