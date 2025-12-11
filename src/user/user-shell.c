#include <stdint.h>
#include <stdbool.h>
// #include "header/user/syscall.h"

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
#define EXT2_FT_UNKNOWN 0 // Unknown File Type
#define EXT2_FT_REG_FILE 1 // Regular File
#define EXT2_FT_DIR 2 // Directory
#define EXT2_FT_NEXT 3 // Character Special File
#define EXT2_NAME_LEN 255 // max length of file name in ext2

#define EXT2_NDIR_BLOCKS 12
#define EXT2_IND_BLOCK 12 
#define EXT2_DIND_BLOCK 13
#define EXT2_TIND_BLOCK 14 
#define EXT2_N_BLOCKS 15
#define NUM_POINTERS_PER_BLOCK (BLOCK_SIZE / sizeof(uint32_t))
#define EXT2_FT_SYMLINK 7
#define MAX_PATH_DIRS 8
#define ROOT_INODE 1
#define PATH_CFG_FILE "path.cfg"
#define PATH_SAVE_FILE_LEN 8

// Shell state
static char cmd_buffer[256];
static int cmd_index;
static uint32_t current_dir_inode;
static char current_path[256];
static char path_dirs[MAX_PATH_DIRS][64];
static int path_count = 0;

struct EXT2DriverRequest
{
    void *buf; 
    char *name; 
    uint8_t name_len; 
    uint32_t parent_inode; 
    uint32_t buffer_size; 

    bool is_directory; 
}__attribute__((packed));

struct EXT2DirectoryEntry
{
    uint32_t inode; // 32bit value indicating the inode number of the file entry. A value of 0 indicate that the entry is not used.
    /**
     * 16bit unsigned displacement to the next directory entry from the start of the current directory entry.
     * This field must have a value at least equal to the length of the current record.
     * The directory entries must be aligned on 4 bytes boundaries and there cannot be any directory entry spanning multiple data blocks.
     * If an entry cannot completely fit in one block, it must be pushed to the next data block and the rec_len of the previous entry properly adjusted.
     */
    uint16_t rec_len; 

    /**
     * 8bit value indicating the length of the file name.
     */
    uint8_t name_len;

    /**
     * 8bit unsigned value used to indicate file type.
     */
    uint8_t file_type;
    char name[];
}__attribute__((packed));

enum PROCESS_STATE {
    Inactive = 0,           // Slot is free
    Active = 1,             // Currently running
    PROCESS_STATE_READY = 2, // Ready to run
    Waiting = 2,            // Alias for READY (for compatibility)
    PROCESS_STATE_FINISHED = 3,
    Terminated = 3,         // Alias for FINISHED
    PROCESS_STATE_BLOCKED = 4  // Blocked on I/O (optional)
};

struct ProcessInfo {
    uint32_t pid;
    char process_name[16];
    enum PROCESS_STATE state;
    int exit_code;
    uint32_t memory_usage;
};

// ==================== Syscall Interface ====================

static void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile(
        "int $0x30"
        :
        : "a"(eax), "b"(ebx), "c"(ecx), "d"(edx)
        : "memory"
    );
}

// ==================== String Utilities BECAUSE OF LINKING HELL ====================

static int strlenn(const char *s) {
    int len = 0;
    while (s[len]) len++;
    return len;
}

static void strcpyy(char *dest, const char *src) {
    while (*src) *dest++ = *src++;
    *dest = '\0';
}

static char* strrchrr(const char *s, int c) {
    const char *last = 0;
    while (*s) {
        if (*s == c) last = s;
        s++;
    }
    return (char *)last;
}

static int str_eqq(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        if (*s1 != *s2) return 0;
        s1++; s2++;
    }
    return *s1 == *s2;
}

static int str_startswithh(const char *str, const char *prefix) {
    while (*prefix) {
        if (*str != *prefix) return 0;
        str++; prefix++;
    }
    return 1;
}

// ==================== I/O Functions (Syscall Based) ====================

static void print_char(char c, uint8_t color) {
    // SYS_PUTCHAR: ebx = char, ecx = color
    syscall(SYS_PUTCHAR, (uint32_t)c, (uint32_t)color, 0);
}

