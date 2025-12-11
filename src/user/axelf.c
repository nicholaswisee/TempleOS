#include "user-syscall.h"

// Convert duration notation (8 = eighth note, 16 = sixteenth, etc.) to milliseconds
uint32_t duration_to_ms(int duration_code) {
  switch(duration_code) {
    case 2:  return HALF_NOTE;
    case 4:  return QUARTER_NOTE;
    case 6:  return DOTTED_QUARTER;
    case 8:  return EIGHTH_NOTE;
    case 16: return SIXTEENTH_NOTE;
    default: return QUARTER_NOTE;
  }
}

void play_axel_f() {
  int line1[] = {
    NOTE_D4, 0, NOTE_F4, NOTE_D4, 0, NOTE_D4, NOTE_G4, NOTE_D4, NOTE_C4,
    NOTE_D4, 0, NOTE_A4, NOTE_D4, 0, NOTE_D4, NOTE_AS4, NOTE_A4, NOTE_F4,
    NOTE_D4, NOTE_A4, NOTE_D5, NOTE_D4, NOTE_C4, 0, NOTE_C4, NOTE_A3, NOTE_E4, NOTE_D4,
    0
  };

  int line1_durations[] = {
    8, 8, 6, 16, 16, 16, 8, 8, 8, 
    8, 8, 6, 16, 16, 16, 8, 8, 8,
    8, 8, 8, 16, 16, 16, 16, 8, 8, 2,
    2
  };

  // Play the melody
  for (int i = 0; i < 29; i++) {
    uint32_t note = line1[i];
    uint32_t duration = duration_to_ms(line1_durations[i]);
    play_note(note, duration);
  }
}

void test_beep() {
  int8_t result;
  syscall(SYS_SPEAKER_BEEP, 0, (uint32_t)&result, 0);
  delay(500);
  syscall(SYS_SPEAKER_STOP, 0, (uint32_t)&result, 0);
}

int main() {
  // Play Axel F theme
  play_axel_f();
  delay(1000);

  return 0;
}
