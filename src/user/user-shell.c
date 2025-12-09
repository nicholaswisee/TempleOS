#include <stdint.h>
#include <stdbool.h>

// Syscall numbers (must match kernel's interrupt handler)
#define SYS_READ          0
#define SYS_READ_DIR      1
#define SYS_WRITE         2
#define SYS_DELETE        3
#define SYS_GET_KEYBOARD  4
#define SYS_PUTCHAR       5
#define SYS_PUTSTRING     6
#define SYS_ACTIVATE_KB   7
#define SYS_GET_DIR_ENTRY 11
#define SYS_LIST_DIR      12

// EXT2 constants
#define BLOCK_SIZE 512
#define ROOT_INODE 1

// File types
#define EXT2_FT_REG_FILE 1
#define EXT2_FT_DIR      2

// Directory entry structure (must match kernel)
struct EXT2DirectoryEntry {
    uint32_t inode;
    uint16_t rec_len;
    uint8_t  name_len;
    uint8_t  file_type;
    char     name[];
} __attribute__((packed));

struct EXT2DriverRequest {
    void *buf; 
    char *name; 
    uint8_t name_len; 
    uint32_t parent_inode; 
    uint32_t buffer_size; 
    bool is_directory; 
} __attribute__((packed));

// Shell state
static volatile uint16_t *video;
static int cursor_pos;
static char cmd_buffer[256];
static int cmd_index;
static uint32_t current_dir_inode;
static char current_path[256];

// Forward declarations
static void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);
static void syscall_activate_keyboard(void);
static void syscall_get_key(char *buf);
static void print_prompt(void);
static void print_str(const char *str, uint8_t color);
static void print_char(char c, uint8_t color);
static int str_eq(const char *s1, const char *s2);
static int str_startswith(const char *str, const char *prefix);
static void clear_screen(void);
static void process_command(char *cmd);
static int strlen(const char *s);
static void strcpy(char *dest, const char *src);
static char* strrchr(const char *s, int c);

// Commands
static void cmd_help(void);
static void cmd_clear(void);
static void cmd_ls(void);
static void cmd_mkdir(char *dirname);
static void cmd_cd(char *dirname);
static void cmd_cat(char *filename);
static void cmd_cp(char *args);
static void cmd_rm(char *filename);
static void cmd_mv(char *args);
static void cmd_find(char *args);
static void cmd_touch(char *filename);