static void print_str(const char *str, uint8_t color) {
    // SYS_PUTSTRING: ebx = string ptr, ecx = length, edx = color
    syscall(SYS_PUTSTRING, (uint32_t)str, (uint32_t)strlenn(str), (uint32_t)color);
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

static void clear_screen(void) {
    syscall(13, 0, 0, 0);
}

static void syscall_activate_keyboard(void) {
    syscall(SYS_ACTIVATE_KB, 0, 0, 0);
}

static void syscall_get_key(char *c) {
    syscall(SYS_GET_KEYBOARD, (uint32_t)c, 0, 0);
}

static void memset(void *ptr, int val, uint32_t n) {
    uint8_t *p = ptr; while(n--) *p++ = val;
}
// ==================== Shell Prompt ====================

static void print_prompt(void) {
    print_str("os:", 0x0A);
    print_str(current_path, 0x0B);
    print_str("$ ", 0x0A);
}

// ==================== Commands ====================

static void cmd_help(void) {
    print_str("Available commands:\n", 0x0F);
    print_str("  help        - Show this help\n", 0x0B);
    print_str("  clear       - Clear screen\n", 0x0B);
    print_str("  ls          - List directory\n", 0x0B);
    print_str("  mkdir <dir> - Create directory\n", 0x0B);
    print_str("  cd <dir>    - Change directory\n", 0x0B);
    print_str("  cat <file>  - Show file content\n", 0x0B);
    print_str("  touch <f>   - Create empty file\n", 0x0B);
    print_str("  rm <file>   - Remove file\n", 0x0B);
    print_str("  cp <s> <d>  - Copy file\n", 0x0B);
    print_str("  mv <s> <d>  - Move file\n", 0x0B);
    print_str("  echo <msg>  - Print message\n", 0x0B);
}

static void cmd_ls(void) {
    uint8_t buffer[2048];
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
    
    if (result != 0) {
        print_str("ls: Cannot read directory\n", 0x0C);
        return;
    }
    
    uint32_t offset = 0;
    while (offset < sizeof(buffer)) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(buffer + offset);
        if (entry->rec_len == 0 || entry->inode == 0) break;
        
        char name[256];
        for (int i = 0; i < entry->name_len && i < 255; i++) {
            name[i] = entry->name[i];
        }
        name[entry->name_len] = '\0';
        
        if (!str_eqq(name, ".") && !str_eqq(name, "..")) {
            uint8_t color = (entry->file_type == EXT2_FT_DIR) ? 0x0B : 0x0F;
            print_str(name, color);
            if (entry->file_type == EXT2_FT_DIR) {
                print_char('/', color);
            }
            print_str("  ", 0x0F);
        }
        offset += entry->rec_len;
    }
    print_char('\n', 0x0F);
}

static void cmd_mkdir(char *dirname) {
    while (*dirname == ' ') dirname++;
    if (dirname[0] == '\0') {
        print_str("mkdir: missing directory name\n", 0x0C);
        return;
    }
    
    uint8_t buffer[512];
    /*
    struct EXT2DriverRequest
{
    void *buf; 
    char *name; 
    uint8_t name_len; 
    uint32_t parent_inode; 
    uint32_t buffer_size; 

    bool is_directory; 
}__attribute__((packed));
    */
    struct EXT2DriverRequest req = {
        .buf = buffer, 
        .name = dirname, 
        .name_len = strlenn(dirname),
        .parent_inode =  current_dir_inode,
        .buffer_size = sizeof(buffer), 
        .is_directory = true
    };
    
    int8_t result = 0;
    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str("Directory created\n", 0x0A);
    } else {
        print_str("mkdir: failed\n", 0x0C);
    }
}

static void cmd_cd(char *dirname) {
    // Skip leading spaces
    while (*dirname == ' ') dirname++;
    
    // cd with no args or "/" goes to root
    if (dirname[0] == '\0' || str_eqq(dirname, "/")) {
        current_dir_inode = ROOT_INODE;
        current_path[0] = '/';
        current_path[1] = '\0';
        return;
    }
    
    // Handle ".."
    if (str_eqq(dirname, "..")) {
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
        char *last_slash = strrchrr(current_path, '/');
        if (last_slash != current_path) {
            *last_slash = '\0';
        } else {
            current_path[1] = '\0';  // Set to "/"
        }
        return;
    }
    
    // Handle "."
    if (str_eqq(dirname, ".")) {
        return;  // Stay in current directory
    }
    
    // Try to find the directory
    struct EXT2DirectoryEntry entry_info;
    struct EXT2DriverRequest req = {
        .buf = &entry_info,
        .buffer_size = sizeof(entry_info),
        .parent_inode = current_dir_inode,
        .name = dirname,
        .name_len = strlenn(dirname),
        .is_directory = true
    };
    
    int8_t result = 0;
    syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&result, 0);
    
    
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
    int pathlen = strlenn(current_path);
    if (current_path[pathlen - 1] != '/') {
        current_path[pathlen++] = '/';
    }
    strcpyy(current_path + pathlen, dirname);
}

