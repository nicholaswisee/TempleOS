// #include "header/clock/clock.h"
#include "header/user/colors.h"
#include "header/cpu/portio.h"
#include "header/text/framebuffer.h"
#include "user-syscall.h"
#include "header/driver/cmos.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define TIME_STR_LEN 8

void sleep(int loops) {
    for (int i = 0; i < loops; i++) {
        asm volatile("nop");
    }
}

/**
 * Main function for the clock application
 * Shows the current time from CMOS RTC
 */
int main() {
    struct CMOSTime time_data;
    char time_str[TIME_STR_LEN + 1];
    syscall(SYS_PUTSTRING, (uint32_t)"[clock started]\n", (uint32_t)15, 0);

    int8_t last_second = -1;

    while (1) {
        syscall(SYS_GET_TIME, (uint32_t)&time_data, 0, 0);
        
        if (time_data.seconds != last_second) {
        
            last_second = time_data.seconds;

            uint8_t adjusted_hours = (time_data.hours + 7) % 24;
        

            // Format time as a string HH:MM:SS
            time_str[0] = '0' + (adjusted_hours / 10);
            time_str[1] = '0' + (adjusted_hours % 10);
            time_str[2] = ':';
            time_str[3] = '0' + (time_data.minutes / 10);
            time_str[4] = '0' + (time_data.minutes % 10);
            time_str[5] = ':';
            time_str[6] = '0' + (time_data.seconds / 10);
            time_str[7] = '0' + (time_data.seconds % 10);
            time_str[8] = '\0';

            uint32_t start_col = VGA_WIDTH - TIME_STR_LEN; 
            uint32_t row = VGA_HEIGHT - 1; 
        
            // for (int i = 0; i < 8; ++i) {
            //     syscall(SYS_SHOW_CLOCK, (uint32_t)(unsigned char)time_str[i], (uint32_t)(10 + i), 0);
            // }
            for (int i = 0; i < TIME_STR_LEN; ++i) {
                syscall(
                    SYS_SHOW_CLOCK, 
                    (uint32_t)(unsigned char)time_str[i], 
                    (uint32_t)(start_col + i), 
                    (uint32_t)row // Kirim baris 24 ke kernel
                );
            }
        }    
        // Prevent constant updating
        sleep(1);
    }
    return 0;
}
