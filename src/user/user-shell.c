#include <stdint.h>

static void syscall_activate_keyboard(void);
static void syscall_get_key(char *buf);
static void print_prompt(volatile uint16_t *video, int *cursor_pos);
static void print_str(volatile uint16_t *video, int *cursor_pos, const char *str, uint8_t color);
static int str_eq(const char *s1, const char *s2);
static void clear_screen(volatile uint16_t *video, int *cursor_pos);
static void process_command(volatile uint16_t *video, int *cursor_pos, char *cmd);

void main(void) {
    volatile uint16_t *video = (volatile uint16_t *)0xB8000;
    int cursor_pos = 80 * 6;
    char cmd_buffer[256];
    int cmd_index = 0;
    
    syscall_activate_keyboard();
    print_prompt(video, &cursor_pos);
    
    char c = 0;
    while (1) {
        syscall_get_key(&c);
        if (c != 0) {
            if (c == '\n') {
                cmd_buffer[cmd_index] = '\0';
                cursor_pos = ((cursor_pos / 80) + 1) * 80;
                process_command(video, &cursor_pos, cmd_buffer);
                print_prompt(video, &cursor_pos);
                cmd_index = 0;
            } else if (c == '\b') {
                if (cmd_index > 0) {
                    cmd_index--;
                    cursor_pos--;
                    video[cursor_pos] = 0x0F00 | ' ';
                }
            } else if (cmd_index < 254) {
                cmd_buffer[cmd_index++] = c;
                video[cursor_pos++] = 0x0F00 | c;
            }
            c = 0;
        }
    }
}

static void print_prompt(volatile uint16_t *video, int *cursor_pos) {
    video[(*cursor_pos)++] = 0x0A00 | 't';
    video[(*cursor_pos)++] = 0x0A00 | 'e';
    video[(*cursor_pos)++] = 0x0A00 | 'm';
    video[(*cursor_pos)++] = 0x0A00 | 'p';
    video[(*cursor_pos)++] = 0x0A00 | 'l';
    video[(*cursor_pos)++] = 0x0A00 | '$';
    video[(*cursor_pos)++] = 0x0A00 | ' ';
}

static void print_str(volatile uint16_t *video, int *cursor_pos, const char *str, uint8_t color) {
    while (*str) {
        if (*str == '\n') {
            *cursor_pos = ((*cursor_pos / 80) + 1) * 80;
        } else {
            video[(*cursor_pos)++] = (color << 8) | *str;
        }
        str++;
    }
}

static int str_eq(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        if (*s1 != *s2) return 0;
        s1++; s2++;
    }
    return *s1 == *s2;
}

static void clear_screen(volatile uint16_t *video, int *cursor_pos) {
    for (int i = 0; i < 80 * 25; i++) {
        video[i] = 0x0F00 | ' ';
    }
    *cursor_pos = 0;
}

static void process_command(volatile uint16_t *video, int *cursor_pos, char *cmd) {
    if (cmd[0] == '\0') {
        return;
    } else if (str_eq(cmd, "help")) {
        print_str(video, cursor_pos, "Available commands:\n", 0x0F);
        print_str(video, cursor_pos, "  help  - Show this help\n", 0x0B);
        print_str(video, cursor_pos, "  clear - Clear screen\n", 0x0B);
        print_str(video, cursor_pos, "  about - About this OS\n", 0x0B);
    } else if (str_eq(cmd, "clear")) {
        clear_screen(video, cursor_pos);
    } else if (str_eq(cmd, "about")) {
        print_str(video, cursor_pos, "templeOS\n", 0x0E);
        print_str(video, cursor_pos, "AHHHH DEBUGGGGING HELLLLLLLLLLLLLLLLLLLLL\n", 0x07);
    } else {
        print_str(video, cursor_pos, "Unknown command: ", 0x0C);
        print_str(video, cursor_pos, cmd, 0x0C);
        print_str(video, cursor_pos, "\n", 0x0C);
        print_str(video, cursor_pos, "Type 'help' for commands\n", 0x07);
    }
}

static void syscall_activate_keyboard(void) {
    __asm__ volatile(
        "mov $7, %%eax\n"
        "mov $0, %%ebx\n"
        "mov $0, %%ecx\n"
        "mov $0, %%edx\n"
        "int $0x30\n"
        ::: "eax", "ebx", "ecx", "edx"
    );
}

static void syscall_get_key(char *buf) {
    __asm__ volatile(
        "mov $4, %%eax\n"
        "int $0x30\n"
        :: "b"(buf) : "eax", "ecx", "edx", "memory"
    );
}