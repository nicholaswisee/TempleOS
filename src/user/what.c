#include <stdint.h>
#include <stdbool.h>
#include "badapple_data.h"  

#define SYS_PUTCHAR       5
#define SYS_PUTSTRING     6
#define SYS_GET_KEYBOARD  4
#define SYS_CLS           12
#define SYS_YIELD         61

#define BIOS_WHITE        0x0F
#define BIOS_BLACK        0x00
#define BIOS_LIGHT_GREEN  0x0A

static int strlenn(const char *s) { 
    int l=0; while(s[l]) l++; return l; 
}

static void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile("int $0x30" : : "a"(eax), "b"(ebx), "c"(ecx), "d"(edx) : "memory");
}

static void print_str(const char *str, uint8_t color) {
    syscall(SYS_PUTSTRING, (uint32_t)str, (uint32_t)strlenn(str), color);
}

static void print_char(char c, uint8_t color) {
    syscall(SYS_PUTCHAR, (uint32_t)c, (uint32_t)color, 0);
}

static void clear_screen(void) {
    syscall(SYS_CLS, 0, 0, 0);
}

static void get_key(char *c) {
    syscall(SYS_GET_KEYBOARD, (uint32_t)c, 0, 0);
}

static void yield(void) {
    syscall(SYS_YIELD, 0, 0, 0);
}

static void delay_ms(int ms) {
    int yields = ms / 10;
    if (yields < 1) yields = 1;
    for (int i = 0; i < yields; i++) yield();
}

int main(void) {
    print_str("Bad Apple Player (Embedded)\n", BIOS_LIGHT_GREEN);
    print_str("Press any key to start...\n", BIOS_LIGHT_GREEN);

    char key = 0;
    while (key == 0) {
        get_key(&key);
        yield();
    }

    print_str("Starting playback...\n", BIOS_LIGHT_GREEN);
    delay_ms(1000);

    // Use embedded data
    const uint8_t* data_ptr = badapple_data;
    const uint8_t* end_ptr = badapple_data + BADAPPLE_DATA_SIZE;
    
    int frame_delay = 42; // ~24 FPS

    int frame_count = 0;
    while (data_ptr + 252 <= end_ptr) {
        // Read frame number
        // uint16_t frame_number = data_ptr[0] | (data_ptr[1] << 8);
        data_ptr += 2;

        clear_screen();

        // Draw frame
        for (int y = 0; y < 25; y++) {
            for (int x = 0; x < 80; x++) {
                int pixel_index = y * 80 + x;
                int byte_pos = pixel_index / 8;
                int bit_pos = pixel_index % 8;
                bool pixel_is_set = (data_ptr[byte_pos] & (1 << bit_pos)) != 0;
                char ch = pixel_is_set ? '#' : ' ';
                print_char(ch, pixel_is_set ? BIOS_WHITE : BIOS_BLACK);
            }
            print_char('\n', BIOS_WHITE);
        }
        data_ptr += 250;
        frame_count++;

        delay_ms(frame_delay);
        
        // Early exit check
        char check_key = 0;
        get_key(&check_key);
        if (check_key == 'q' || check_key == 'Q') break;
    }

    clear_screen();
    print_str("\nPlayback complete!\n", BIOS_LIGHT_GREEN);
    
    return 0;
}

// // try test hello world 
// #include "user/user-syscall.h"

// int main(void) {
//     const char *msg = "Hello World!\n";
//     syscall(6, (uint32_t)msg, 12, 0x0E); 
//     while (1); // Prevent exit
//     return 0;
// }