int main(void) {
    video = (volatile uint16_t *)0xB8000;
    cursor_pos = 80 * 6;
    cmd_index = 0;
    current_dir_inode = ROOT_INODE;
    current_path[0] = '/';
    current_path[1] = '\0';
    
    syscall_activate_keyboard();
    print_str("Welcome to TempleOS Shell!\n", 0x0E);
    print_prompt();
    
    char c = 0;
    while (1) {
        syscall_get_key(&c);
        if (c != 0) {
            if (c == '\n') {
                cmd_buffer[cmd_index] = '\0';
                cursor_pos = ((cursor_pos / 80) + 1) * 80;
                process_command(cmd_buffer);
                print_prompt();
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
    
    return 0;
}

// ==================== Utility Functions ====================

static int strlen(const char *s) {
    int len = 0;
    while (s[len]) len++;
    return len;
}

static void strcpy(char *dest, const char *src) {
    while (*src) *dest++ = *src++;
    *dest = '\0';
}

static char* strrchr(const char *s, int c) {
    const char *last = 0;
    while (*s) {
        if (*s == c) last = s;
        s++;
    }
    return (char *)last;
}

static void print_char(char c, uint8_t color) {
    if (c == '\n') {
        cursor_pos = ((cursor_pos / 80) + 1) * 80;
    } else {
        video[cursor_pos++] = (color << 8) | c;
    }
}

static void print_str(const char *str, uint8_t color) {
    while (*str) {
        print_char(*str++, color);
    }
}

static void print_int(int num, uint8_t color) {
    if (num == 0) {
        print_char('0', color);
        return;
    }
    if (num < 0) {
        print_char('-', color);
        num = -num;
    }
    char buf[12];
    int i = 0;
    while (num > 0) {
        buf[i++] = '0' + (num % 10);
        num /= 10;
    }
    while (i > 0) {
        print_char(buf[--i], color);
    }
}

static void print_prompt(void) {
    print_str("templ:", 0x0A);
    print_str(current_path, 0x0B);
    print_str("$ ", 0x0A);
}

static int str_eq(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        if (*s1 != *s2) return 0;
        s1++; s2++;
    }
    return *s1 == *s2;
}

static int str_startswith(const char *str, const char *prefix) {
    while (*prefix) {
        if (*str != *prefix) return 0;
        str++; prefix++;
    }
    return 1;
}

static void clear_screen(void) {
    for (int i = 0; i < 80 * 25; i++) {
        video[i] = 0x0F00 | ' ';
    }
    cursor_pos = 0;
}

// ==================== Syscalls ====================

// static void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
//     __asm__ volatile(
//         "mov %0, %%ebx\n"
//         "mov %1, %%ecx\n"
//         "mov %2, %%edx\n"
//         "mov %3, %%eax\n"
//         "int $0x30\n"
//         :
//         : "r"(ebx), "r"(ecx), "r"(edx), "r"(eax)
//         : "eax", "ebx", "ecx", "edx", "memory"
//     );
// }

static void syscall_activate_keyboard(void) {
    syscall(SYS_ACTIVATE_KB, 0, 0, 0);
}

static void syscall_get_key(char *buf) {
    syscall(SYS_GET_KEYBOARD, (uint32_t)buf, 0, 0);
}

static void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile(
        "int $0x30\n"
        :
        : "a"(eax), "b"(ebx), "c"(ecx), "d"(edx)
        : "memory"
    );
}
// ==================== Commands ====================

static void cmd_help(void) {
    print_str("Available commands:\n", 0x0F);
    print_str("  help        - Show this help\n", 0x0B);
    print_str("  clear       - Clear screen\n", 0x0B);
    print_str("  ls          - List directory contents\n", 0x0B);
    print_str("  mkdir <dir> - Create directory\n", 0x0B);
    print_str("  cd <dir>    - Change directory\n", 0x0B);
    print_str("  cat <file>  - Print file content\n", 0x0B);
    print_str("  cp <s, d>   - Copy file src to dest\n", 0x0B);
    print_str("  rm <file>   - Remove file\n", 0x0B);
    print_str("  mv <s, d>   - Move/Rename file\n", 0x0B);
    print_str("  find <name> - Find file recursively\n", 0x0B);
    print_str("  echo <msg>  - Print message\n", 0x0B);
}

static void cmd_clear(void) {
    clear_screen();
}

static void cmd_ls(void) {
    uint8_t buffer[2048];  // Larger buffer for directory entries
    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = ".",
        .name_len = 1,
        .is_directory = true
    };
    
    int8_t result = 0;
    syscall(SYS_READ_DIR, (uint32_t)&req, (uint32_t)&result, 0);
    
    print_str("ls result: ", 0x07);
    print_int(result, 0x07);
    print_str("\n", 0x07);
    
    if (result != 0) {
        print_str("ls: Cannot read directory\n", 0x0C);
        return;
    }
    
    // Parse directory entries
    uint32_t offset = 0;
    while (offset < sizeof(buffer)) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(buffer + offset);
        
        if (entry->rec_len == 0 || entry->inode == 0) break;
        
        // Get entry name
        char name[256];
        for (int i = 0; i < entry->name_len && i < 255; i++) {
            name[i] = entry->name[i];
        }
        name[entry->name_len] = '\0';
        
        // Skip . and ..
        if (!str_eq(name, ".") && !str_eq(name, "..")) {
            // Color based on type (2 = directory)
            uint8_t color = (entry->file_type == EXT2_FT_DIR) ? 0x0B : 0x0F;
            print_str(name, color);
            if (entry->file_type == EXT2_FT_DIR) {
                print_str("/", color);
            }
            print_str("  ", 0x0F);
        }
        
        offset += entry->rec_len;
    }
    print_str("\n", 0x0F);
}

