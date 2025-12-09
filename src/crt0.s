global _start
extern main

section .text
_start:
    call main
    mov ebx, eax 
    mov eax, 60
    int 0x30 
    jmp  $

.loop: 
    jmp .loop