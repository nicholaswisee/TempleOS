#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/text/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/cpu/portio.h"

void framebuffer_set_cursor(uint8_t r, uint8_t c) {
    uint16_t pos = r * 80 + c;

    // port 0x3D4 is the port for VGA I/O i suppose
    out(CURSOR_PORT_CMD, 14);
    out(CURSOR_PORT_DATA, pos >> 8);

    out(CURSOR_PORT_CMD, 15); 
    out(CURSOR_PORT_DATA, pos & 0xFF);
}

void enable_cursor(uint8_t cursor_start, uint8_t cursor_end)
{
	out(CURSOR_PORT_CMD, 0x0A);
	out(CURSOR_PORT_CMD, (in(CURSOR_PORT_DATA) & 0xC0) | cursor_start);

	out(CURSOR_PORT_CMD, 0x0B);
	out(CURSOR_PORT_DATA, (in(CURSOR_PORT_DATA) & 0xE0) | cursor_end);
}

void disable_cursor()
{
    out(CURSOR_PORT_CMD, 0x0A);
    out(CURSOR_PORT_DATA, 0X20);	
}

void framebuffer_write(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg) {
    uint16_t attrib = (bg << 4) | (fg & 0x0F); 
    volatile uint16_t * where; 
    where = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET + (row * 80 + col);
    *where = c | (attrib << 8);
}


void framebuffer_clear(void) {
    volatile uint16_t* framebuffer = (volatile uint16_t*)FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty = (0x07 << 8) | 0x20;

    /*
    0x07 << 8 = 0x0700
    0x20      = 0x0020
    -----------------
    Result    = 0x0720
    foreground 0x07, background 0x20

    */

    for (int i = 0; i < 80*25; i++){
        framebuffer[i] = empty;
    }
}

void framebuffer_print(uint8_t row, uint8_t col, const char *str, uint8_t fg, uint8_t bg) {
    if (str == NULL)
        return;

    uint8_t c = col;
    while (*str != '\0') {
        if (*str == '\n') {
            row++;
            c = col;
        } else {
            framebuffer_write(row, c, *str, fg, bg);
            c++;
            if (c >= 80) {  // wrap line if needed
                c = 0;
                row++;
            }
        }
        str++;
    }
}