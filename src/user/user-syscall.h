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

// Note duration constants (in milliseconds, based on 120 BPM)
#define WHOLE_NOTE 2000
#define HALF_NOTE 1000
#define QUARTER_NOTE 500
#define EIGHTH_NOTE 250
#define SIXTEENTH_NOTE 125
#define DOTTED_QUARTER 750
#define DOTTED_EIGHTH 375

// Music notes frequencies
// Octave 3
#define NOTE_A3     220
#define NOTE_AS3    233
#define NOTE_B3     247
#define NOTE_C3     131
#define NOTE_CS3    139
#define NOTE_D3     147
#define NOTE_DS3    156
#define NOTE_E3     165
#define NOTE_F3     175
#define NOTE_FS3    185
#define NOTE_G3     196
#define NOTE_GS3    208

// Octave 4 (Middle octave)
#define NOTE_C4     262
#define NOTE_CS4    277
#define NOTE_D4     294
#define NOTE_DS4    311
#define NOTE_E4     330
#define NOTE_F4     349
#define NOTE_FS4    370
#define NOTE_G4     392
#define NOTE_GS4    415
#define NOTE_A4     440
#define NOTE_AS4    466
#define NOTE_B4     494

// Octave 5
#define NOTE_C5     523
#define NOTE_CS5    554
#define NOTE_D5     587
#define NOTE_DS5    622
#define NOTE_E5     659
#define NOTE_F5     698
#define NOTE_FS5    740
#define NOTE_G5     784
#define NOTE_GS5    831
#define NOTE_A5     880
#define NOTE_AS5    932
#define NOTE_B5     988

#define NOTE_REST   0

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

void play_note(uint32_t frequency, uint32_t duration);

void delay(uint32_t ms);


#endif 