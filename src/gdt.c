#include "header/cpu/gdt.h"
#include "header/cpu/interrupt.h"
/**
 * global_descriptor_table, predefined GDT.
 * Table entry order:
 * [0] Null Descriptor
 * [1] Kernel Code Descriptor (selector: 0x08)
 * [2] Kernel Data Descriptor (selector: 0x10)
 * [3] User Code Descriptor   (selector: 0x18)
 * [4] User Data Descriptor   (selector: 0x20)
 * [5] TSS Descriptor         (selector: 0x28)
 */
struct GlobalDescriptorTable global_descriptor_table = {
    .table = {
        // [0] Null Descriptor
        {
            .segment_low       = 0x0000,
            .base_low          = 0x0000,
            .base_mid          = 0x00,
            .type_bit          = 0x0,
            .non_system        = 0,
            .dpl               = 0,
            .present           = 0,
            .limit_high        = 0x0,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 0,
            .granularity       = 0,
            .base_high         = 0x00
        },
        // [1] Kernel Code Descriptor (DPL = 0)
        {
            .segment_low       = 0xFFFF,
            .base_low          = 0x0000,
            .base_mid          = 0x00,
            .type_bit          = 0xA,    // 1010b: code, readable, not conforming
            .non_system        = 1,      // S = 1 (code/data)
            .dpl               = 0,      // DPL = 0 (kernel)
            .present           = 1,
            .limit_high        = 0xF,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 1,      // D/B = 1 (32-bit)
            .granularity       = 1,      // G = 1 (4KB pages)
            .base_high         = 0x00
        },
        // [2] Kernel Data Descriptor (DPL = 0)
        {
            .segment_low       = 0xFFFF,
            .base_low          = 0x0000,
            .base_mid          = 0x00,
            .type_bit          = 0x2,    // 0010b: data, writable
            .non_system        = 1,      // S = 1 (code/data)
            .dpl               = 0,      // DPL = 0 (kernel)
            .present           = 1,
            .limit_high        = 0xF,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 1,
            .granularity       = 1,
            .base_high         = 0x00
        },
        // [3] User Code Descriptor (DPL = 3)
        {
            .segment_low       = 0xFFFF,
            .base_low          = 0x0000,
            .base_mid          = 0x00,
            .type_bit          = 0xA,    // 1010b: code, readable, not conforming
            .non_system        = 1,      // S = 1 (code/data)
            .dpl               = 0x3,    // DPL = 3 (user)
            .present           = 1,
            .limit_high        = 0xF,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 1,      // D/B = 1 (32-bit)
            .granularity       = 1,      // G = 1 (4KB pages)
            .base_high         = 0x00
        },
        // [4] User Data Descriptor (DPL = 3)
        {
            .segment_low       = 0xFFFF,
            .base_low          = 0x0000,
            .base_mid          = 0x00,
            .type_bit          = 0x2,    // 0010b: data, writable
            .non_system        = 1,      // S = 1 (code/data)
            .dpl               = 0x3,    // DPL = 3 (user)
            .present           = 1,
            .limit_high        = 0xF,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 1,
            .granularity       = 1,
            .base_high         = 0x00
        },
        // [5] TSS Descriptor
        {
            .segment_low       = sizeof(struct TSSEntry) & 0xFFFF,
            .base_low          = 0x0000,  // Will be set by gdt_install_tss()
            .base_mid          = 0x00,    // Will be set by gdt_install_tss()
            .type_bit          = 0x9,     // 1001b: 32-bit TSS (Available)
            .non_system        = 0,       // S = 0 (system segment)
            .dpl               = 0,       // DPL = 0
            .present           = 1,
            .limit_high        = (sizeof(struct TSSEntry) >> 16) & 0xF,
            .avl               = 0,
            .long_mode         = 0,
            .default_operation = 1,       // D/B = 1 (32-bit)
            .granularity       = 0,       // G = 0 (byte granularity)
            .base_high         = 0x00     // Will be set by gdt_install_tss()
        },
        // [6] Empty/Reserved
        {0}
    }
};

/**
 * _gdt_gdtr, predefined system GDTR.
 */
struct GDTR _gdt_gdtr = {
    .size    = sizeof(global_descriptor_table) - 1,
    .address = &global_descriptor_table
};


void gdt_install_tss(void) {
    uint32_t base = (uint32_t)&_interrupt_tss_entry;
    global_descriptor_table.table[5].base_high = (base >> 24) & 0xFF;
    global_descriptor_table.table[5].base_mid  = (base >> 16) & 0xFF;
    global_descriptor_table.table[5].base_low  = base & 0xFFFF;
}