#include <stdint.h>
#include <stdbool.h>

// Syscalls
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

// Request Struct
struct EXT2DriverRequest {
    void *buf;
    char *name;
    uint32_t name_len;
    uint32_t parent_inode;
    uint32_t buffer_size;
    uint32_t is_directory;
};

// BUFFER BESAR (2 MB) untuk menampung seluruh video
// Disimpan di global variable agar masuk segmen BSS
static uint8_t video_buffer[2 * 1024 * 1024]; 
static char frame_buffer[2001]; // 80x25 + null

void my_memset(void *ptr, int val, int n) {
    uint8_t *p = ptr; while(n--) *p++ = val;
}

void delay_loop() {
    for(volatile int i=0; i<10000000; i++); // Atur kecepatan di sini
}

int main() {
    struct EXT2DriverRequest req;
    my_memset(&req, 0, sizeof(req));
    
    char *fname = "bad_apple.txt"; 
    
    req.buf = video_buffer;
    req.name = fname;
    req.name_len = 13; // Panjang "bad_apple.txt"
    req.parent_inode = 1; // Biasanya Root Inode di TempleOS adalah 1
    req.buffer_size = sizeof(video_buffer);
    req.is_directory = 0;

    // 1. Baca File
    syscall(6, (uint32_t)"Loading...\n", 11, 0xF);
    int ret = 0;
    syscall(0, (uint32_t)&req, (uint32_t)&ret, 0); // Syscall Read

    if(ret != 0) {
        syscall(6, (uint32_t)"Gagal baca file!\n", 17, 0xC);
        return 1;
    }

    // 2. Play Video (Parser RLE Sederhana)
    uint8_t *ptr = video_buffer;
    int frame_chars = 0;

    // Clear Screen Awal
    syscall(12, 0, 0, 0); 

    while((uint32_t)(ptr - video_buffer) < sizeof(video_buffer) && *ptr != 0) {
        // Parse Angka (Jumlah)
        int count = 0;
        while(*ptr >= '0' && *ptr <= '9') {
            count = count * 10 + (*ptr - '0');
            ptr++;
        }
        if(count == 0) count = 1;

        // Parse Karakter
        char c = *ptr++;
        
        // Mapping Karakter (Sesuaikan dengan format file Anda)
        // Jika file asli Bandros:
        if(c == '1') c = ' ';
        else if(c == '2') c = '.';
        else if(c == '3') c = '*';
        else if(c == '4') c = '%';
        else if(c == '5') c = '#';
        else if(c == '6') c = '@';
        else if(c == '\n') continue; // Abaikan newline file sumber

        // Tulis ke Frame Buffer
        for(int i=0; i<count; i++) {
            if(frame_chars < 2000) {
                frame_buffer[frame_chars++] = c;
            }
        }

        // Render Frame Jika Penuh (80x25 = 2000)
        if(frame_chars >= 2000) {
            frame_buffer[2000] = 0;
            // Pindahkan kursor ke kiri atas (Home) - jika OS support ANSI
            // Atau CLS (bisa kedip)
            syscall(6, (uint32_t)"\033[H", 3, 0xF); 
            
            // Print Frame
            syscall(6, (uint32_t)frame_buffer, 2000, 0xF);
            
            frame_chars = 0;
            delay_loop();
        }
    }

    return 0;
}