static void cmd_mkdir(char *dirname) {
    // Skip leading spaces
    while (*dirname == ' ') dirname++;
    
    if (dirname[0] == '\0') {
        print_str("mkdir: missing directory name\n", 0x0C);
        return;
    }
    
    // Validate name
    if (str_eq(dirname, ".") || str_eq(dirname, "..") || str_eq(dirname, "/")) {
        print_str("mkdir: invalid directory name\n", 0x0C);
        return;
    }

    /*
    struct EXT2DriverRequest {
    void *buf; 
    char *name; 
    uint8_t name_len; 
    uint32_t parent_inode; 
    uint32_t buffer_size; 
    bool is_directory; 
} __attribute__((packed)); */
    
    uint8_t buffer[512];
    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = dirname,
        .name_len = strlen(dirname),
        .is_directory = true
    };
    
    // First check if it already exists
    int8_t result = 0;
    struct EXT2DriverRequest check_req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = dirname,
        .name_len = strlen(dirname),
        .is_directory = true
    };
    syscall(SYS_READ_DIR, (uint32_t)&check_req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str("mkdir: directory already exists: ", 0x0C);
        print_str(dirname, 0x0C);
        print_str("\n", 0x0C);
        return;
    }
    
    // Create directory
    result = 0;
    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);
    
    print_str("mkdir result: ", 0x07);
    print_int(result, 0x07);
    print_str("\n", 0x07);
    
    if (result == 0) {
        print_str("Directory created: ", 0x0A);
        print_str(dirname, 0x0A);
        print_str("\n", 0x0A);
    } else {
        print_str("mkdir: failed to create directory (error ", 0x0C);
        print_int(result, 0x0C);
        print_str(")\n", 0x0C);
    }
}

static void cmd_cd(char *dirname) {
    // Skip leading spaces
    while (*dirname == ' ') dirname++;
    
    // cd with no args or "/" goes to root
    if (dirname[0] == '\0' || str_eq(dirname, "/")) {
        current_dir_inode = ROOT_INODE;
        current_path[0] = '/';
        current_path[1] = '\0';
        return;
    }
    
    // Handle ".."
    if (str_eq(dirname, "..")) {
        if (current_dir_inode == ROOT_INODE) {
            return;  // Already at root
        }
        
        // Get parent directory inode using ".." entry
        struct EXT2DirectoryEntry entry_info;
        struct EXT2DriverRequest req = {
            .buf = &entry_info,
            .buffer_size = sizeof(entry_info),
            .parent_inode = current_dir_inode,
            .name = "..",
            .name_len = 2,
            .is_directory = true
        };
        
        int8_t result = 0;
        syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&result, 0);
        
        if (result != 0) {
            print_str("cd: could not access parent directory\n", 0x0C);
            return;
        }
        
        current_dir_inode = entry_info.inode;
        
        // Update path
        char *last_slash = strrchr(current_path, '/');
        if (last_slash != current_path) {
            *last_slash = '\0';
        } else {
            current_path[1] = '\0';  // Set to "/"
        }
        return;
    }
    
    // Handle "."
    if (str_eq(dirname, ".")) {
        return;  // Stay in current directory
    }
    
    // Try to find the directory
    struct EXT2DirectoryEntry entry_info;
    struct EXT2DriverRequest req = {
        .buf = &entry_info,
        .buffer_size = sizeof(entry_info),
        .parent_inode = current_dir_inode,
        .name = dirname,
        .name_len = strlen(dirname),
        .is_directory = true
    };
    
    int8_t result = 0;
    syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&result, 0);
    
    print_str("cd lookup result: ", 0x07);
    print_int(result, 0x07);
    print_str("\n", 0x07);
    
    if (result != 0) {
        print_str("cd: no such directory: ", 0x0C);
        print_str(dirname, 0x0C);
        print_str("\n", 0x0C);
        return;
    }
    
    // Check if it's a directory
    if (entry_info.file_type != EXT2_FT_DIR) {
        print_str("cd: not a directory: ", 0x0C);
        print_str(dirname, 0x0C);
        print_str("\n", 0x0C);
        return;
    }
    
    // Update current directory
    current_dir_inode = entry_info.inode;
    
    // Update path
    int pathlen = strlen(current_path);
    if (current_path[pathlen - 1] != '/') {
        current_path[pathlen++] = '/';
    }
    strcpy(current_path + pathlen, dirname);
}