static void cmd_cat(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("cat: missing filename\n", 0x0C);
        return;
    }

    uint8_t buffer[2048];
    for (int i = 0; i < 2048; i++) buffer[i] = 0;

    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlenn(filename),
        .is_directory = false
    };
    
    int8_t result = 0;
    syscall(SYS_READ, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str((char *)buffer, 0x0F);
        print_char('\n', 0x0F);
    } else {
        print_str("cat: cannot read file\n", 0x0C);
    }
}

static void cmd_touch(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("touch: missing filename\n", 0x0C);
        return;
    }
    
    char *content = "test";
    struct EXT2DriverRequest req = {
        .buf = content,
        .buffer_size = strlenn(content),
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlenn(filename),
        .is_directory = false
    };
    
    int8_t result = 0;
    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str("File created\n", 0x0A);
    } else {
        print_str("touch: failed\n", 0x0C);
    }
}

static void cmd_rm(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("rm: missing filename\n", 0x0C);
        return;
    }

    struct EXT2DriverRequest req = {
        .buf = 0,
        .buffer_size = 0,
        .parent_inode = current_dir_inode,
        .name = filename,
        .name_len = strlenn(filename),
        .is_directory = false
    };
    
    int8_t result = 0;
    syscall(SYS_DELETE, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result == 0) {
        print_str("File removed\n", 0x0A);
    } else {
        print_str("rm: failed\n", 0x0C);
    }
}

