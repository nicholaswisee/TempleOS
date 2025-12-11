#include "user-syscall.h"

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile(
        "int $0x30"
        :
        : "a"(eax), "b"(ebx), "c"(ecx), "d"(edx)
        : "memory"
    );
}

void delay(uint32_t ms) {
  for (volatile uint32_t i = 0; i < ms * 1000; i++)
  {
    for (volatile uint32_t j = 0; j < 100; j++)
    {
      __asm__ volatile("nop");
    }
  }
}

void play_note(uint32_t frequency, uint32_t duration) {
  int8_t result;
  if (frequency == NOTE_REST || frequency == 0) {
    // Rest - just delay
    delay(duration);
  } else {
    syscall(SYS_SPEAKER_PLAY, frequency, (uint32_t)&result, 0);
    delay(duration);
    syscall(SYS_SPEAKER_STOP, 0, (uint32_t)&result, 0);
  }
  delay(20); // Small pause between notes
}