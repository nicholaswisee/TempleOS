global loader                        ; the entry symbol for ELF
global load_gdt                      ; load GDT table
global set_tss_register              ; set tss register to GDT entry
extern kernel_setup                  ; kernel
extern _paging_kernel_page_directory ; kernel page directory

KERNEL_VIRTUAL_BASE equ 0xC0000000    ; kernel virtual memory
KERNEL_STACK_SIZE equ 2097152         ; size of stack in bytes
MAGIC_NUMBER      equ 0x1BADB002      ; define the magic number constant
FLAGS             equ 0x0             ; multiboot flags
CHECKSUM          equ -MAGIC_NUMBER   ; calculate the checksum
                                      ; (magic number + checksum + flags should equal 0)

section .bss
align 4                              ; align at 4 bytes
kernel_stack:                        ; label points to beginning of memory
    resb KERNEL_STACK_SIZE           ; reserve stack for the kernel

section .multiboot                   ; GNU GRUB Multiboot header
align 4                              ; the code must be 4 byte aligned
    dd MAGIC_NUMBER                  ; write the magic number to the machine code,
    dd FLAGS                         ; the flags,
    dd CHECKSUM                      ; and the checksum


section .setup.text
loader:
    ; Set CR3 to kernel page directory (physical address)
    mov eax, _paging_kernel_page_directory - KERNEL_VIRTUAL_BASE
    mov cr3, eax

    ; Enable 4 MiB pages
    mov eax, cr4
    or  eax, 0x00000010                 ; set CR4.PSE
    mov cr4, eax

    ; Enable paging
    mov eax, cr0
    or  eax, 0x80000000                 ; set CR0.PG
    mov cr0, eax

    ; Jump to higher-half
    lea eax, [loader_virtual]
    jmp eax

loader_virtual:
    ; Remove identity mapping and flush TLB for first page
    mov dword [_paging_kernel_page_directory], 0
    invlpg [0]

    ; Set up stack
    mov esp, kernel_stack + KERNEL_STACK_SIZE

    ; Call kernel C entry point
    call kernel_setup

.halt:
    hlt
    jmp .halt


section .text                            ; start of the text (code) section
; More details: https://en.wikibooks.org/wiki/X86_Assembly/Protected_Mode
load_gdt:
    cli
    mov  eax, [esp+4]
    lgdt [eax] ; Load GDT from GDTDescriptor, eax at this line will point GDTR location

    ; Set bit-0 (Protection Enable bit-flag) in Control Register 0 (CR0)
    ; This is optional, as usually GRUB already start with protected mode flag enabled
    mov  eax, cr0
    or   eax, 1
    mov  cr0, eax

    ; Far jump to update cs register
    ; Warning: Invalid GDT will raise exception in following instruction below
    jmp 0x8:flush_cs
flush_cs:
    mov ax, 10h ; Update all segment register
    mov ss, ax
    mov ds, ax
    mov es, ax
    ret

set_tss_register:
    mov ax, 0x28 | 0
    ltr ax
    ret
