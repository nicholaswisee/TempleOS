#include "header/cpu/gdt.h"

/**
 * global_descriptor_table, predefined GDT.
 * Initial SegmentDescriptor already set properly according to Intel Manual & OSDev.
 * Table entry : [{Null Descriptor}, {Kernel Code}, {Kernel Data (variable, etc)}, ...].
 */
struct GlobalDescriptorTable global_descriptor_table = {
    .table = {
        {
            .segment_low = 0x0000,
            .base_low    = 0x0000,
            .base_mid    = 0x00,
            .type_bit    = 0x0,
            .non_system  = 0,
            .dpl         = 0,
            .present     = 0,
            .limit_high  = 0x0,
            .avl         = 0,
            .long_mode   = 0,
            .default_operation = 0,
            .granularity = 0,
            .base_high   = 0x00
        },
        {
            .segment_low = 0xFFFF,      /* Limit low 16 bits (0xFFFF) */
            .base_low    = 0x0000,      /* Base low 16 bits */
            .base_mid    = 0x00,        /* Base mid 8 bits */
            .type_bit    = 0xA,         /* 1010b -> code, readable, not conforming */
            .non_system  = 1,           /* S = 1 (code/data) */
            .dpl         = 0,           /* Descriptor Privilege Level = 0 (kernel) */
            .present     = 1,           /* Present */
            .limit_high  = 0xF,         /* Top 4 bits of limit (20-bit limit) */
            .avl         = 0,
            .long_mode   = 0,           /* L = 0 (not x86_64 code) */
            .default_operation = 1,     /* D/B = 1 -> 32-bit segment */
            .granularity = 1,           /* G = 1 -> limit is in 4KB pages */
            .base_high   = 0x00         /* Base high 8 bits */
        },
        {
			.segment_low = 0xFFFF,      /* Limit low 16 bits */
            .base_low    = 0x0000,      /* Base low 16 bits */
            .base_mid    = 0x00,        /* Base mid 8 bits */
            .type_bit    = 0x2,         /* 0010b -> data, writable */
            .non_system  = 1,           /* S = 1 (code/data) */
            .dpl         = 0,           /* DPL = 0 */
            .present     = 1,
            .limit_high  = 0xF,
            .avl         = 0,
            .long_mode   = 0,
            .default_operation = 1,
            .granularity = 1,
            .base_high   = 0x00
        }
    }
};

/**
 * _gdt_gdtr, predefined system GDTR. 
 * GDT pointed by this variable is already set to point global_descriptor_table above.
 * From: https://wiki.osdev.org/Global_Descriptor_Table, GDTR.size is GDT size minus 1.
 */
struct GDTR _gdt_gdtr = {
	.size = sizeof(global_descriptor_table) - 1,
	.address = &global_descriptor_table
};