static void cmd_cat(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("cat: missing filename\n", 0x0C);
        return;
    }

    uint8_t buffer[2048];
    // Zero out buffer
    for(int i=0; i<2048; i++) buffer[i] = 0;

    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlen(filename),
        .is_directory = false
    };
    
    int8_t result = 0;
    syscall(SYS_READ, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str((char *)buffer, 0x0F);
        print_str("\n", 0x0F);
    } else if (result == 1) {
        print_str("cat: is a directory\n", 0x0C);
    } else if (result == 2) {
        print_str("cat: file not found\n", 0x0C);
    } else {
        print_str("cat: error reading file\n", 0x0C);
    }
}

static void cmd_rm(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("rm: missing filename\n", 0x0C);
        return;
    }

    struct EXT2DriverRequest req = {
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlen(filename),
        .is_directory = false
    };
    
    int8_t result = 0;
    syscall(SYS_DELETE, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str("File removed\n", 0x0A);
    } else if (result == 1) {
        print_str("rm: file not found\n", 0x0C);
    } else if (result == 2) {
        print_str("rm: directory not empty\n", 0x0C);
    } else {
        print_str("rm: failed to remove file\n", 0x0C);
    }
}

static void cmd_cp(char *args) {
    while (*args == ' ') args++;
    char *src = args;
    char *dest = args;
    
    // Find space separator
    while (*dest && *dest != ' ') dest++;
    
    if (*dest == '\0') {
        print_str("cp: missing destination\n", 0x0C);
        return;
    }
    
    *dest = '\0';
    dest++;
    while (*dest == ' ') dest++;
    
    if (*dest == '\0') {
        print_str("cp: missing destination\n", 0x0C);
        return;
    }

    // 1. Read source
    uint8_t buffer[2048];
    for(int i=0; i<2048; i++) buffer[i] = 0;

    struct EXT2DriverRequest read_req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = src,
        .name_len = strlen(src),
        .is_directory = false
    };
    int8_t res = 0;
    syscall(SYS_READ, (uint32_t)&read_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("cp: cannot read source file\n", 0x0C);
        return;
    }
    
    uint32_t data_len = strlen((char*)buffer); 
    if (data_len == 0 && buffer[0] != 0) data_len = sizeof(buffer);
    
    // 2. Write destination
    struct EXT2DriverRequest write_req = {
        .buf = buffer,
        .buffer_size = data_len,
        .parent_inode = current_dir_inode,
        .name = dest,
        .name_len = strlen(dest),
        .is_directory = false
    };
    
    syscall(SYS_WRITE, (uint32_t)&write_req, (uint32_t)&res, 0);
    
    if (res == 0) {
        print_str("File copied\n", 0x0A);
    } else if (res == 1) {
        print_str("cp: destination already exists\n", 0x0C);
    } else {
        print_str("cp: write failed\n", 0x0C);
    }
}

static void cmd_mv(char *args) {
    char args_copy[256];
    strcpy(args_copy, args);
    
    // Parse to check args validity
    char *s = args_copy;
    while (*s == ' ') s++;
    char *d = s;
    while (*d && *d != ' ') d++;
    if (*d == '\0') { print_str("mv: missing destination\n", 0x0C); return; }
    *d = '\0';
    d++;
    while (*d == ' ') d++;
    if (*d == '\0') { print_str("mv: missing destination\n", 0x0C); return; }

    // Read source
    uint8_t buffer[2048];
    for(int i=0; i<2048; i++) buffer[i] = 0;
    
    struct EXT2DriverRequest read_req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = s,
        .name_len = strlen(s),
        .is_directory = false
    };
    int8_t res = 0;
    syscall(SYS_READ, (uint32_t)&read_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("mv: cannot read source\n", 0x0C);
        return;
    }
    
    uint32_t len = strlen((char*)buffer);
    struct EXT2DriverRequest write_req = {
        .buf = buffer,
        .buffer_size = len,
        .parent_inode = current_dir_inode,
        .name = d,
        .name_len = strlen(d),
        .is_directory = false
    };
    syscall(SYS_WRITE, (uint32_t)&write_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("mv: cannot write destination (exists?)\n", 0x0C);
        return;
    }
    
    // Delete src
    struct EXT2DriverRequest del_req = {
        .parent_inode = current_dir_inode,
        .name = s,
        .name_len = strlen(s),
        .is_directory = false
    };
    syscall(SYS_DELETE, (uint32_t)&del_req, (uint32_t)&res, 0);
    
    if (res == 0) {
        print_str("File moved\n", 0x0A);
    } else {
        print_str("mv: failed to remove source\n", 0x0C);
    }
}

