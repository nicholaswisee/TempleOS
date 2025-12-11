#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"

#define DISK_SPACE_IN_MB 16

// Global variable
uint8_t *image_storage;
uint8_t *file_buffer;
uint8_t *read_buffer;
bool is_replace = false;

void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    for (int i = 0; i < block_count; i++) {
        memcpy(
            (uint8_t*) ptr + BLOCK_SIZE * i, 
            image_storage + BLOCK_SIZE * (logical_block_address + i), 
            BLOCK_SIZE
        );
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    for (int i = 0; i < block_count; i++) {
        memcpy(
            image_storage + BLOCK_SIZE * (logical_block_address + i), 
            (uint8_t*) ptr + BLOCK_SIZE * i, 
            BLOCK_SIZE
        );
    }
}

int main(int argc, char *argv[]) {
    if (argc == 3 && strcmp(argv[1], "--init") == 0) {
        image_storage = malloc(DISK_SPACE_IN_MB * 1024 * 1024);
        memset(image_storage, 0, DISK_SPACE_IN_MB * 1024 * 1024);
        
        printf("Initializing EXT2 filesystem on '%s'...\n", argv[2]);
        initialize_filesystem_ext2();
        
        FILE *fptr = fopen(argv[2], "wb");
        if (!fptr) {
            fprintf(stderr, "Error: Cannot create '%s'\n", argv[2]);
            free(image_storage);
            return 1;
        }
        fwrite(image_storage, DISK_SPACE_IN_MB * 1024 * 1024, 1, fptr);
        fclose(fptr);
        
        printf("Done!\n");
        free(image_storage);
        return 0;
    }
    if (argc < 4) {
        fprintf(stderr, "Usage: ./inserter <file to insert> <parent inode> <storage>\n");
        exit(1);
    }

    if (argc > 4 && strcmp(argv[4], "--replace") == 0) {
        is_replace = true;
    }

    // Read storage into memory
    image_storage = malloc(DISK_SPACE_IN_MB * 1024 * 1024);
    file_buffer   = malloc(DISK_SPACE_IN_MB * 1024 * 1024);
    read_buffer   = malloc(DISK_SPACE_IN_MB * 1024 * 1024);
    
    FILE *fptr = fopen(argv[3], "rb");
    if (!fptr) {
        fprintf(stderr, "Error: Cannot open storage file '%s'\n", argv[3]);
        exit(1);
    }
    fread(image_storage, DISK_SPACE_IN_MB * 1024 * 1024, 1, fptr);
    fclose(fptr);

    initialize_filesystem_ext2();


    // Read target file
    FILE *fptr_target = fopen(argv[1], "rb");
    size_t filesize = 0;
    if (fptr_target == NULL) {
        filesize = 0;
    } else {
        fseek(fptr_target, 0, SEEK_END);
        filesize = ftell(fptr_target);
        fseek(fptr_target, 0, SEEK_SET);
        fread(file_buffer, filesize, 1, fptr_target);
        fclose(fptr_target);

        printf("File buffer bytes: ");
        for (int i = 0; i < 10 && i < (int)filesize; i++) {
            printf("%02x ", file_buffer[i]);
        }
        printf("\n");
    }

    printf("Filename : %s\n", argv[1]);
    printf("Filesize : %ld bytes\n", filesize);

    // EXT2 operations
    struct EXT2DriverRequest request;
    struct EXT2DriverRequest reqread;
    
    // Extract just the filename (remove path)
    char *name = argv[1];
    char *slash = strrchr(argv[1], '/');
    if (slash) {
        name = slash + 1;
    }
    
    int filename_length = strlen(name);
    printf("Filename       : %s\n", name);
    printf("Filename length: %d\n", filename_length);

    request.buf = file_buffer;
    request.buffer_size = filesize;
    request.name = name;
    request.name_len = filename_length;
    request.is_directory = false;
    sscanf(argv[2], "%u", &request.parent_inode);

    // Try reading first to check if file exists
    reqread = request;
    reqread.buf = read_buffer;
    int retcode = read(reqread);
    if (retcode == 0) {
        bool same = true;
        for (uint32_t i = 0; i < filesize; i++) {
            if (read_buffer[i] != file_buffer[i]) {
                printf("File exists but content differs\n");
                same = false;
                break;
            }
        }
        if (same) {
            printf("File already exists with same content\n");
        }
    }
    printf("Before write, storage at 0x2a00: ");
    for (int i = 0; i < 10; i++) {
        printf("%02x ", image_storage[0x2a00 + i]);
    }
    // Write fil
    
    retcode = write(&request);
        printf("After write, checking storage at 0x2a00: ");
    for (int i = 0; i < 10; i++) {
        printf("%02x ", image_storage[0x2a01 + i]);
    }
    printf("\n");
    printf("Block number for 0x2a00 = %d\n", 0x2a00 / BLOCK_SIZE);

    if (retcode == 0)
        puts("Write success");
    else if (retcode == 1)
        puts("Error: File/folder name already exist");
    else if (retcode == 2)
        puts("Error: Invalid parent node index");
    else if (retcode == 4)
        puts("Error: Directory block is full");
    else if (retcode == 5)
        puts("Error: Name too long for available space");
    else
        printf("Error: Unknown error (code: %d)\n", retcode);

    // Write image back to storage
    fptr = fopen(argv[3], "wb");
    fwrite(image_storage, DISK_SPACE_IN_MB * 1024 * 1024, 1, fptr);
    fclose(fptr);

    free(image_storage);
    free(file_buffer);
    free(read_buffer);

    return retcode;
}