static void cmd_cp(char *args) {
    while (*args == ' ') args++;
    char *src = args;
    char *dest = args;
    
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

    uint8_t buffer[2048];
    for (int i = 0; i < 2048; i++) buffer[i] = 0;

    struct EXT2DriverRequest read_req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = src,
        .name_len = strlenn(src),
        .is_directory = false
    };
    
    int8_t res = 0;
    syscall(SYS_READ, (uint32_t)&read_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("cp: cannot read source\n", 0x0C);
        return;
    }
    
    uint32_t data_len = strlenn((char*)buffer);
    
    struct EXT2DriverRequest write_req = {
        .buf = buffer,
        .buffer_size = data_len,
        .parent_inode = current_dir_inode,
        .name = dest,
        .name_len = strlenn(dest),
        .is_directory = false
    };
    
    syscall(SYS_WRITE, (uint32_t)&write_req, (uint32_t)&res, 0);
    
    if (res == 0) {
        print_str("File copied\n", 0x0A);
    } else {
        print_str("cp: failed\n", 0x0C);
    }
}
static void cmd_mv(char *args) {
    char args_copy[256];
    strcpyy(args_copy, args);
    
    char *s = args_copy;
    while (*s == ' ') s++;
    char *d = s;
    while (*d && *d != ' ') d++;
    if (*d == '\0') {
        print_str("mv: missing destination\n", 0x0C);
        return;
    }
    *d = '\0';
    d++;
    while (*d == ' ') d++;
    if (*d == '\0') {
        print_str("mv: missing destination\n", 0x0C);
        return;
    }

    // 1. BACA SOURCE FILE
    uint8_t buffer[2048];
    for (int i = 0; i < 2048; i++) buffer[i] = 0;
    
    struct EXT2DriverRequest read_req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = current_dir_inode,
        .name = s,
        .name_len = strlenn(s),
        .is_directory = false
    };
    
    int8_t res = 0;
    syscall(SYS_READ, (uint32_t)&read_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("mv: cannot read source\n", 0x0C);
        return;
    }
    
    uint32_t len = strlenn((char*)buffer);

    // 2. CEK DESTINATION (Apakah Direktori?)
    struct EXT2DirectoryEntry d_entry;
    struct EXT2DriverRequest check_req = {
        .buf = &d_entry,
        .buffer_size = sizeof(d_entry),
        .parent_inode = current_dir_inode,
        .name = d,
        .name_len = strlenn(d),
        .is_directory = true
    };
    
    // Hapus trailing slash sementara untuk pengecekan (misal "folder/" -> "folder")
    int d_len = strlenn(d);
    if (d_len > 0 && d[d_len-1] == '/') {
        d[d_len-1] = '\0';
        check_req.name_len--;
    }

    int8_t check_res = 0;
    syscall(SYS_GET_DIR_ENTRY, (uint32_t)&check_req, (uint32_t)&check_res, 0);

    uint32_t target_parent_inode = current_dir_inode;
    char *target_name = d;

    if (check_res == 0 && d_entry.file_type == EXT2_FT_DIR) {
        target_parent_inode = d_entry.inode;
        
        target_name = s;
        char *slash = strrchrr(s, '/');
        if (slash) target_name = slash + 1;
    } 

    struct EXT2DriverRequest write_req = {
        .buf = buffer,
        .buffer_size = len,
        .parent_inode = target_parent_inode,
        .name = target_name,
        .name_len = strlenn(target_name),
        .is_directory = false
    };
    
    syscall(SYS_WRITE, (uint32_t)&write_req, (uint32_t)&res, 0);
    
    if (res != 0) {
        print_str("mv: cannot write destination\n", 0x0C);
        return;
    }
    
    struct EXT2DriverRequest del_req = {
        .buf = 0,
        .buffer_size = 0,
        .parent_inode = current_dir_inode,
        .name = s,
        .name_len = strlenn(s),
        .is_directory = false
    };
    
    syscall(SYS_DELETE, (uint32_t)&del_req, (uint32_t)&res, 0);
    
    if (res == 0) {
        print_str("File moved\n", 0x0A);
    } else {
        print_str("mv: source removed failed (duplicate?)\n", 0x0E);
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
        
        if (!str_eqq(name, ".") && !str_eqq(name, "..")) {
            if (str_eqq(name, target)) {
                print_str("Found: ", 0x0A);
                print_str(path, 0x0A);
                if (path[strlenn(path)-1] != '/') print_str("/", 0x0A);
                print_str(name, 0x0A);
                print_str("\n", 0x0A);
            }
            
            if (entry->file_type == EXT2_FT_DIR) {
                char new_path[256];
                strcpyy(new_path, path);
                int len = strlenn(new_path);
                if (new_path[len-1] != '/') {
                    new_path[len] = '/';
                    new_path[len+1] = '\0';
                    len++;
                }
                strcpyy(new_path + len, name);
                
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

void syscall_exec(struct EXT2DriverRequest *req, int32_t *ret) {
    syscall(8, (uint32_t)req, (uint32_t)ret, 0);
}

void syscall_kill(uint32_t pid, int32_t *ret) {
    syscall(9, pid, (uint32_t)ret, 0);
}

void syscall_ps(struct ProcessInfo *buf, uint32_t max, int32_t *count) {
    __asm__ volatile(
        "int $0x30"
        : /* no outputs */
        : "a"(10), "b"((uint32_t)buf), "c"(max), "d"((uint32_t)count)
        : "memory"
    );
}


static void save_path_config() {
    // Format: path1\npath2\npath3
    char buffer[1024];
    int offset = 0;
    for (int i = 0; i < path_count; i++) {
        int len = strlenn(path_dirs[i]);
        if (offset + len + 1 >= 1024) break;
        
        // Copy string manually to buffer
        for(int j=0; j<len; j++) buffer[offset++] = path_dirs[i][j];
        buffer[offset++] = '\n'; // Delimiter
    }
    if (offset > 0) buffer[offset-1] = '\0'; // Replace last \n with \0 for safety
    else buffer[0] = '\0';

    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = offset, // Write exact size
        .parent_inode = ROOT_INODE,
        .name = PATH_CFG_FILE,
        .name_len = strlenn(PATH_CFG_FILE),
        .is_directory = false
    };
    
    int8_t res = 0;
    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&res, 0);
}

// Memuat daftar PATH dari file 'path.cfg'
static void load_path_config() {
    char buffer[1024];
    for(int i=0; i<1024; i++) buffer[i] = 0;

    struct EXT2DriverRequest req = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = ROOT_INODE,
        .name = PATH_CFG_FILE,
        .name_len = strlenn(PATH_CFG_FILE),
        .is_directory = false
    };
    
    int8_t res = 0;
    syscall(SYS_READ, (uint32_t)&req, (uint32_t)&res, 0);
    
    if (res == 0) { // Success reading
        path_count = 0;
        int buf_idx = 0;
        int char_idx = 0;
        
        // Parse buffer split by '\n'
        while (buffer[buf_idx] != 0 && path_count < MAX_PATH_DIRS && buf_idx < 1024) {
            if (buffer[buf_idx] == '\n') {
                path_dirs[path_count][char_idx] = '\0';
                path_count++;
                char_idx = 0;
            } else {
                path_dirs[path_count][char_idx++] = buffer[buf_idx];
            }
            buf_idx++;
        }
        // Handle last entry if no newline at very end
        if (char_idx > 0 && path_count < MAX_PATH_DIRS) {
             path_dirs[path_count][char_idx] = '\0';
             path_count++;
        }
    }
}

