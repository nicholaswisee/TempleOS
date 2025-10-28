#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/stdlib/stdbool.h"
#include "header/text/framebuffer.h"
#include "header/cpu/interrupt.h"
#include "header/cpu/idt.h"
#include "header/driver/keyboard.h"
#include "header/driver/disk.h"
#include "header/cpu/portio.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"

// void test_data_integrity() {
//     // Write test
//     uint8_t write_data[1024];
//     for (int i = 0; i < 1024; i++) {
//         write_data[i] = (uint8_t)(i % 256);
//     }
    
//     struct EXT2DriverRequest req = {
//         .buf = write_data,
//         .name = "testfile",
//         .name_len = 8,
//         .parent_inode = 2, // root
//         .buffer_size = 1024,
//         .is_directory = false
//     };
    
//     int8_t result = write(&req);
//     // Check result == 0

//     // Read test
//     uint8_t read_data[1024];
//     memset(read_data, 0, 1024);
    
//     req.buf = read_data;
//     result = read(req);
//     // Check result == 0
    
// 	if (result == 0) {
// 		framebuffer_write(7, 0, 'W', 0xF, 0);
// 		framebuffer_write(7, 1, 'R', 0xF, 0);
// 	}

//     // Verify data
//     bool match = true;
//     for (int i = 0; i < 1024; i++) {
//         if (read_data[i] != write_data[i]) {
//             match = false;
//             break;
//         }
//     }
	
// 	if (match) {
// 		framebuffer_write(8, 0, 'V', 0xF, 0);
// 		framebuffer_write(8, 0, 'Y', 0xF, 0);
// 	}
//     // match should be true
// }


// void test_ext2() {
//     struct EXT2DriverRequest req;
//     uint8_t buffer[BLOCK_SIZE * 2];
//     uint8_t dirbuf[BLOCK_SIZE];

//     framebuffer_write(0, 0, 'T', 0xF, 0);
//     framebuffer_write(0, 1, 'E', 0xF, 0);
//     framebuffer_write(0, 2, 'S', 0xF, 0);
//     framebuffer_write(0, 3, 'T', 0xF, 0);

//     initialize_filesystem_ext2();

//     // === 1. Buat folder "docs" di root ===
//     req.parent_inode = 2; // root inode
//     req.name = "docs";
//     req.name_len = 4;
//     req.is_directory = true;
//     req.buf = NULL;
//     req.buffer_size = 0;

//     int8_t result = write(&req);

//     framebuffer_write(2, 0, '1', 0xA, 0);
//     framebuffer_write(2, 2, '0' + result, 0xA, 0); // tampilkan kode hasil

//     // === 2. Buat file di dalam "docs" ===
//     const char *msg = "Hello, EXT2 from kernel!";
//     memcpy(buffer, msg, strlen(msg));
//     // Dapatkan inode 'docs' secara dinamis
//     bool is_file_check;
//     uint32_t docs_inode = find_entry_inode(&(struct EXT2DriverRequest){
//         .parent_inode = 2, // root
//         .name = "docs",
//         .name_len = 4
//     }, &is_file_check);

//     if (docs_inode == 0 || is_file_check) {
//          framebuffer_write(3, 0, 'E', 0xC, 0); // Error finding docs
//          while(1);
//     }
//     req.parent_inode = docs_inode; // Gunakan inode docs yang ditemukan
//     req.name = "hello.txt";
//     req.name_len = 9;
//     req.is_directory = false;
//     req.buf = buffer;
//     req.buffer_size = strlen(msg);
//     result = write(&req);

//     framebuffer_write(3, 0, '2', 0xE, 0);
//     framebuffer_write(3, 2, '0' + result, 0xE, 0);

//     // === 3. Baca isi direktori root ===
//     req.parent_inode = 2; // root
//     req.buf = dirbuf;
//     req.buffer_size = BLOCK_SIZE;
//     result = read_directory(&req);

//     framebuffer_write(4, 0, '3', 0xB, 0);
//     framebuffer_write(4, 2, '0' + result, 0xB, 0);

//     // (Opsional: Tampilkan isi dirbuf ke layar untuk verifikasi)
//     // ... implementasi untuk menampilkan isi dirbuf ...

//     // === 4. Hapus file "hello.txt" ===
//     // Dapatkan lagi inode 'docs' jika perlu, atau gunakan nilai sebelumnya
//     req.parent_inode = docs_inode;
//     req.name = "hello.txt";
//     req.name_len = 9;
//     req.is_directory = false; // Penting diset false untuk file
//     req.buf = NULL; // Tidak perlu buffer untuk delete
//     req.buffer_size = 0; // Tidak perlu buffer size untuk delete
//     result = delete(req);

//     framebuffer_write(5, 0, '4', 0xC, 0);
//     framebuffer_write(5, 2, '0' + result, 0xC, 0);

//     // === 5. Hapus folder "docs" ===
//     req.parent_inode = 2; // root
//     req.name = "docs";
//     req.name_len = 4;
//     req.is_directory = true; // Penting diset true untuk folder
//     req.buf = NULL;
//     req.buffer_size = 0;
//     result = delete(req);

//     framebuffer_write(6, 0, '5', 0xD, 0);
//     framebuffer_write(6, 2, '0' + result, 0xD, 0);

//     framebuffer_write(7, 0, 'D', 0xA, 0); // Done
//     framebuffer_write(7, 1, 'N', 0xA, 0);
// }


void kernel_setup(void) {
    load_gdt(&_gdt_gdtr); 
    pic_remap();          
    initialize_idt();     // Inisialisasi IDT dan aktifkan interrupt (sti)

    activate_keyboard_interrupt(); 

    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    // Langsung panggil test_ext2
    // test_ext2();


	initialize_filesystem_ext2();

    // Hentikan eksekusi setelah tes selesai
    framebuffer_write(8, 0, 'H', 0xF, 0);
    framebuffer_write(8, 1, 'A', 0xF, 0);
    framebuffer_write(8, 2, 'L', 0xF, 0);
    framebuffer_write(8, 3, 'T', 0xF, 0);

	test_data_integrity();
	while(1) {
        __asm__("hlt"); // Hentikan CPU
    }
}