#ifndef USER_SYSCALL_H 
#define USER_SYSCALL_H

#include "header/process/process.h"
// Syscall numbers - must match kernel's interrupt.c
#define SYS_READ          0
#define SYS_READ_DIR      1
#define SYS_WRITE         2
#define SYS_DELETE        3
#define SYS_GET_KEYBOARD  4
#define SYS_PUTCHAR       5
#define SYS_PUTSTRING     6
#define SYS_ACTIVATE_KB   7
#define SYS_GET_DIR_ENTRY 11
#define SYS_GET_TIME 64
#define SYS_SHOW_CLOCK 69
#define SYS_SPEAKER_PLAY 70
#define SYS_SPEAKER_STOP 71
#define SYS_SPEAKER_BEEP 72

// Speaker note definitions for user programs
#define NOTE_C4     262
#define NOTE_D4     294
#define NOTE_E4     330
#define NOTE_F4     349
#define NOTE_G4     392
#define NOTE_A4     440
#define NOTE_B4     494
#define NOTE_C5     523




void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);



#endif 