// ==================== EXECUTION LOGIC (THE FIX) ====================

// Helper: Mencoba resolve nama folder (misal "bin") di Root menjadi Inode
static uint32_t resolve_root_dir_inode(char *dirname) {
    if (dirname[0] == '\0' || (dirname[0] == '/' && dirname[1] == '\0')) {
        return ROOT_INODE;
    }

    if (dirname[0] == '/') dirname++;

    struct EXT2DirectoryEntry entry;
    struct EXT2DriverRequest req = {
        .buf = &entry,
        .buffer_size = sizeof(entry),
        .parent_inode = ROOT_INODE,
        .name = dirname,
        .name_len = strlenn(dirname),
        .is_directory = true
    };
    
    int8_t res = 0;
    syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&res, 0);
    
    if (res == 0 && entry.file_type == EXT2_FT_DIR) {
        return entry.inode;
    }
    return 0; // Not found
}

// Fungsi utama eksekusi program
static int32_t execute_program(char *filename) {
    struct EXT2DriverRequest req = {
        .buf = (void*)0,
        .name = filename,
        .name_len = strlenn(filename),
        .buffer_size = 0x100000, // 1MB Stack/Heap
        .is_directory = false
    };
    int32_t ret_val = -1;

    // 1. Coba di Current Working Directory (CWD)
    req.parent_inode = current_dir_inode;
    syscall(8, (uint32_t)&req, (uint32_t)&ret_val, 0);
    
    if (ret_val > 0) return ret_val; // Success in CWD

    // 2. Jika gagal, coba cari di setiap direktori PATH
    for (int i = 0; i < path_count; i++) {
        // Resolve inode dari path (misal "/bin" -> inode X)
        uint32_t path_inode = resolve_root_dir_inode(path_dirs[i]);
        
        if (path_inode != 0) {
            req.parent_inode = path_inode;
            syscall(8, (uint32_t)&req, (uint32_t)&ret_val, 0);
            if (ret_val > 0) return ret_val; // Success in PATH
        }
    }

    return -1; // Failed everywhere
}

// Wrapper untuk command `exec` explicit
static void cmd_exec_wrapper(char *filename) {
    while (*filename == ' ') filename++;
    if (filename[0] == '\0') {
        print_str("exec: missing filename\n", 0x0C);
        return;
    }
    
    int32_t pid = execute_program(filename);
    
    if (pid > 0) {
        print_str("\n", 0x0A);
    } else {
        print_str("exec: command not found (in CWD or PATH)\n", 0x0C);
    }
}
static void cmd_ps(void) {
    struct ProcessInfo procs[16]; 
    int32_t count = 0;
    
    syscall_ps(procs, 16, &count);
    
    if (count == 0) {
        print_str("No processes found (Critical Error)\n", 0x0C);
        return;
    }

    print_str("PID  | State | Name\n", 0x0F);
    print_str("-----|-------|----------------\n", 0x08);
    
    // Loop strictly up to 'count'
    for (int i = 0; i < count; i++) {
        print_int(procs[i].pid, 0x0F);
        if (procs[i].state == 0 && procs[i].pid == 0) {
            continue;
        }
        print_int(procs[i].pid, 0x0F);
        if (procs[i].pid < 10) print_str("    ", 0x0F);
        else print_str("   ", 0x0F); 
        
        // State
        if (procs[i].state == 0) print_str("Inact ", 0x08); // Should not happen in PS list
        else if (procs[i].state == 1) print_str("Activ ", 0x0A);
        else if (procs[i].state == 2) print_str("Ready ", 0x0E);
        else print_str("Dead  ", 0x0C);
        
        print_str("  ", 0x0F);
        print_str(procs[i].process_name, 0x0F);
        print_str("\n", 0x0F);
    }
}
static uint32_t str_to_int(char *s) {
    uint32_t res = 0;
    while (*s >= '0' && *s <= '9') {
        res = res * 10 + (*s - '0');
        s++;
    }
    return res;
}