void find_recursive(uint32_t inode, char *path, char *target) {
    uint8_t buffer[1024]; 
    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = inode,
        .name = ".",
        .name_len = 1,
        .is_directory = true
    };
    
    int8_t result = 0;
    syscall(SYS_READ_DIR, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result != 0) return;
    
    uint32_t offset = 0;
    while (offset < sizeof(buffer)) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(buffer + offset);
        if (entry->rec_len == 0 || entry->inode == 0) break;
        
        char name[256];
        int i;
        for (i = 0; i < entry->name_len && i < 255; i++) name[i] = entry->name[i];
        name[i] = '\0';
        
        if (!str_eq(name, ".") && !str_eq(name, "..")) {
            if (str_eq(name, target)) {
                print_str("Found: ", 0x0A);
                print_str(path, 0x0A);
                if (path[strlen(path)-1] != '/') print_str("/", 0x0A);
                print_str(name, 0x0A);
                print_str("\n", 0x0A);
            }
            
            if (entry->file_type == EXT2_FT_DIR) {
                char new_path[256];
                strcpy(new_path, path);
                int len = strlen(new_path);
                if (new_path[len-1] != '/') {
                    new_path[len] = '/';
                    new_path[len+1] = '\0';
                    len++;
                }
                strcpy(new_path + len, name);
                
                find_recursive(entry->inode, new_path, target);
            }
        }
        offset += entry->rec_len;
    }
}

static void cmd_find(char *name) {
    while (*name == ' ') name++;
    if (name[0] == '\0') {
        print_str("find: missing filename\n", 0x0C);
        return;
    }
    
    print_str("Searching for: ", 0x07);
    print_str(name, 0x07);
    print_str("\n", 0x07);
    
    find_recursive(current_dir_inode, current_path, name);
}

static void cmd_touch(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("touch: missing filename\n", 0x0C);
        return;
    }
    
    char *content = "Nicholas Wise is the gayest person alive and I stand by that statement. ";
    
    struct EXT2DriverRequest req = {
        .buf = content,
        .buffer_size = strlen(content),
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlen(filename),
        .is_directory = false
    };
    
    int8_t res = 0;
    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&res, 0);
    
    if (res == 0) {
        print_str("File created: ", 0x0A);
        print_str(filename, 0x0A);
        print_str("\n", 0x0A);
    } else {
        print_str("touch: creation failed error ", 0x0C);
        print_int(res, 0x0C);
        print_str("\n", 0x0C);
    }
}

static void process_command(char *cmd) {
    // Skip leading spaces
    while (*cmd == ' ') cmd++;
    
    if (cmd[0] == '\0') {
        return;
    } else if (str_eq(cmd, "help")) {
        cmd_help();
    } else if (str_eq(cmd, "clear")) {
        cmd_clear();
    } else if (str_eq(cmd, "ls")) {
        cmd_ls();
    } else if (str_startswith(cmd, "mkdir ")) {
        cmd_mkdir(cmd + 6);
    } else if (str_eq(cmd, "mkdir")) {
        print_str("mkdir: missing directory name\n", 0x0C);
    } else if (str_startswith(cmd, "cd ")) {
        cmd_cd(cmd + 3);
    } else if (str_eq(cmd, "cd")) {
        cmd_cd("/");
    } else if (str_startswith(cmd, "cat ")) {
        cmd_cat(cmd + 4);
    } else if (str_startswith(cmd, "cp ")) {
        cmd_cp(cmd + 3);
    } else if (str_startswith(cmd, "rm ")) {
        cmd_rm(cmd + 3);
    } else if (str_startswith(cmd, "mv ")) {
        cmd_mv(cmd + 3);
    } else if (str_startswith(cmd, "find ")) {
        cmd_find(cmd + 5);
    } else if (str_startswith(cmd, "echo ")) {
        print_str(cmd + 5, 0x0F);
        print_str("\n", 0x0F);
    } else if (str_eq(cmd, "echo")) {
        print_str("\n", 0x0F);
    } else if (str_startswith(cmd, "touch ")) {
        cmd_touch(cmd + 6);
    } else {
        print_str("Unknown command: ", 0x0C);
        print_str(cmd, 0x0C);
        print_str("\nType 'help' for commands\n", 0x07);
    }
}