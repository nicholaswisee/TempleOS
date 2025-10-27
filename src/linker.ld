ENTRY(loader)                /* the name of the entry label */
/* Relocation address 0xC0010000, but load address (physical location) 0x100000 */
SECTIONS {
    . = 0x00100000; /* Load address fisik di 1MB */

    /* Linker variable */
    _linker_kernel_physical_addr_start = .;

    .multiboot ALIGN (0x1000) : {
        *(.multiboot) /* Header GRUB multiboot */
    }

    /* Bagian .setup.text mungkin tidak diperlukan lagi jika paging dihapus */
    /* Jika masih ada, pastikan tidak ada AT clause */
    /* .setup.text ALIGN (0x1000) : { *(.setup.text) } */

    .text ALIGN (0x1000) : {
        *(.text) /* Semua section .text */
    }

    .rodata ALIGN (0x1000) : {
        *(.rodata*) /* Semua section .rodata */
    }

    .data ALIGN (0x1000) : {
        *(.data) /* Semua section .data */
    }

    .bss ALIGN (0x1000) : {
        *(COMMON) /* Semua section COMMON */
        *(.bss)   /* Semua section .bss */
        /* Pastikan path ini benar jika file object ada di 'bin' saat linking */
        bin/kernel-entrypoint.o(.bss)
        _linker_kernel_stack_top = .;
    }

    /* Linker variable */
    _linker_kernel_physical_addr_end = .;
}