static void cmd_kill(char *pid_str) {
    while (*pid_str == ' ') pid_str++;
    if (pid_str[0] == '\0') {
        print_str("kill: missing pid\n", 0x0C);
        return;
    }
    
    uint32_t pid = str_to_int(pid_str);
    int32_t res = 0;
    syscall_kill(pid, &res);
    

    
    print_str("Kill signal sent to PID ", 0x0A);
    print_int(pid, 0x0A);
    print_str("\n", 0x0A);
}


static void cmd_export(char *args) {
    while (*args == ' ') args++;
    char *subcmd = args;
    char *next = args;
    while (*next && *next != ' ') next++;
    if (*next) { *next = 0; next++; }
    while (*next == ' ') next++;

    if (str_eqq(subcmd, "list")) {
        print_str("Current PATH:\n", 0x0B);
        for(int i=0; i<path_count; i++) {
            print_str("  ", 0x0B); print_str(path_dirs[i], 0x0F); print_str("\n", 0x0F);
        }
    } else if (str_eqq(subcmd, "add")) {
        if (next[0] == 0) return;
        if (path_count >= MAX_PATH_DIRS) { print_str("Full\n", 0x0C); return; }
        for(int i=0; i<64; i++) path_dirs[path_count][i] = 0;
        strcpyy(path_dirs[path_count], next);
        path_count++;
        save_path_config(); // SAVE PERMANENTLY
        print_str("Path added & saved.\n", 0x0A);
    } else if (str_eqq(subcmd, "rm")) {
        int idx = -1;
        for(int i=0; i<path_count; i++) if (str_eqq(path_dirs[i], next)) idx=i;
        if (idx != -1) {
            for(int i=idx; i<path_count-1; i++) strcpyy(path_dirs[i], path_dirs[i+1]);
            path_count--;
            save_path_config(); // SAVE PERMANENTLY
            print_str("Path removed.\n", 0x0A);
        } else print_str("Not found.\n", 0x0C);
    } else {
        print_str("Usage: export list|add|rm <path>\n", 0x0F);
    }
}

// ==================== BAD APPLE IMPLEMENTATION ====================

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define BIG_BUFFER_SIZE (2 * 1024 * 1024) // Buffer besar untuk file video

// Buffer di BSS
static uint8_t fs_buffer[BIG_BUFFER_SIZE];
// Buffer frame text (80x25)
static char frame_output[VGA_WIDTH * VGA_HEIGHT + 1];

static void sleep_frames(int count) {
    // Delay manual karena mungkin belum ada syscall sleep
    for (volatile int i = 0; i < count * 500000; i++);
}

