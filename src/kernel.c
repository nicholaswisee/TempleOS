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

// -----------------------------------------------------------------------------
// EXT2 CREATE/READ MULTI TEST
// -----------------------------------------------------------------------------
void test_ext2_multi() {
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    int row = 0;

    framebuffer_print(row++, 0, "=== EXT2 Multi Create/Read Test ===", 0xF, 0);

    initialize_filesystem_ext2();
    framebuffer_print(row++, 0, "[OK] Initialized FS", 0xA, 0);

    // -------------------------------------------------------------------------
    // STEP 1: Create a directory `/test`
    struct EXT2DriverRequest dir_req = {
        .parent_inode = 1, // root
        .name = "test",
        .name_len = strlen("test"),
        .is_directory = true,
        .buf = NULL,
        .buffer_size = 0
    };

    int8_t res = write(&dir_req);
    framebuffer_print(row++, 0, res == 0 ? "[OK] Dir /test created" : "[FAIL] Dir create failed", res == 0 ? 0xA : 0xC, 0);

    // -------------------------------------------------------------------------
    // STEP 2: Create a small file `/test/hello.txt`
    const char *content1 = "Hello from EXT2 test!";
    struct EXT2DriverRequest file1_req = {
        .parent_inode = 2, // assuming /test got inode 2
        .name = "hello.txt",
        .name_len = strlen("hello.txt"),
        .is_directory = false,
        .buf = (void*)content1,
        .buffer_size = strlen(content1) + 1
    };

    res = write(&file1_req);
    framebuffer_print(row++, 0, res == 0 ? "[OK] File hello.txt created" : "[FAIL] hello.txt create", res == 0 ? 0xA : 0xC, 0);

    // -------------------------------------------------------------------------
    // STEP 3: Create another file `/test/data.bin` (bigger)
    char content2[512];
    for (int i = 0; i < 512; i++) content2[i] = 'A' + (i % 26);
    struct EXT2DriverRequest file2_req = {
        .parent_inode = 2,
        .name = "data.bin",
        .name_len = strlen("data.bin"),
        .is_directory = false,
        .buf = (void*)content2,
        .buffer_size = sizeof(content2)
    };

    res = write(&file2_req);
    framebuffer_print(row++, 0, res == 0 ? "[OK] File data.bin created" : "[FAIL] data.bin create", res == 0 ? 0xA : 0xC, 0);

    // -------------------------------------------------------------------------
    // STEP 4: Read back `/test/hello.txt`
    char readbuf1[64] = {0};
    struct EXT2DriverRequest read1_req = {
        .parent_inode = 2,
        .name = "hello.txt",
        .name_len = strlen("hello.txt"),
        .is_directory = false,
        .buf = readbuf1,
        .buffer_size = sizeof(readbuf1)
    };

    framebuffer_print(row++, 0, "Before read(hello.txt)", 0xE, 0);
    res = read(read1_req);
    framebuffer_print(row++, 0, "After read(hello.txt)", 0xE, 0);

    if (res == 0 && strcmp(content1, readbuf1) == 0) {
        framebuffer_print(row++, 0, "[OK] Read hello.txt success", 0xA, 0);
    } else {
        framebuffer_print(row++, 0, "[FAIL] Read hello.txt mismatch", 0xC, 0);
    }

    // -------------------------------------------------------------------------
    // STEP 5: Read back `/test/data.bin`
    char readbuf2[512] = {0};
    struct EXT2DriverRequest read2_req = {
        .parent_inode = 2,
        .name = "data.bin",
        .name_len = strlen("data.bin"),
        .is_directory = false,
        .buf = readbuf2,
        .buffer_size = sizeof(readbuf2)
    };

    framebuffer_print(row++, 0, "Before read(data.bin)", 0xE, 0);
    res = read(read2_req);
    framebuffer_print(row++, 0, "After read(data.bin)", 0xE, 0);

    bool match = memcmp(content2, readbuf2, sizeof(content2)) == 0;
    framebuffer_print(row++, 0, (res == 0 && match) ? "[OK] Read data.bin success" : "[FAIL] Read data.bin mismatch",
                      (res == 0 && match) ? 0xA : 0xC, 0);

    // -------------------------------------------------------------------------
    // STEP 6: Try reading non-existent file
    char dummy[32] = {0};
    struct EXT2DriverRequest bad_req = {
        .parent_inode = 2,
        .name = "ghost.txt",
        .name_len = strlen("ghost.txt"),
        .is_directory = false,
        .buf = dummy,
        .buffer_size = sizeof(dummy)
    };
    res = read(bad_req);
    framebuffer_print(row++, 0, res == 2 ? "[OK] ghost.txt not found (expected)" : "[FAIL] ghost.txt read unexpected",
                      res == 2 ? 0xA : 0xC, 0);

    framebuffer_print(row + 1, 0, "=== TEST COMPLETE ===", 0xF, 0);


    //test for delete
    struct EXT2DriverRequest del_req = {
        .parent_inode = 2,
        .name = "hello.txt",
        .name_len = strlen("hello.txt"),
        .is_directory = false,
        .buf = NULL,
        .buffer_size = 0
    };
    res = delete(del_req);
    framebuffer_print(row++, 0, res == 0 ? "[OK] hello.txt deleted" : "[FAIL] hello.txt delete failed", res == 0 ? 0xA :    0xC, 0);

    framebuffer_print(row + 1, 0, "=== TEST COMPLETE ===", 0xF, 0);
}

// -----------------------------------------------------------------------------
// KERNEL ENTRYPOINT
// -----------------------------------------------------------------------------
void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();

    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    test_ext2_multi();

    framebuffer_print(25, 0, "HALT", 0xF, 0);
    while (1) __asm__("hlt");
}
