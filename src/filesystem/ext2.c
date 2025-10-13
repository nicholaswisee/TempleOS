#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../header/stdlib/string.h"
#include "../header/filesystem/ext2.h"

static struct EXT2Superblock superblock; 
static struct EXT2BlockGroupDescriptorTable bgdt; 

const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

void create_ext2(){
    struct BlockBuffer buf; 
    memset(buf.buf, 0, BLOCK_SIZE); 
    memcpy(buf.buf, fs_signature, BLOCK_SIZE); 
    write_blocks(buf.buf, BOOT_SECTOR, 1);

    memset(&superblock, 0, sizeof(superblock)); 
    // read and caching superblock 
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;    // Total number of inodes in file system
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;            // Total number of blocks in file system
    superblock.s_r_blocks_count = 0;                                // Number of blocks reserved for superuser (see offset 80)

    //refer to Book page 79 OR https://www.science.smith.edu/~nhowe/262/oldlabs/ext2.html#super
    uint32_t blocks_used_per_group = 1 /* block bitmap*/ + 1 /*inode bitmap*/ + INODES_TABLE_BLOCK_COUNT; 
    
    superblock.s_free_blocks_count = superblock.s_blocks_count - (blocks_used_per_group * GROUPS_COUNT);
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1; // 1 used by root earlier 

    superblock.s_first_data_block = 1; 
    superblock.s_first_ino = 2; 
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0; 
    superblock.s_prealloc_dir_blocks = 0; 

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(superblock)); 

    write_blocks(buf.buf, 1, 1);

    // Init BGDT (block 2); refer to https://www.nongnu.org/ext2-doc/ext2.html#block-group-descriptor-table
    memset(&bgdt,0, sizeof(bgdt));
    for (uint32_t i = 0; i < GROUPS_COUNT; i++){
        uint32_t base_block = 3 + i * BLOCKS_PER_GROUP;
        bgdt.table[i].bg_block_bitmap = base_block; 
        bgdt.table[i].bg_inode_bitmap = base_block + 1; 
        bgdt.table[i].bg_inode_table = base_block + 2; 
        
        if (i == 0){
            bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - 22; // ada superblock & bgdt
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - 1; 
            bgdt.table[i].bg_used_dirs_count = 1; 
        }else{
            bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - blocks_used_per_group; 
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP;
            bgdt.table[i].bg_used_dirs_count = 0; 
        }

        bgdt.table[i].bg_pad = 0; //padding 
        memset(bgdt.table[i].bg_reserved, 0, sizeof(bgdt.table[i].bg_reserved));



    }

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &bgdt, sizeof(bgdt)); 
    write_blocks(buf.buf, 2, 1); 

    // init block bitmap & inode bitmap 
    for (uint32_t i = 0; i < GROUPS_COUNT; i++){
        memset(buf.buf, 0, BLOCK_SIZE); 

        uint32_t reserved_blocks = blocks_used_per_group;
        if (i == 0) reserved_blocks += 4; // tambahan superblock dan bgdt 

        for (uint32_t j = 0; j < reserved_blocks; j++){
            uint32_t byte_index = j/8;
            uint8_t bit_index = j % 8; 
            buf.buf[byte_index] |= (1 << bit_index);
        }
        write_blocks(buf.buf, bgdt.table[i].bg_block_bitmap, 1);

        memset(buf.buf, 0, BLOCK_SIZE);
        if (i == 0){
            buf.buf[0] |= 0x02; // inode root 
        }
        write_blocks(buf.buf, bgdt.table[i].bg_inode_bitmap, 1);

        // init root 
        for (uint32_t k = 0; k < INODES_TABLE_BLOCK_COUNT; k++){
            memset(buf.buf, 0, BLOCK_SIZE);
            if (k == 0){
                struct EXT2Inode *inode_ptr = (struct EXT2Inode *)(buf.buf + INODE_SIZE * 1);

                inode_ptr->i_mode = EXT2_S_IFDIR;
                inode_ptr->i_size = BLOCK_SIZE;
                inode_ptr->i_blocks = 2;
                inode_ptr->i_block[0] = bgdt.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
            }
            write_blocks(buf.buf, bgdt.table[0].bg_inode_table + k, 1);
        }

        // init dir root with '.' & '..' 
        memset(buf.buf, 0, BLOCK_SIZE); 
        struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)(buf.buf);
        
        dot->inode = 2; 
        dot->rec_len = get_entry_record_len(1); 
        dot->name_len = 1; 
        dot->file_type = EXT2_FT_DIR;
        memcpy(get_entry_name(dot), ".", 1);

        struct EXT2DirectoryEntry *dotdot = get_next_directory_entry(dot); 
        dotdot->inode = 2; 
        dotdot->rec_len = BLOCK_SIZE - dot->rec_len; 
        dotdot->name_len = 1; 
        dotdot->file_type = EXT2_FT_DIR;
        memcpy(get_entry_name(dotdot), "..", 1);

        uint32_t root_dir_block = bgdt.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
        write_blocks(buf.buf,root_dir_block, 1);
    }

}

//Bernilai true jika komparasi nilai fs_signature dan boot sector menghasilkan inequality.
bool is_empty_storage(void){
    struct BlockBuffer temp;
    
    memset(temp.buf, 0, BLOCK_SIZE);
    read_blocks(temp.buf, BOOT_SECTOR, 1);

    return memcmp(temp.buf, fs_signature, BLOCK_SIZE) != 0;
}

void initialize_filesystem_ext2(void){
    if (is_empty_storage()){
        create_ext2(); 
    }else{
        struct BlockBuffer buf; 
        read_blocks(buf.buf, 1, 1);
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));

        read_blocks(buf.buf, 2, 1);
        memcpy(&bgdt, buf.buf, sizeof(struct EXT2BlockGroupDescriptorTable)); 
    }
}

char *get_entry_name(void *entry){
    return (char *)entry + sizeof(struct EXT2DirectoryEntry);
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry){
    return (struct EXT2DirectoryEntry *)((char *)entry + entry->rec_len);
}

uint16_t get_entry_record_len(uint8_t name_len){
    return ((8 + name_len + 3) & ~3);
}
//OPTIONAL: TODO -> IMPLEMENT EVERYTHING IN ext2.h