static void cmd_badapple() {
    bool is_running = true;
    clear_screen();

    memset(fs_buffer, 0, BIG_BUFFER_SIZE);
    struct EXT2DriverRequest req = {
        .buf = fs_buffer,
        .name = "bad_apple.txt",
        .name_len = 13,
        .parent_inode = 1, // Root Inode
        .buffer_size = BIG_BUFFER_SIZE,
        .is_directory = false
    };

    int32_t ret = 0;
    syscall(SYS_READ, (uint32_t)&req, (uint32_t)&ret, 0);

    if (ret != 0) {
        print_str("Error: bad_apple.txt not found in root.\n", 0x0C);
        return;
    }

    // 2. Loop Parsing & Display
    char* content = (char*)fs_buffer;
    int len = strlenn(content); 
    int cursor = 0;
    int line_count = 0;
    int col_count = 0;
    
    // Clear frame buffer
    memset(frame_output, 0, sizeof(frame_output));
    int frame_idx = 0;

    print_str("Starting Bad Apple...\n", 0x0A);
    sleep_frames(5);

    while (cursor < len && is_running) {
        print_str("Starting Bad WOIIIIIIIIII NAJING Apple...\n", 0x0A);

        char key = 0;
        syscall(SYS_GET_KEYBOARD, (uint32_t)&key, 0, 0);
        if (key == 'q') break;

        char c = content[cursor++];
        
        if (c == '\r') continue;

        if (c == '\n') {
            // Padding sisa baris dengan spasi agar pas 80 char
            while (col_count < VGA_WIDTH) {
                if (frame_idx < VGA_WIDTH * VGA_HEIGHT) {
                    frame_output[frame_idx++] = ' ';
                }
                col_count++;
            }
            col_count = 0;
            line_count++;
        } else {
            // Simpan char ke buffer
            if (col_count < VGA_WIDTH && frame_idx < VGA_WIDTH * VGA_HEIGHT) {
                frame_output[frame_idx++] = c;
            }
            col_count++;
        }

        // Jika satu frame (25 baris) penuh, tampilkan!
        if (line_count >= VGA_HEIGHT) {
            if (frame_idx > VGA_WIDTH * VGA_HEIGHT) frame_idx = VGA_WIDTH * VGA_HEIGHT;
            frame_output[frame_idx] = '\0'; // Meski array penuh, kita print manual by length

            syscall(13, 0, 0, 0); 
            
            print_str(frame_output, 0x0F);

            // Reset counters untuk frame berikutnya
            frame_idx = 0;
            line_count = 0;
            col_count = 0;
            
            // Delay untuk mengatur FPS
            sleep_frames(1); 
        }
    }
    
    clear_screen();
    print_str("Bad Apple ended.\n", 0x0E);
}

static void anim_sleep(int amount) {
    for (volatile int i = 0; i < amount * 100000; i++);
}

static void anim_boot(void) {
    clear_screen();
    
    // Position roughly center
    for(int i=0; i<10; i++) print_char('\n', 0x0F);
    
    print_str("          OS KERNEL v1.0\n", 0x0F); 
    print_str("          SYSTEM BOOT SEQUENCE INITIATED...\n", 0x0A); // Light Green
    print_str("          [", 0x0F);
    
    for (int i = 0; i < 40; i++) {
        print_char(0xDB, 0x0E); 
        anim_sleep(100); 
    }
    
    print_str("]", 0x0F);
    anim_sleep(60); 
    
    print_str("\n\n          > Mount VFS... OK", 0x07);
    anim_sleep(1000); 
    print_str("\n          > Load Shell... OK", 0x07);
    anim_sleep(1000); 
    print_str("\n          > Initializing User Space... OK", 0x07);
    anim_sleep(1000); 
    
    clear_screen();
}

#define SYS_SET_CURSOR 12 

static void anim_shutdown(void) {
    clear_screen();
    
    // Header
    // Posisikan kursor di tengah layar atas (misal Baris 5, Kolom 20)
    syscall(SYS_SET_CURSOR, 5, 20, 0);
    print_str("SHUTDOWN SEQUENCE IN PROGRESS...", 0x0E); // Yellow

    // 1. Status: Menghentikan Proses User
    syscall(SYS_SET_CURSOR, 8, 20, 0);
    print_str("[1/3] Stopping User Processes...", 0x07); // Light Gray
    anim_sleep(1000); // Jeda

    // Bar Kemajuan Sederhana (Dots)
    syscall(SYS_SET_CURSOR, 9, 20, 0);
    for (int i = 0; i < 15; i++) {
        print_char('.', 0x0F);
        anim_sleep(100); 
    }

    // 2. Status: Flush Filesystem
    syscall(SYS_SET_CURSOR, 11, 20, 0);
    print_str("[2/3] Flushing Filesystem Buffers...", 0x07);
    anim_sleep(100); // Jeda

    // Bar Kemajuan (Block Char)
    syscall(SYS_SET_CURSOR, 12, 20, 0);
    print_char('[', 0x0F);
    for (int i = 0; i < 25; i++) {
        print_char(0xDB, 0x0C); // Red Block Character
        anim_sleep(100); 
    }
    print_char(']', 0x0F);


    // 3. Status: Halt
    syscall(SYS_SET_CURSOR, 14, 20, 0);
    print_str("[3/3] System Halt Triggered.", 0x0C); // Light Red
    anim_sleep(1000); // Jeda panjang sebelum exit

    // Final Halt Message
    clear_screen();
    syscall(SYS_SET_CURSOR, 12, 35, 0); 
    print_str("SYSTEM HALTED", 0x08); // Dark Grey
    
    // Call Exit Syscall
    syscall(62, 0, 0, 0);
}

/*AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA */


static void process_command(char *cmd) {
    // Skip leading spaces
    while (*cmd == ' ') cmd++;
    
    if (cmd[0] == '\0') {
        return;
    } else if (str_eqq(cmd, "help")) {
        cmd_help();
    } else if (str_eqq(cmd, "clear")) {
        clear_screen();
    } else if (str_eqq(cmd, "ls")) {
        cmd_ls();
    } else if (str_startswithh(cmd, "mkdir ")) {
        cmd_mkdir(cmd + 6);
    } else if (str_eqq(cmd, "mkdir")) {
        print_str("mkdir: missing directory name\n", 0x0C);
    } else if (str_startswithh(cmd, "cd ")) {
        cmd_cd(cmd + 3);
    } else if (str_eqq(cmd, "cd")) {
        cmd_cd("/");
    } else if (str_startswithh(cmd, "cat ")) {
        cmd_cat(cmd + 4);
    } else if (str_startswithh(cmd, "cp ")) {
        cmd_cp(cmd + 3);
    } else if (str_startswithh(cmd, "rm ")) {
        cmd_rm(cmd + 3);
    } else if (str_startswithh(cmd, "mv ")) {
        cmd_mv(cmd + 3);
    } else if (str_startswithh(cmd, "find ")) {
        cmd_find(cmd + 5);
    } else if (str_startswithh(cmd, "echo ")) {
        print_str(cmd + 5, 0x0F);
        print_str("\n", 0x0F);
    } else if (str_eqq(cmd, "echo")) {
        print_str("\n", 0x0F);
    } else if (str_startswithh(cmd, "touch ")) {
        cmd_touch(cmd + 6);
    } else if (str_startswithh(cmd, "exec ")) {
        cmd_exec_wrapper(cmd + 5);
    } else if (str_eqq(cmd, "ps")) {
        cmd_ps();
    } else if (str_startswithh(cmd, "kill ")) {
        cmd_kill(cmd + 5);
    } else if (str_startswithh(cmd, "export ")) {
        cmd_export(cmd + 7);
    // } else if (str_startswithh(cmd, "clock")){
    //     // exec clock with relative dir 
    //     cmd_exec("clock");
    } else if (str_startswithh(cmd, "badapple")){
        cmd_badapple();
    // } else if (str_startswithh(cmd, "hello")){
    //     cmd_exec("hello");
    }else if (str_eqq(cmd, "exit")) { 
        anim_shutdown();
    }
    else {
        int32_t pid = execute_program(cmd);
        
        if (pid > 0) {
            print_str("\n", 0x0A);
        } else {
            print_str("Unknown command: ", 0x0C);
            print_str(cmd, 0x0C);
            print_str("\n", 0x0C);
        }
    }
}

// ==================== Main Entry ====================

int main(void) {
    anim_boot();
    cmd_index = 0;
    current_dir_inode = ROOT_INODE;
    current_path[0] = '/';
    current_path[1] = '\0';
    load_path_config();    
    print_str("TempleOS; Made in God's own language.\n", 0x0E);
    print_str("Type 'help' for a list of commands\n", 0x0E);
    
    syscall_activate_keyboard();
    print_prompt();
    
    char c = 0;
    while (1) {
        syscall_get_key(&c);
        if (c != 0) {
            if (c == '\n') {
                print_char('\n', 0x0F);
                cmd_buffer[cmd_index] = '\0';
                process_command(cmd_buffer);
                print_prompt();
                cmd_index = 0;
            } else if (c == '\b') {
                if (cmd_index > 0) {
                    cmd_index--;
                    print_char('\b', 0x0F);
                }
            } else if (cmd_index < 254) {
                cmd_buffer[cmd_index++] = c;
                print_char(c, 0x0F);
            }
            c = 0;
        }
    }
    return 0;
}