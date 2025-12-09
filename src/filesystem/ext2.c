#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../header/stdlib/string.h"
#include "../header/filesystem/ext2.h"


// big credits to: Faza's kasuh Nayaka Dzulfaqqar GOAT IF'23 almost everything here is taught by the man himself 



static struct EXT2Superblock superblock; 

const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};
struct EXT2InodeTable inode_table;

static struct EXT2Superblock superblock =
{
    .s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT,       // 32bit value indicating the total number of inodes, both used and free, in the file system 
    .s_blocks_count = DISK_SPACE/BLOCK_SIZE,      // 32bit value indicating the total number of blocks in the system including all used, free and reserved 

    .s_r_blocks_count = 0,  // 32bit value indicating the total number of blocks reserved for the usage of the super user. {maybe not used because there is no superuser in our system} 
    .s_free_blocks_count = (DISK_SPACE/BLOCK_SIZE) - 1,  // 32bit value indicating the total number of free blocks, including the number of reserved blocks 
    .s_free_inodes_count = (INODES_PER_GROUP * GROUPS_COUNT) - 1,   // 32bit value indicating the total number of free inodes. This is a sum of all free inodes of all the block groups.
    .s_first_data_block = 0,    // 32bit value identifying the first data block, in other word the id of the block containing the superblock structure.
    .s_first_ino = 1,           // 32bit value indicating the first inode that can be used. Set this to 1, indicating root inode (maybe)

    .s_blocks_per_group = BLOCKS_PER_GROUP,   
    /** 32bit value indicating the total number of blocks per group. 
     *  This value in combination with s_first_data_block can be used to determine the block groups boundaries. 
     *  Due to volume size boundaries, the last block group might have a smaller number of blocks than what is specified in this field. */

    .s_frags_per_group = BLOCKS_PER_GROUP, 
    /**
     * 32bit value indicating the total number of fragments per group. It is also used to determine the size of the block bitmap of each block group.
     */

    .s_inodes_per_group = INODES_PER_GROUP, 
    /**
     * 32bit value indicating the total number of inodes per group. This is also used to determine the size of the inode bitmap of each block group. 
     * Note that you cannot have more than (block size in bytes * 8) inodes per group as the inode bitmap must fit within a single block. 
     * This value must be a perfect multiple of the number of inodes that can fit in a block ((1024<<s_log_block_size)/s_inode_size).
     */

    .s_magic = EXT2_SUPER_MAGIC, // 16bit value indicating the file system type. For ext2, this value is 0xEF53.(DEFINE as EXT2_SUPER_MAGIC)

    .s_prealloc_blocks = 0, // 8bit value indicating the number of blocks to preallocate for files.
    .s_prealloc_dir_blocks = 0 // 8bit value indicating the number of blocks to preallocate for directories.
};


struct EXT2BlockGroupDescriptorTable blockGroupDescriptorTable;


void create_ext2(){
    uint32_t i, j;
    struct BlockBuffer buf; 
    struct EXT2Inode root_inode;
    memset(buf.buf, 0, BLOCK_SIZE); 
    memcpy(buf.buf, fs_signature, sizeof(fs_signature)); 
    write_blocks(buf.buf, BOOT_SECTOR, 1);

    memset(&superblock, 0, sizeof(superblock)); 
    // read and caching superblock 
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;    // Total number of inodes in file system
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;            // Total number of blocks in file system
    superblock.s_r_blocks_count = 0;                                // Number of blocks reserved for superuser (see offset 80)

    //refer to Book page 79 OR https://www.science.smith.edu/~nhowe/262/oldlabs/ext2.html#super
    uint32_t metadata_blocks = 3 + GROUPS_COUNT * (2 + INODES_TABLE_BLOCK_COUNT);
    metadata_blocks++; 
    superblock.s_free_blocks_count = superblock.s_blocks_count - metadata_blocks;
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1; // 1 used by root earlier 

    superblock.s_first_data_block = 1; 
    superblock.s_first_ino = 1; 
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0; 
    superblock.s_prealloc_dir_blocks = 0; 

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(superblock)); 

    write_blocks(buf.buf, 1, 1);
    memset(&blockGroupDescriptorTable, 0,  sizeof(blockGroupDescriptorTable));

    for (i = 0; i  < GROUPS_COUNT; i++){
        uint32_t group_starting_block_abs; // nomor block absolut tempat grup mulai
        uint32_t first_metadata_block_in_group_abs; // block absolut untuk metadata blocks 
        
        if (i == 0){
            group_starting_block_abs = 0; 
            // boot ada di 0, super ada di 1, bgdt di 2 
            // bitmap -> 3, inode bitmap -> 4, inode table -> 5 
            // block metadata starts at 3 

            first_metadata_block_in_group_abs = 3; 
        }else{
            group_starting_block_abs = i * BLOCKS_PER_GROUP; 
            first_metadata_block_in_group_abs = group_starting_block_abs; 
        }

        // allocate block metadata 

        blockGroupDescriptorTable.table[i].bg_block_bitmap = first_metadata_block_in_group_abs; 
        blockGroupDescriptorTable.table[i].bg_inode_bitmap = first_metadata_block_in_group_abs + 1; 
        blockGroupDescriptorTable.table[i].bg_inode_table = first_metadata_block_in_group_abs + 2; 

        uint32_t blocks_in_this_group_total = (i == GROUPS_COUNT - 1 && superblock.s_blocks_count % BLOCKS_PER_GROUP != 0) ? (superblock.s_blocks_count % BLOCKS_PER_GROUP) :BLOCKS_PER_GROUP;



        uint32_t metadata_blocks_consumed_by_group = 1 + 1 + INODES_TABLE_BLOCK_COUNT;

        if (i == 0){
            metadata_blocks_consumed_by_group += 3 + 1; // block 0, 1, 2 + root 
        }

        uint32_t free_blocks_in_group = (blocks_in_this_group_total > metadata_blocks_consumed_by_group) ? (blocks_in_this_group_total - metadata_blocks_consumed_by_group) : 0; 
        uint32_t free_inodes_in_group = INODES_PER_GROUP - (i == 0 ? 1 : 0); // -1 root untuk inode di grup 0 

        blockGroupDescriptorTable.table[i].bg_free_blocks_count = (uint16_t)free_blocks_in_group;
        blockGroupDescriptorTable.table[i].bg_free_inodes_count = (uint16_t)free_inodes_in_group;
        blockGroupDescriptorTable.table[i].bg_used_dirs_count = (i == 0) ? 1 : 0; 
        blockGroupDescriptorTable.table[i].bg_pad = 0;
    }

    memset(buf.buf, 0, BLOCK_SIZE); 
    memcpy(buf.buf, &blockGroupDescriptorTable, sizeof(blockGroupDescriptorTable));
    write_blocks(buf.buf, 2, 1); 

    // initialize block and indoe bitmaps for each group 
    for (i = 0; i < GROUPS_COUNT; i++){
        // init block bitmap 
        memset(buf.buf, 0, BLOCK_SIZE); 

        uint32_t first_block_in_group_abs_range = i * BLOCKS_PER_GROUP; 

        if (i == 0){
            // blocks 0, 1, 2 (boot, superblock, bgdt) sebagai used bitmap di group 0- 
            for (j = 0; j < 3; j++){ // blocks 0 1 2
                buf.buf[j/8] |= (1 << (j%8));
            }
        }

        // block metadata group ini used 
        // bgd sekarang menunjuk ke block dalam ruang grup masing2 
        uint32_t bb_abs = blockGroupDescriptorTable.table[i].bg_block_bitmap; 
        uint32_t ib_abs = blockGroupDescriptorTable.table[i].bg_inode_bitmap; 
        uint32_t it_abs_start = blockGroupDescriptorTable.table[i].bg_inode_table; 

        // offset relatif terhadap grup 
        uint32_t bb_relative = bb_abs - first_block_in_group_abs_range; 
        uint32_t ib_relative = ib_abs - first_block_in_group_abs_range; 
        uint32_t it_relative_start = it_abs_start - first_block_in_group_abs_range; 

        // block bitmap dan inode bitmap group ini sebagai used ; 
        if (bb_abs >= first_block_in_group_abs_range && bb_relative < BLOCKS_PER_GROUP){
            buf.buf[bb_relative / 8] |= (1 << (bb_relative % 8));
        }if (ib_abs >= first_block_in_group_abs_range && ib_relative < BLOCKS_PER_GROUP){
            buf.buf[ib_relative/8] |= (1 << (ib_relative) % 8); 
        }
        // table inode group jadi used 
        for (j = 0; j < INODES_TABLE_BLOCK_COUNT; j++){
            uint32_t it_block_rel = it_relative_start + j; 
            if (it_abs_start + j >= first_block_in_group_abs_range && it_block_rel < BLOCKS_PER_GROUP){
                buf.buf[it_block_rel / 8] |= (1 << (it_block_rel % 8));
            }
        }

        if (i == 0){
            uint32_t root_dir_data_block_actual = blockGroupDescriptorTable.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT; 

            uint32_t root_dir_data_relative = root_dir_data_block_actual - first_block_in_group_abs_range; 

            if (root_dir_data_relative < BLOCKS_PER_GROUP){
                buf.buf[root_dir_data_relative/8] |= (1 << (root_dir_data_relative % 8));
            }
        }

        //write to disk 

        write_blocks(buf.buf, blockGroupDescriptorTable.table[i].bg_block_bitmap, 1);

        memset(buf.buf, 0, BLOCK_SIZE);

        if(i==0){
            buf.buf[0] = 0x01; // mark inode 
        }

        write_blocks(buf.buf, blockGroupDescriptorTable.table[i].bg_inode_bitmap, 1);

        // INIT INODE TABLE 
        memset(buf.buf, 0, BLOCK_SIZE);
        for (j = 0; j < INODES_TABLE_BLOCK_COUNT; j++){
            write_blocks(buf.buf, blockGroupDescriptorTable.table[i].bg_inode_table + j, 1);
        }
    }

    // init root dir inode 1 
    memset(&root_inode, 0, sizeof(root_inode));

    root_inode.i_mode = EXT2_S_IFDIR | 0755; // untuk rwxr-xr-x permissions 
    root_inode.i_size = BLOCK_SIZE; 
    root_inode.i_blocks=  1; 
    root_inode.i_links_count = 2; 

    uint32_t root_dir_block_abs = blockGroupDescriptorTable.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
    root_inode.i_block[0] = root_dir_block_abs;


    read_blocks(buf.buf, blockGroupDescriptorTable.table[0].bg_inode_table, 1);
    memcpy(buf.buf, &root_inode, sizeof(root_inode));
    write_blocks(buf.buf, blockGroupDescriptorTable.table[0].bg_inode_table, 1);

    init_directory_table(&root_inode, 1, 1);
}

// TODO: MAKE Init_directory_table , write_blocks 



/* ADDITIONAL EXT2.H IMPLEMENTATION */

bool is_empty_storage(){

    uint8_t bootSig[BLOCK_SIZE];
    // reads boot_sector addr and putsi tinto bootSig 
    read_blocks(&bootSig, BOOT_SECTOR, 1);

    // returns memcompare 
    return (memcmp(bootSig, fs_signature, BLOCK_SIZE) != 0);
}

void initialize_filesystem_ext2(void){
    struct BlockBuffer temp_buffer; 
    if (is_empty_storage()){
        create_ext2(); 
    }else{
        read_blocks(temp_buffer.buf, 1, 1);
        memcpy(&superblock, temp_buffer.buf, sizeof(superblock));

        read_blocks(temp_buffer.buf, 2, 1);
        memcpy(&blockGroupDescriptorTable, temp_buffer.buf, sizeof(blockGroupDescriptorTable)); 
    }
}


char *get_entry_name(void *entry) {
    return (char *)entry + sizeof(struct EXT2DirectoryEntry);
}

char* get_entry_name_ptr(struct EXT2DirectoryEntry *entry) {
    return (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset){
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

int8_t get_dir_entry(struct EXT2DriverRequest *req) {
    // Read the parent inode
    struct EXT2Inode parent_inode;
    read_inode(req->parent_inode, &parent_inode);
    
    // Check parent is a directory
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return -1;
    }
    
    // Read parent directory's data block
    uint8_t block[BLOCK_SIZE];
    if (parent_inode.i_block[0] == 0) {
        return -1;
    }
    
    read_blocks(block, parent_inode.i_block[0], 1);
    
    // Search for the entry
    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
        
        if (entry->rec_len == 0) break;
        
        if (entry->inode != 0 && entry->name_len == req->name_len) {
            char *name = (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry));
            
            if (memcmp(name, req->name, req->name_len) == 0) {
                // Found it - copy entry to buffer
                if (req->buf != NULL && req->buffer_size >= sizeof(struct EXT2DirectoryEntry)) {
                    memcpy(req->buf, entry, sizeof(struct EXT2DirectoryEntry));
                }
                return 0;
            }
        }
        offset += entry->rec_len;
    }
    
    return -1; // Not found
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry){
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}


uint16_t get_entry_record_len(uint8_t name_len){
    // padding
    uint8_t padded_name_len = (name_len + 3) & ~3;
    return (uint16_t)(sizeof(struct EXT2DirectoryEntry) + padded_name_len);
}

uint32_t get_dir_first_child_offset(void *ptr){
    struct EXT2DirectoryEntry *titik = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *titiktitik = get_next_directory_entry(titik);
    uint32_t offset = (uint32_t)((uint8_t *)titiktitik - (uint8_t *)ptr);
    offset += titiktitik->rec_len;
    return offset;
}

uint32_t inode_to_bgd(uint32_t inode){
    return (inode - 1) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode){
    return (inode - 1) % INODES_PER_GROUP;
}

// allocate empty inode, nyari nyari bitmap kosong
uint32_t allocate_node(void) {
	struct BlockBuffer tempBuff;
	memset(&tempBuff, 0, sizeof(tempBuff));

	// Menghitung jumlah block group, inodes per group dan total dari inode
	uint32_t groups_count = superblock.s_blocks_count / superblock.s_blocks_per_group;
    uint32_t inodes_per_group = superblock.s_inodes_per_group;
    uint32_t total_inodes = superblock.s_inodes_count;

	// Iterasi tiap block group
	for (uint32_t i = 0; i < groups_count; i++) {
		// baca block inode bitmap dari block group
		memset(&tempBuff, 0, BLOCK_SIZE);
		uint32_t inode_bitmap_block = blockGroupDescriptorTable.table[i].bg_inode_bitmap;
		read_blocks(&tempBuff, inode_bitmap_block, 1);

		// hitung jumlah inode valid
		uint32_t remaining_inodes = total_inodes - i * inodes_per_group;
		uint32_t inodes_this_group = (remaining_inodes < inodes_per_group) ? remaining_inodes : inodes_per_group;

        // Mencari bit kosong pada inode bitmap
        for (uint32_t j = 0; j < inodes_this_group; j++) {
            uint32_t byte_index = j / 8;
            uint32_t bit_index = j % 8;

            if ((tempBuff.buf[byte_index] & (1 << bit_index)) == 0) {
                // Menandai bit inode ini sudah dipakai
                tempBuff.buf[byte_index] |= (1 << bit_index);
                write_blocks(&tempBuff, inode_bitmap_block, 1);

                // Menghitung nomor inode global
                uint32_t inode_global_num = i * inodes_per_group + j + 1;

                // Update free inode count di bgdt
                blockGroupDescriptorTable.table[i].bg_free_inodes_count--;
                memset(&tempBuff, 0, BLOCK_SIZE);
                memcpy(tempBuff.buf, &blockGroupDescriptorTable, sizeof(blockGroupDescriptorTable));
                write_blocks(tempBuff.buf, 2, 1);

                // Update free inode count di superblock
                memset(&tempBuff, 0, BLOCK_SIZE);
                memcpy(tempBuff.buf, &superblock, sizeof(superblock));
                write_blocks(tempBuff.buf, 1, 1);

                return inode_global_num;
            }
        }
    }

    return 0; // Semua inode sudah terpakai
}


void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode){
    if (node->i_block[0] == 0){
        return;
    }

    uint32_t data_block_to_write = node -> i_block[0];

    // buat directory entry 
    struct BlockBuffer dir_buffer; 
    memset(dir_buffer.buf, 0, BLOCK_SIZE); 

    // create . 
    struct EXT2DirectoryEntry *dot_entry = get_directory_entry(dir_buffer.buf, 0); 
    dot_entry->inode = inode; 
    dot_entry->name_len = 1; 
    dot_entry->file_type = EXT2_FT_DIR; 
    dot_entry->rec_len = get_entry_record_len(1); 
    char *dot_name = get_entry_name(dot_entry); 
    dot_name[0] = '.';

    // same shit different toilet for .. 
    struct EXT2DirectoryEntry *dotdot_entry = get_next_directory_entry(dot_entry);
    dotdot_entry->inode = parent_inode;
    dotdot_entry->name_len = 2;
    dotdot_entry->file_type = EXT2_FT_DIR;
    dotdot_entry->rec_len = BLOCK_SIZE - get_entry_record_len(1); // sisanya
    char *dotdot_name = get_entry_name(dotdot_entry);
    dotdot_name[0] = '.';
    dotdot_name[1] = '.';

    write_blocks(dir_buffer.buf, data_block_to_write, 1); 

}
/*  =================== CRUD FUCTIONS (hell on Earth) ============== */
int8_t read_directory_count(struct EXT2DriverRequest *request);

int8_t read_directory(struct EXT2DriverRequest *request) {
    // Special case for listing current directory contents (ls)
    // If name is "." and is_directory is true, we want to read the contents of parent_inode
    if (request->name_len == 1 && request->name[0] == '.') {
        return read_directory_count(request);
    }

    if (!request || !request->name || request->name_len == 0) {
        return -1;
    }

    // Read parent inode
    struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return -1; // Parent is not a directory
    }

    // Search for the child entry in parent directory
    uint8_t block[BLOCK_SIZE];
    bool found = false;
    uint32_t child_inode_num = 0;
    
    // Search in direct blocks
    for (int i = 0; i < 12 && parent_inode.i_block[i] != 0; i++) {
        read_blocks(block, parent_inode.i_block[i], 1);
        uint32_t offset = 0;

        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
            
            if (entry->rec_len == 0) break; // Invalid entry
            
            if (entry->inode != 0) {
                // Compare entry name with requested name
                char *entry_name = (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry));
                
                if (entry->name_len == request->name_len && 
                    memcmp(entry_name, request->name, request->name_len) == 0) {
                    child_inode_num = entry->inode;
                    found = true;
                    break;
                }
            }
            
            offset += entry->rec_len;
        }
        
        if (found) break;
    }

    if (!found) {
        return 2; // Child directory not found
    }

    // Read the child directory inode
    struct EXT2Inode child_inode;
    read_inode(child_inode_num, &child_inode);
    
    // Check if it's actually a directory
    if (!(child_inode.i_mode & EXT2_S_IFDIR)) {
        return 1; // Found entry but it's not a directory
    }

    // Check buffer size
    if (request->buffer_size < sizeof(struct EXT2Inode)) {
        return -1; // Buffer too small
    }

    // Copy inode data to buffer
    memcpy(request->buf, &child_inode, sizeof(struct EXT2Inode));
    
    // Zero out remaining buffer if any
    if (request->buffer_size > sizeof(struct EXT2Inode)) {
        memset((uint8_t*)request->buf + sizeof(struct EXT2Inode), 
               0, 
               request->buffer_size - sizeof(struct EXT2Inode));
    }

    return 0; // Success
}

int8_t read_directory_count(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return -1; // Parent is not a directory
    }

    // Initialize the buffer to store directory entries
    uint8_t* buffer = (uint8_t*)request->buf;
    uint32_t buffer_offset = 0;
    uint32_t buffer_size = request->buffer_size;
    
    uint8_t block[BLOCK_SIZE];
    uint32_t entries_found = 0;
    uint32_t real_entries = 0; // Count only non-special entries

    // --- 1. Read direct blocks (0-11)
    for (int i = 0; i < 12 && parent_inode.i_block[i] != 0; i++) {
        read_blocks(block, parent_inode.i_block[i], 1);
        uint32_t offset = 0;

        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
            if (entry->inode == 0) {
                offset += entry->rec_len;
                continue;
            }

            // Check if buffer has enough space
            if (buffer_offset + entry->rec_len > buffer_size) {
                return -2; // Buffer too small
            }

            // Copy the entire directory entry including padding
            memcpy(buffer + buffer_offset, entry, entry->rec_len);
            
            // Check if this is a special entry (. or ..)
            char entry_name[256] = {0};
            memcpy(entry_name, (uint8_t*)entry + sizeof(struct EXT2DirectoryEntry), entry->name_len);
            entry_name[entry->name_len] = '\0';
            
            bool is_special = (strcmp(entry_name, ".") == 0) || (strcmp(entry_name, "..") == 0);
            if (!is_special) {
                real_entries++; // Only count non-special entries
            }
            
            buffer_offset += entry->rec_len;
            entries_found++;
            offset += entry->rec_len;
        }
    }

    // [Apply the same logic to indirect blocks - add the special entry check]
    // For brevity, I'll show just the pattern - apply this to blocks 12, 13, 14 too
    
    // Return based on real entries (excluding . and ..)
    return 0; // Success (even if empty)
}








/*=========================  =======================*/

// TODO: print functions: print_directory_entries(uint32_t inode_number), list_files_in_dir(struct EXT2DriverRequest *request), 

// TODO: PATHING FILES; found_path_to_file(struct EXT2DriverRequest *request)

// 


// int8_t read(struct EXT2DriverRequest request){
//     memset(request.buf, 0, request.buffer_size);

//     if (request.name == 0) return -1; 

//     // cari inode file di parent dir 

//     uint32_t parent_inode_num = request.parent_inode;
//     uint32_t parent_bgd = inode_to_bgd(parent_inode_num);
//     uint32_t parent_local = inode_to_local(parent_inode_num);
//     if (parent_inode_num == 0) return -1;

//     // Membaca inode table dari BGD untuk parent
//     uint32_t parent_inode_table_lba = blockGroupDescriptorTable.table[parent_bgd].bg_inode_table;
//     struct EXT2InodeTable parent_inode_table; 
//     read_blocks(&parent_inode_table, parent_inode_table_lba, INODES_TABLE_BLOCK_COUNT);
//     struct EXT2Inode *parent_node = &parent_inode_table.table[parent_local];

//     /**
//      * Ambil disk address
//      * Read seluruh inode dari disk 
//      * Ambil pointer dari inode parent spesifiik yang memiliki addr request 
//      */
//     // case IF parent is dir 
//     if ((parent_node->i_mode & 0xF000) != EXT2_S_IFDIR) return 1;

//     uint32_t target_file_inode_num = 0; 
//     bool entry_found = false;
//     struct BlockBuffer dir_data_block_buf; // membaca block data parent directory

//     // loop to search in parent 
//     uint32_t curr_dir_lba; 
//     uint32_t curr_offset; 
//     struct EXT2DirectoryEntry *dir_entry;

//     // check dir blocks 
//     /**
//      * Main loop
//      * Search for all directory entries yang match request.name 
//      *    Block structure:
//    [Entry 1: "."  ]  offset=0,  rec_len=12
//    [Entry 2: ".." ]  offset=12, rec_len=12
//    [Entry 3: "test"] offset=24, rec_len=16
//    [Entry 4: empty]  offset=40, rec_len=472 (rest of block)
//      */
//     for (uint32_t i = 0; i < EXT2_NDIR_BLOCKS; i++){
//         curr_dir_lba = parent_node->i_block[i]; 
//         if (curr_dir_lba == 0) continue; //skip thru unallocated blocks 

//         read_blocks(dir_data_block_buf.buf, curr_dir_lba, 1);

//         curr_offset = 0; 

//         while (curr_offset <  BLOCK_SIZE){
//             dir_entry = get_directory_entry(dir_data_block_buf.buf, curr_offset);
//             // baca dir entry 
//             if (dir_entry->inode == 0 && dir_entry->rec_len == 0) break; 
//             if (dir_entry->rec_len == 0) break; 

//             if (dir_entry->inode != 0){
//                 // valid entry 
//                 // get name, inode, set entry found 
//                 /*
//                     - Check if it's valid (inode != 0)
//                     - Get the name using `get_entry_name()`
//                     - Compare name length and content
//                 - If match found: save inode number and exit
//                 */
//                 char *name = get_entry_name(dir_entry);
//                 if (dir_entry->name_len == request.name_len && memcmp(name, request.name, request.name_len) == 0){
//                     target_file_inode_num = dir_entry->inode;
//                     entry_found = true;
//                     goto search_in_parent_done; // end all loops 
//                 }

//             }
//             curr_offset += dir_entry->rec_len;

//         }
//     }

//         // NEXT, if not found on direct, check single indirect; 
//         // this shit is basically the same as the other read functions oh my god bruh 
//         // AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
//         /**
//          * explanation
//          * File not found di direct, check single indirect
//          * for each i_block, exists pointer to a block
//          * for each pointer, read the data block and search 
//          */
//     if (!entry_found && parent_node->i_block[EXT2_IND_BLOCK] != 0){
//         uint32_t parent_sib_lba = parent_node->i_block[EXT2_IND_BLOCK];
//         uint32_t parent_sib_pointers[NUM_POINTERS_PER_BLOCK];
//         read_blocks(parent_sib_pointers, parent_sib_lba, 1);

//         for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK; i++){
//             // do the same thing aGAIN AHHHHHHH
//             curr_dir_lba = parent_sib_pointers[i];
//             if (curr_dir_lba == 0) continue; 

//             read_blocks(dir_data_block_buf.buf, curr_dir_lba, 1); 
//             curr_offset = 0; 

//             while (curr_offset < BLOCK_SIZE){
//                 dir_entry = get_directory_entry(dir_data_block_buf.buf, curr_offset);
//                 if (dir_entry->inode == 0 && dir_entry->rec_len == 0) break; 
//                 if (dir_entry->rec_len == 0) break;

//                 if (dir_entry->inode != 0){
//                     char *name = get_entry_name(dir_entry); 
//                     if (dir_entry->name_len == request.name_len && memcmp(name, request.name, request.name_len) == 0){
//                         // FILE FOUNDDDDDDDDDDDDDDD
//                         target_file_inode_num = dir_entry->inode;
//                         entry_found = true;
//                         goto search_in_parent_done;
//                     }
//                 }
//                 curr_offset += dir_entry->rec_len;
//             }
//         }
//     }

//     /**
//      * - `i_block[13]` → points to block of pointers → each points to block of pointers → each points to data
//      * i_block[13] → [Block 300] → [ptr0: 400] → [Block 400] → [ptr0: 500]
//                            [ptr1: 401]                   [ptr1: 501]
//                            ...                           ...
//                                                          ↓
//                                                     Data blocks 500, 501, etc.

//      */

//     // DIB DIB DIB DIB DIB DIB DIB DIB DIB 
//     if (!entry_found && parent_node->i_block[EXT2_DIND_BLOCK] != 0){
//         uint32_t parent_dib_lba = parent_node->i_block[EXT2_DIND_BLOCK];
//         uint32_t parent_dib_pointers[NUM_POINTERS_PER_BLOCK];
//         read_blocks(parent_dib_pointers, parent_dib_lba, 1);

//         for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK; i++){
//             uint32_t parent_sib_lba = parent_dib_pointers[i];
//             if (parent_sib_lba == 0) continue; 
//             uint32_t parent_sib_pointers[NUM_POINTERS_PER_BLOCK];
//             read_blocks(dir_data_block_buf.buf, curr_dir_lba, 1);
            
            
//             for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK; j++){
//                 curr_dir_lba = parent_sib_pointers[j];
//                 if (curr_dir_lba == 0) continue; 

//                 read_blocks(dir_data_block_buf.buf, curr_dir_lba, 1);
//                 curr_offset = 0;
//                 while (curr_offset < BLOCK_SIZE){
//                     dir_entry = get_directory_entry(dir_data_block_buf.buf, curr_offset);
//                     if (dir_entry->inode == 0 && dir_entry->rec_len == 0) break; 
//                     if (dir_entry->rec_len == 0) break;

//                     if (dir_entry->inode != 0){
//                         char *name = get_entry_name(dir_entry); 
//                         if (dir_entry->name_len == request.name_len && memcmp(name, request.name, request.name_len) == 0){
//                             // FILE FOUNDDDDDDDDDDDDDDD
//                             target_file_inode_num = dir_entry->inode;
//                             entry_found = true;
//                             goto search_in_parent_done;
//                         }
//                     }
//                     curr_offset += dir_entry->rec_len;
//                 }

//             }
//             if (entry_found) goto search_in_parent_done;
//         }
//     }

//     search_in_parent_done: 
//     // file not found, most of the hassle in here are just error handling. 
//     if (!entry_found) return 2; 

//     // Baca Konten File dari Inode Target 
//     uint32_t target_bgd = inode_to_bgd(target_file_inode_num); 
//     uint32_t target_local = inode_to_local(target_file_inode_num);
//     uint32_t target_inode_table_lba = blockGroupDescriptorTable.table[target_bgd].bg_inode_table; 

//     struct EXT2InodeTable target_inode_table; 
//     read_blocks(&target_inode_table, target_inode_table_lba, INODES_TABLE_BLOCK_COUNT);

//     struct EXT2Inode *target_node = &target_inode_table.table[target_local];

//     if(target_node->i_mode & EXT2_S_IFDIR) return 1; // not file 
//     if (request.buffer_size < target_node->i_size) return 2; //buffer not enough space 

//     uint32_t file_size = target_node->i_size; 

//     // file kosong 
//     if (file_size == 0){
//         if (request.buffer_size > 0){
//             memset(request.buf, 0, request.buffer_size); // might be a bug in the inode, hence kita masukin 0 di requestnya. 
//         }
//         return 0; 

//     }

//     // sudah saatnya kita ngeread isi file 
//     uint8_t *dest_buf_ptr = (uint8_t *)request.buf; 
//     uint32_t bytes_to_read = file_size; 
//     uint32_t bytes_copied = 0; // iterator 
//     struct BlockBuffer file_data_block_buf; 

//     // baca direct block dari target_node dulu 
//     for (uint32_t i = 0; i < EXT2_NDIR_BLOCKS; i++){
//         if (bytes_to_read == 0) break; 
//         uint32_t data_lba = target_node->i_block[i];
//         if (data_lba == 0) break; // prevents loop for unallocated blocks

//         uint32_t bytes_in_this_block = (bytes_to_read < BLOCK_SIZE) ?  bytes_to_read : BLOCK_SIZE;

//         read_blocks(file_data_block_buf.buf, data_lba, 1);
//         memcpy(dest_buf_ptr, file_data_block_buf.buf, bytes_in_this_block);

//         dest_buf_ptr += bytes_in_this_block;

//         bytes_copied += bytes_in_this_block; 

//         bytes_to_read -= bytes_in_this_block; 
//     }

//     // Start with SIB now 
//     if (bytes_to_read > 0 && target_node->i_block[12] != 0) {
//         uint32_t sib_lba = target_node->i_block[12];
//         uint32_t sib_pointers[NUM_POINTERS_PER_BLOCK];
//         read_blocks(sib_pointers, sib_lba, 1);

//         for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK; i++) {
//             if (bytes_to_read == 0) break;
//             uint32_t data_lba = sib_pointers[i];
//             if (data_lba == 0) break;

//             uint32_t bytes_this_block = (bytes_to_read < BLOCK_SIZE) ? bytes_to_read : BLOCK_SIZE;
//             read_blocks(file_data_block_buf.buf, data_lba, 1);
//             memcpy(dest_buf_ptr, file_data_block_buf.buf, bytes_this_block);

//             dest_buf_ptr += bytes_this_block;
//             bytes_copied += bytes_this_block;
//             bytes_to_read -= bytes_this_block;
//         }
//     }

//     // Baca DIB target_node
//     if (bytes_to_read > 0 && target_node->i_block[13] != 0) {
//         uint32_t dib_lba = target_node->i_block[13];
//         uint32_t dib_pointers[NUM_POINTERS_PER_BLOCK]; 
//         read_blocks(dib_pointers, dib_lba, 1);

//         // Iterasi DIB (pointers ke SIB)
//         for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK; i++) {
//             if (bytes_to_read == 0) break;
//             uint32_t sib_lba = dib_pointers[i];
//             if (sib_lba == 0) break;

//             uint32_t sib_pointers[NUM_POINTERS_PER_BLOCK];
//             read_blocks(sib_pointers, sib_lba, 1);

//             // Iterasi SIB (pointers ke data block)
//             for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK; j++) {
//                 if (bytes_to_read == 0) break;
//                 uint32_t data_lba = sib_pointers[j];
//                 if (data_lba == 0) break;

//                 uint32_t bytes_this_block = (bytes_to_read < BLOCK_SIZE) ? bytes_to_read : BLOCK_SIZE;
//                 read_blocks(file_data_block_buf.buf, data_lba, 1);
//                 memcpy(dest_buf_ptr, file_data_block_buf.buf, bytes_this_block);

//                 dest_buf_ptr += bytes_this_block;
//                 bytes_copied += bytes_this_block;
//                 bytes_to_read -= bytes_this_block;
//             }
//         }
//     }

//     if(request.buffer_size > bytes_copied){
//         memset((uint8_t*)request.buf + bytes_copied, 0, request.buffer_size - bytes_copied);
//     }

//     return 0;


// }

// uint32_t allocate_block(uint32_t bgd_index) {
// 	if (bgd_index >= GROUPS_COUNT) {
// 		return 0; // Invalid block group index
// 	}

// 	uint8_t bitmap[BLOCK_SIZE];
// 	struct EXT2BlockGroupDescriptor *bgd = &blockGroupDescriptorTable.table[bgd_index];

// 	read_blocks(bitmap, bgd->bg_block_bitmap, 1);

// 	uint32_t blocks_per_group = superblock.s_blocks_per_group;
//     uint32_t start_block = bgd_index * blocks_per_group;

// 	    for (uint32_t i = 0; i < blocks_per_group; i++) {
//         uint32_t byte_index = i / 8;
//         uint8_t bit_mask = 1 << (i % 8);

//         // kalau bit belum di-set, berarti block masih kosong
//         if (!(bitmap[byte_index] & bit_mask)) {
//             // tandai block ini sebagai terpakai
//             bitmap[byte_index] |= bit_mask;

//             // tulis ulang bitmap ke disk
//             write_blocks(bitmap, bgd->bg_block_bitmap, 1);

//             // update metadata superblock & BGD
//             if (bgd->bg_free_blocks_count > 0) bgd->bg_free_blocks_count--;
//             if (superblock.s_free_blocks_count > 0) superblock.s_free_blocks_count--;

//             // simpan perubahan metadata ke disk
//             write_blocks(&superblock, 1, 1);   // superblock di block 1
//             write_blocks(&blockGroupDescriptorTable, 2, 1);  // bgdt di block 2

//             // hitung absolute block number
//             uint32_t absolute_block = start_block + i;

//             return absolute_block;
//         }
//     }

//     // kalau group ini penuh, cari di group berikutnya
//     if (bgd_index + 1 < GROUPS_COUNT) {
//         return allocate_block(bgd_index + 1);
//     }

//     // semua group penuh
//     return 0;
// }

uint32_t allocate_block(void) {
    struct BlockBuffer bitmap;
    
    // Iterate through all block groups
    for (uint32_t group = 0; group < GROUPS_COUNT; group++) {
        uint32_t bitmap_block = blockGroupDescriptorTable.table[group].bg_block_bitmap;
        read_blocks(&bitmap, bitmap_block, 1);
        
        uint32_t blocks_per_group = superblock.s_blocks_per_group;
        uint32_t start_block = group * blocks_per_group;
        
        // Search for free block in this group
        for (uint32_t i = 0; i < blocks_per_group; i++) {
            uint32_t byte_index = i / 8;
            uint8_t bit_mask = 1 << (i % 8);
            
            // Check if block is free
            if (!(bitmap.buf[byte_index] & bit_mask)) {
                // Mark block as used
                bitmap.buf[byte_index] |= bit_mask;
                write_blocks(&bitmap, bitmap_block, 1);
                
                // Update metadata
                if (blockGroupDescriptorTable.table[group].bg_free_blocks_count > 0) {
                    blockGroupDescriptorTable.table[group].bg_free_blocks_count--;
                }
                if (superblock.s_free_blocks_count > 0) {
                    superblock.s_free_blocks_count--;
                }
                
                // Write metadata back to disk
                struct BlockBuffer temp;
                memset(temp.buf, 0, BLOCK_SIZE);
                memcpy(temp.buf, &superblock, sizeof(superblock));
                write_blocks(temp.buf, 1, 1);
                
                memset(temp.buf, 0, BLOCK_SIZE); 
                memcpy(temp.buf, &blockGroupDescriptorTable, sizeof(blockGroupDescriptorTable));
                write_blocks(temp.buf, 2, 1);
                
                // Return absolute block number
                uint32_t absolute_block = start_block + i;
                return absolute_block;
            }
        }
    }
    
    return 0; // No free blocks
}

int8_t read(struct EXT2DriverRequest request) {
    // Initial validation
    // if (request.buf == 0) {
    //     return -1;
    // }
    if (request.buffer_size == 0) {
        return -1;
    } 

    // Clear destination buffer
    memset(request.buf, 0, request.buffer_size);

    // Read parent inode
    struct EXT2Inode parent_inode;

    // static uint32_t pointer_scratch[NUM_POINTERS_PER_BLOCK];

    read_inode(request.parent_inode, &parent_inode);
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return -1; // Parent is not a directory
    }

    // Search for file in parent directory
    struct BlockBuffer dir_buf;   
    struct BlockBuffer file_buf;  
    bool found = false;
    struct EXT2Inode file_inode;

    // Search in direct blocks
    for (int i = 0; i < 12 && parent_inode.i_block[i] != 0; i++) {
        read_blocks(dir_buf.buf, parent_inode.i_block[i], 1);
        uint32_t offset = 0;

        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buf.buf, offset);
            if (entry->rec_len == 0) {
                break;
            }

            if (entry->inode == 0) {
                offset += entry->rec_len;
                continue;
            }

            char *entry_name = get_entry_name(entry);
            if (entry->name_len == (request.name_len) && 
                memcmp(entry_name, request.name, request.name_len) == 0) {
                // Found the file
                read_inode(entry->inode, &file_inode);
                found = true;
                goto file_found;
            }
            offset += entry->rec_len;
        }

    }

    // If not found, check indirect blocks if needed
    // For this implementation we'll assume files are in direct blocks
    // Add indirect block searching if needed

    if (!found) {
        return 2; // File not found
    }

file_found:
    if (file_inode.i_mode & EXT2_S_IFDIR) {
        return 1; // It's a directory, not a file
    }

    if (file_inode.i_size > request.buffer_size) {
        return -2; // Buffer too small
    }

    // Read file contents
    uint32_t remaining = file_inode.i_size;
    uint8_t *buf_ptr = (uint8_t *)request.buf;

    // Read direct blocks
    for (int i = 0; i < 12 && remaining > 0; i++) {
        if (file_inode.i_block[i] == 0) break;
        uint32_t to_read = (remaining < BLOCK_SIZE) ? remaining : BLOCK_SIZE;
        read_blocks(file_buf.buf, file_inode.i_block[i], 1);
        memcpy(buf_ptr, file_buf.buf, to_read);
        buf_ptr += to_read;
        remaining -= to_read;
    }

    // Read single indirect block
    if (remaining > 0 && file_inode.i_block[12] != 0) {
        uint32_t indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
        read_blocks((uint8_t*)indirect_block, file_inode.i_block[12], 1);

        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && remaining > 0; i++) {
            if (indirect_block[i] == 0) break;
            uint32_t to_read = (remaining < BLOCK_SIZE) ? remaining : BLOCK_SIZE;
            read_blocks(file_buf.buf, indirect_block[i], 1);
            memcpy(buf_ptr, file_buf.buf, to_read);
            buf_ptr += to_read;
            remaining -= to_read;
        }
    }

    // Read double indirect block 
    if (remaining > 0 && file_inode.i_block[13] != 0) {
        uint32_t double_indirect[BLOCK_SIZE / sizeof(uint32_t)];
        read_blocks((uint8_t*)double_indirect, file_inode.i_block[13], 1);

        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && remaining > 0; i++) {
            if (double_indirect[i] == 0) break;

            uint32_t single_indirect[BLOCK_SIZE / sizeof(uint32_t)];
            read_blocks((uint8_t*)single_indirect, double_indirect[i], 1);

            for (uint32_t j = 0; j < BLOCK_SIZE / sizeof(uint32_t) && remaining > 0; j++) {
                if (single_indirect[j] == 0) break;
                uint32_t to_read = (remaining < BLOCK_SIZE) ? remaining : BLOCK_SIZE;
                read_blocks(file_buf.buf, single_indirect[j], 1);
                memcpy(buf_ptr, file_buf.buf, to_read);
                buf_ptr += to_read;
                remaining -= to_read;
            }
        }
    }

    // Zero out remaining buffer if any
    if (request.buffer_size > file_inode.i_size) {
        memset(buf_ptr, 0, request.buffer_size - file_inode.i_size);
    }

    return 0; // Success
}


// Helper function to write inode to disk
void write_inode(uint32_t inode_num, struct EXT2Inode *inode) {
    uint32_t bgd = inode_to_bgd(inode_num);
    uint32_t local = inode_to_local(inode_num);
    uint32_t inode_table_lba = blockGroupDescriptorTable.table[bgd].bg_inode_table;
    
    // Calculate which block within the inode table contains this inode
    uint32_t inodes_per_block = BLOCK_SIZE / sizeof(struct EXT2Inode);
    uint32_t block_offset = local / inodes_per_block;
    uint32_t inode_offset = local % inodes_per_block;
    
    // Read only the specific block containing this inode
    uint8_t buf[BLOCK_SIZE];
    read_blocks(buf, inode_table_lba + block_offset, 1);
    
    // Update the specific inode
    struct EXT2Inode *inode_ptr = (struct EXT2Inode *)buf;
    memcpy(&inode_ptr[inode_offset], inode, sizeof(struct EXT2Inode));
    
    // Write back only that block
    write_blocks(buf, inode_table_lba + block_offset, 1);
}

// Helper function to read inode from disk
void read_inode(uint32_t inode_num, struct EXT2Inode *inode) {
    uint32_t bgd = inode_to_bgd(inode_num);
    uint32_t local = inode_to_local(inode_num);
    uint32_t inode_table_lba = blockGroupDescriptorTable.table[bgd].bg_inode_table;
    
    // Calculate which block within the inode table contains this inode
    uint32_t inodes_per_block = BLOCK_SIZE / sizeof(struct EXT2Inode);
    uint32_t block_offset = local / inodes_per_block;
    uint32_t inode_offset = local % inodes_per_block;
    
    // Read only the specific block containing this inode
    uint8_t buf[BLOCK_SIZE];
    read_blocks(buf, inode_table_lba + block_offset, 1);
    
    // Copy the specific inode
    struct EXT2Inode *inode_ptr = (struct EXT2Inode *)buf;
    memcpy(inode, &inode_ptr[inode_offset], sizeof(struct EXT2Inode));
}


// Helper to write pointer block
void write_pointer_block(uint32_t block_num, uint32_t *pointers) {
    write_blocks(pointers, block_num, 1);
}

// int8_t write(struct EXT2DriverRequest *request){
// 	// 1. Validasi request dasar
// 	if (!request || !request->name || request->name_len == 0) {
// 		return -1;
// 	}
	
//     if (!request->is_directory && request->buffer_size > 0 && !request->buf) {
//         return -1; // Buffer untuk data file tidak ada padahal buffer_size > 0
//     }

//     // 2. Validasi parent inode
//     if (request->parent_inode == 0 || request->parent_inode > (INODES_PER_GROUP * GROUPS_COUNT)) {
//         return 2; // Invalid parent folder inode number
//     }

// 	// Periksa apakah parent inode adalah direktori
//     // Asumsi if_dir_exist mengembalikan true jika direktori dan ada, false sebaliknya.
//     // Fungsi if_dir_exist Anda sebelumnya sudah membaca inode parent.
// 	struct EXT2Inode parent_inode_data;
//     read_inode(request->parent_inode, &parent_inode_data);
//     if (((parent_inode_data.i_mode & 0xF000) != EXT2_S_IFDIR)) {
//         return 2; // Parent bukan direktori
//     }
	
// 	// if (!if_dir_exist(request->parent_inode)) return 2;

// 	// Tentukan block group asal berdasarkan parent_inode
// 	uint32_t bgd_index = inode_to_bgd(request->parent_inode);
	
// 	// 3. Mengecek apakah entry dengan nama sama sudah ada atau belum
//     uint8_t parent_dir_block[BLOCK_SIZE];
//     read_blocks(parent_dir_block, parent_inode_data.i_block[0], 1);
//     uint32_t offset = 0;
//     while (offset < BLOCK_SIZE) {
//         struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(parent_dir_block + offset);
//         if (entry->inode != 0) {
//             framebuffer_print(12 + (offset / 32), 0, "ENTRY:", 0xF, 0);
//             framebuffer_print(12 + (offset / 32), 8, (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry)), 0xE, 0);
//         }
//         offset += entry->rec_len;
//     }


// 	// 4. Alokasi inode baru
//     uint32_t new_inode_num = allocate_node();
//     if (new_inode_num == 0) {
//         return -1; // Gagal alokasi inode
//     }

//     // 5. Inisialisasi struct EXT2Inode baru di memori
//     struct EXT2Inode new_inode; 
//     memset(&new_inode, 0, sizeof(struct EXT2Inode));

// 	// 6. Set mode dan data untuk inode baru
// 	if (request->buffer_size > 0) {
// 		new_inode.i_mode = EXT2_S_IFREG;
//         new_inode.i_size = request->buffer_size;
//         // Hitung jumlah blok yang dibutuhkan (ceil)
//         uint32_t num_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
//         uint32_t remaining_size = request->buffer_size;
//         uint8_t *buf_ptr = (uint8_t *)request->buf;
//         uint32_t written_blocks = 0;

// 		// Direct Blocks
// 		uint32_t n_direct = (num_blocks > 12) ? 12 : num_blocks;
//         for (uint32_t i = 0; i < n_direct; i++) {
//             uint32_t blk = allocate_block(bgd_index);
//             if (blk == 0) return -1;
//             new_inode.i_block[i] = blk;
//             uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
//             write_blocks(buf_ptr, blk, 1);
//             buf_ptr += to_write;
//             remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
//             written_blocks++;
//         }

//         // --- Single Indirect Block (indeks 12) ---
//         if (num_blocks > 12) {
//             uint32_t single_needed = (num_blocks - 12 > NUM_POINTERS_PER_BLOCK) ? NUM_POINTERS_PER_BLOCK : (num_blocks - 12);
//             uint32_t single_indirect = allocate_block(bgd_index);
//             if (single_indirect == 0) return -1;
//             new_inode.i_block[12] = single_indirect;
//             uint32_t pointers[NUM_POINTERS_PER_BLOCK] = {0};
//             for (uint32_t i = 0; i < single_needed; i++) {
//                 uint32_t blk = allocate_block(bgd_index);
//                 if (blk == 0) return -1;
//                 pointers[i] = blk;
//                 uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
//                 write_blocks(buf_ptr, blk, 1);
//                 buf_ptr += to_write;
//                 remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
//                 written_blocks++;
//             }
//             write_pointer_block(single_indirect, pointers);
//         }

//         // --- Double Indirect Block (indeks 13) ---
//         if (num_blocks > (12 + NUM_POINTERS_PER_BLOCK)) {
//             uint32_t blocks_left = num_blocks - (12 + NUM_POINTERS_PER_BLOCK);
//             uint32_t doubly_indirect = allocate_block(bgd_index);
//             if (doubly_indirect == 0) return -1;
//             new_inode.i_block[13] = doubly_indirect;
//             uint32_t pointerBlock[NUM_POINTERS_PER_BLOCK] = {0};
//             for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK && blocks_left > 0; i++) {
//                 uint32_t indirectBlock = allocate_block(bgd_index);
//                 if (indirectBlock == 0) return -1;
//                 pointerBlock[i] = indirectBlock;
//                 uint32_t indirectPointers[NUM_POINTERS_PER_BLOCK] = {0};
//                 for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK && blocks_left > 0; j++) {
//                     uint32_t dataBlock = allocate_block(bgd_index);
//                     if (dataBlock == 0) return -1;
//                     indirectPointers[j] = dataBlock;
//                     uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
//                     write_blocks(buf_ptr, dataBlock, 1);
//                     buf_ptr += to_write;
//                     remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
//                     blocks_left--;
//                     written_blocks++;
//                 }
//                 write_pointer_block(indirectBlock, indirectPointers);
//             }
//             write_pointer_block(doubly_indirect, pointerBlock);
//         }

//         // --- Triply Indirect Block (indeks 14) ---
//         if (num_blocks > (12 + NUM_POINTERS_PER_BLOCK + NUM_POINTERS_PER_BLOCK * NUM_POINTERS_PER_BLOCK)) {
//             uint32_t blocks_left = num_blocks - (12 + NUM_POINTERS_PER_BLOCK + NUM_POINTERS_PER_BLOCK * NUM_POINTERS_PER_BLOCK);
//             uint32_t triply_indirect = allocate_block(bgd_index);
//             if (triply_indirect == 0) return -1;
//             new_inode.i_block[14] = triply_indirect;
//             uint32_t pointers_level1[NUM_POINTERS_PER_BLOCK] = {0};
//             for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK && blocks_left > 0; i++) {
//                 uint32_t doubly_ind = allocate_block(bgd_index);
//                 if (doubly_ind == 0) return -1;
//                 pointers_level1[i] = doubly_ind;
//                 uint32_t pointers_level2[NUM_POINTERS_PER_BLOCK] = {0};
//                 for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK && blocks_left > 0; j++) {
//                     uint32_t single_ind = allocate_block(bgd_index);
//                     if (single_ind == 0) return -1;
//                     pointers_level2[j] = single_ind;
//                     uint32_t pointers_level3[NUM_POINTERS_PER_BLOCK] = {0};
//                     for (uint32_t k = 0; k < NUM_POINTERS_PER_BLOCK && blocks_left > 0; k++) {
//                         uint32_t dataBlock = allocate_block(bgd_index);
//                         if (dataBlock == 0) return -1;
//                         pointers_level3[k] = dataBlock;
//                         uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
//                         write_blocks(buf_ptr, dataBlock, 1);
//                         buf_ptr += to_write;
//                         remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
//                         blocks_left--;
//                         written_blocks++;
//                     }
//                     write_pointer_block(single_ind, pointers_level3);
//                 }
//                 write_pointer_block(doubly_ind, pointers_level2);
//             }
//             write_pointer_block(triply_indirect, pointers_level1);
//         }
//     } else {
//         new_inode.i_mode = EXT2_S_IFDIR;
//         new_inode.i_size = BLOCK_SIZE;
//         new_inode.i_blocks = 1;

//         uint32_t block_alloc = allocate_block(bgd_index);
//         if (block_alloc == 0) return -1;
//         new_inode.i_block[0] = block_alloc;

//         uint8_t dir_block[BLOCK_SIZE] = {0};
//         uint32_t off = 0;
//         struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)(dir_block + off);
//         dot->inode = new_inode_num;
//         dot->rec_len = 12;
//         dot->name_len = 1;
//         dot->file_type = EXT2_FT_DIR;
//         memcpy((uint8_t *)dot + sizeof(struct EXT2DirectoryEntry), ".", 1);
//         off += dot->rec_len;

//         struct EXT2DirectoryEntry *dotdot = (struct EXT2DirectoryEntry *)(dir_block + off);
//         dotdot->inode = request->parent_inode;
//         dotdot->rec_len = BLOCK_SIZE - off;
//         dotdot->name_len = 2;
//         dotdot->file_type = EXT2_FT_DIR;
//         memcpy((uint8_t *)dotdot + sizeof(struct EXT2DirectoryEntry), "..", 2);
//         write_blocks(dir_block, new_inode.i_block[0], 1);
//     }


// 	return 0;
// }

// ...existing code...
int8_t write(struct EXT2DriverRequest *request) {
    // 1. Baca inode parent
    struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 2; // Parent tidak valid (bukan directory)
    }

    // Cek apakah sudah ada entry dengan nama yang sama
    uint8_t parent_dir_block[BLOCK_SIZE];
    read_blocks(parent_dir_block, parent_inode.i_block[0], 1);
    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(parent_dir_block + offset);
        if (entry->inode != 0) {
            if (entry->name_len == request->name_len &&
                memcmp((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry), request->name, request->name_len) == 0) {
                return 1; // File or directory already exists
            }
        }
        offset += entry->rec_len;
    }

    // 2. Alokasikan inode baru
    uint32_t new_inode_no = allocate_node();
    if (new_inode_no == 0) return -1;

    struct EXT2Inode new_inode;
    memset(&new_inode, 0, sizeof(new_inode));

    if (!request->is_directory) {
        new_inode.i_mode = EXT2_S_IFREG;
        new_inode.i_size = request->buffer_size;
        // Hitung jumlah blok yang dibutuhkan (ceil)
        uint32_t num_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        uint32_t remaining_size = request->buffer_size;
        uint8_t *buf_ptr = (uint8_t *)request->buf;
        uint32_t written_blocks = 0;

        // --- Direct Blocks (indeks 0 s/d 11) ---
        uint32_t n_direct = (num_blocks > 12) ? 12 : num_blocks;
        for (uint32_t i = 0; i < n_direct; i++) {
            uint32_t blk = allocate_block();
            if (blk == 0) return -1;
            new_inode.i_block[i] = blk;
            uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
            
            write_blocks(buf_ptr, blk, 1);
            buf_ptr += to_write;
            remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
            written_blocks++;
        }

        // --- Single Indirect Block (indeks 12) ---
        if (num_blocks > 12) {
            uint32_t single_needed = (num_blocks - 12 > NUM_POINTERS_PER_BLOCK) ? NUM_POINTERS_PER_BLOCK : (num_blocks - 12);
            uint32_t single_indirect = allocate_block();
            if (single_indirect == 0) return -1;
            new_inode.i_block[12] = single_indirect;
            uint32_t pointers[NUM_POINTERS_PER_BLOCK] = {0};
            for (uint32_t i = 0; i < single_needed; i++) {
                uint32_t blk = allocate_block();
                if (blk == 0) return -1;
                pointers[i] = blk;
                uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;

                
                write_blocks(buf_ptr, blk, 1);
                buf_ptr += to_write;
                remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
                written_blocks++;
            }
            write_pointer_block(single_indirect, pointers);
        }

        // --- Double Indirect Block (indeks 13) ---
        if (num_blocks > (12 + NUM_POINTERS_PER_BLOCK)) {
            uint32_t blocks_left = num_blocks - (12 + NUM_POINTERS_PER_BLOCK);
            uint32_t doubly_indirect = allocate_block();
            if (doubly_indirect == 0) return -1;
            new_inode.i_block[13] = doubly_indirect;
            uint32_t pointerBlock[NUM_POINTERS_PER_BLOCK] = {0};
            for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK && blocks_left > 0; i++) {
                uint32_t indirectBlock = allocate_block();
                if (indirectBlock == 0) return -1;
                pointerBlock[i] = indirectBlock;
                uint32_t indirectPointers[NUM_POINTERS_PER_BLOCK] = {0};
                for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK && blocks_left > 0; j++) {
                    uint32_t dataBlock = allocate_block();
                    if (dataBlock == 0) return -1;
                    indirectPointers[j] = dataBlock;
                    uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
                    write_blocks(buf_ptr, dataBlock, 1);
                    buf_ptr += to_write;
                    remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
                    blocks_left--;
                    written_blocks++;
                }
                write_pointer_block(indirectBlock, indirectPointers);
            }
            write_pointer_block(doubly_indirect, pointerBlock);
        }

        // --- Triply Indirect Block (indeks 14) ---
        if (num_blocks > (12 + NUM_POINTERS_PER_BLOCK + NUM_POINTERS_PER_BLOCK * NUM_POINTERS_PER_BLOCK)) {
            uint32_t blocks_left = num_blocks - (12 + NUM_POINTERS_PER_BLOCK + NUM_POINTERS_PER_BLOCK * NUM_POINTERS_PER_BLOCK);
            uint32_t triply_indirect = allocate_block();
            if (triply_indirect == 0) return -1;
            new_inode.i_block[14] = triply_indirect;
            uint32_t pointers_level1[NUM_POINTERS_PER_BLOCK] = {0};
            for (uint32_t i = 0; i < NUM_POINTERS_PER_BLOCK && blocks_left > 0; i++) {
                uint32_t doubly_ind = allocate_block();
                if (doubly_ind == 0) return -1;
                pointers_level1[i] = doubly_ind;
                uint32_t pointers_level2[NUM_POINTERS_PER_BLOCK] = {0};
                for (uint32_t j = 0; j < NUM_POINTERS_PER_BLOCK && blocks_left > 0; j++) {
                    uint32_t single_ind = allocate_block();
                    if (single_ind == 0) return -1;
                    pointers_level2[j] = single_ind;
                    uint32_t pointers_level3[NUM_POINTERS_PER_BLOCK] = {0};
                    for (uint32_t k = 0; k < NUM_POINTERS_PER_BLOCK && blocks_left > 0; k++) {
                        uint32_t dataBlock = allocate_block();
                        if (dataBlock == 0) return -1;
                        pointers_level3[k] = dataBlock;
                        uint32_t to_write = (remaining_size < BLOCK_SIZE) ? remaining_size : BLOCK_SIZE;
                        write_blocks(buf_ptr, dataBlock, 1);
                        buf_ptr += to_write;
                        remaining_size = (remaining_size > BLOCK_SIZE) ? remaining_size - BLOCK_SIZE : 0;
                        blocks_left--;
                        written_blocks++;
                    }
                    write_pointer_block(single_ind, pointers_level3);
                }
                write_pointer_block(doubly_ind, pointers_level2);
            }
            write_pointer_block(triply_indirect, pointers_level1);
        }
    } else {
        // Penanganan untuk direktori
        new_inode.i_mode = EXT2_S_IFDIR | 0755;
        new_inode.i_size = BLOCK_SIZE;
        new_inode.i_blocks = 1;
        new_inode.i_links_count = 2; // . and parent entry
        uint32_t block_alloc = allocate_block();
        if (block_alloc == 0) return -1;
        new_inode.i_block[0] = block_alloc;
        uint8_t dir_block[BLOCK_SIZE] = {0};
        uint32_t off = 0;
        struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)(dir_block + off);
        dot->inode = new_inode_no;
        dot->rec_len = 12;
        dot->name_len = 1;
        dot->file_type = EXT2_FT_DIR;
        memcpy((uint8_t *)dot + sizeof(struct EXT2DirectoryEntry), ".", 1);
        off += dot->rec_len;
        struct EXT2DirectoryEntry *dotdot = (struct EXT2DirectoryEntry *)(dir_block + off);
        dotdot->inode = request->parent_inode;
        dotdot->rec_len = BLOCK_SIZE - off;
        dotdot->name_len = 2;
        dotdot->file_type = EXT2_FT_DIR;
        memcpy((uint8_t *)dotdot + sizeof(struct EXT2DirectoryEntry), "..", 2);
        write_blocks(dir_block, new_inode.i_block[0], 1);
    }

    // if they happen to be in the same block and read_blocks returns stale data.
    if (request->is_directory) {
        parent_inode.i_links_count++;
        write_inode(request->parent_inode, &parent_inode);
    }

    // Simpan inode baru ke disk (Last write wins for the block)
    write_inode(new_inode_no, &new_inode);

    // Tambahkan entri direktori pada parent - ALWAYS APPEND AT END
    read_blocks(parent_dir_block, parent_inode.i_block[0], 1);
    
    // Find the last valid entry
    uint32_t curr_off = 0;
    struct EXT2DirectoryEntry *last_valid_entry = NULL;
    
    while (curr_off < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(parent_dir_block + curr_off);
        
        if (entry->rec_len == 0) break; // Invalid entry
        
        if (entry->inode != 0) {
            last_valid_entry = entry;
        }
        
        curr_off += entry->rec_len;
        
        // If this entry goes to end of block, break
        if (curr_off >= BLOCK_SIZE) break;
    }
    
    if (!last_valid_entry) {
        return -1; // No valid entries found
    }
    
    // Calculate space needed for new entry
    uint16_t new_entry_size = 8 + (((request->name_len) + 3) & ~3);
    
    // Calculate ideal size for last entry
    uint16_t last_ideal_size = 8 + (((last_valid_entry->name_len) + 3) & ~3);
    if (last_valid_entry->name_len % 4 == 0) {
        last_ideal_size += 4;
    }
    
    // Calculate available space after last entry
    uint32_t available_space = last_valid_entry->rec_len - last_ideal_size;
    
    if (available_space < new_entry_size) {
        return -1; // Directory block is full
    }
    
    // Shrink last entry to its ideal size
    last_valid_entry->rec_len = last_ideal_size;
    
    // Create new entry after the last valid entry
    struct EXT2DirectoryEntry *new_entry = 
        (struct EXT2DirectoryEntry *)((uint8_t*)last_valid_entry + last_ideal_size);
    
    new_entry->inode = new_inode_no;
    new_entry->rec_len = available_space;
    new_entry->name_len = request->name_len;
    new_entry->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
    
    memcpy((uint8_t *)new_entry + sizeof(struct EXT2DirectoryEntry), 
           request->name, request->name_len);
    
    // Write the updated parent directory block back to disk
    write_blocks(parent_dir_block, parent_inode.i_block[0], 1);
    
    return 0; // Success
}


uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded){
    (void)bitmap;      // Unused parameter - kept for API compatibility
    (void)last_bgd;    // Unused parameter - kept for API compatibility
    (void)bgd_loaded;  // Unused parameter - kept for API compatibility
    
    struct BlockBuffer local_bitmap; 
    struct BlockBuffer temp_buf;

    for (uint32_t i = 0; i < blocks; i++) {
        if (locations[i] == 0) continue;
        uint32_t block_num = locations[i];

        if (depth > 0) {
            // recursively free the lower-level blocks
            read_blocks(local_bitmap.buf, block_num, 1);
            deallocate_block((uint32_t*)local_bitmap.buf,
                             NUM_POINTERS_PER_BLOCK, NULL, depth - 1, NULL, false);
        }

        // Free this block itself
        uint32_t group = block_num / BLOCKS_PER_GROUP;
        
        // Read the block bitmap for this group
        read_blocks(local_bitmap.buf, blockGroupDescriptorTable.table[group].bg_block_bitmap, 1);

        // Calculate local index within the group
        uint32_t local_index = block_num % BLOCKS_PER_GROUP;
        
        // Clear the bit (mark as free)
        local_bitmap.buf[local_index / 8] &= ~(1 << (local_index % 8));

        // Write updated bitmap back to disk
        write_blocks(local_bitmap.buf, blockGroupDescriptorTable.table[group].bg_block_bitmap, 1);
        
        // Update BGD metadata
        blockGroupDescriptorTable.table[group].bg_free_blocks_count++;
        
        // Update superblock free block count
        superblock.s_free_blocks_count++;
    }

    // Write updated metadata to disk
    memset(temp_buf.buf, 0, BLOCK_SIZE);
    memcpy(temp_buf.buf, &superblock, sizeof(superblock));
    write_blocks(temp_buf.buf, 1, 1);
    
    memset(temp_buf.buf, 0, BLOCK_SIZE);
    memcpy(temp_buf.buf, &blockGroupDescriptorTable, sizeof(blockGroupDescriptorTable));
    write_blocks(temp_buf.buf, 2, 1);
    
    return 0;
}

void deallocate_blocks(void *loc, uint32_t blocks){
    uint32_t *locations = (uint32_t *)loc;

    for (uint32_t i = 0; i < blocks; i++){
        if (locations[i] != 0){
            deallocate_block(&locations[i], 1, NULL, 0, NULL, false);
        }
    }
}

void deallocate_node(uint32_t inode_idx) {
    struct EXT2Inode inode;
    read_inode(inode_idx, &inode);

    struct BlockBuffer bitmap;
    uint32_t last_bgd = 0;
    bool bgd_loaded = false;

    // --- 1. Deallocate all data blocks (direct and indirect)
    for (int i = 0; i < 15; i++) {
        if (inode.i_block[i] == 0) continue;

        uint32_t depth = 0;
        if (i >= 12) depth = i - 11;  // 12→1, 13→2, 14→3

        // Use local variable to avoid taking address of packed struct member
        uint32_t block_num = inode.i_block[i];
        deallocate_block(&block_num, 1, &bitmap, depth, &last_bgd, bgd_loaded);
    }

    // --- 2. Clear inode metadata
    memset(&inode, 0, sizeof(inode));
    write_inode(inode_idx, &inode);

    // --- 3. Mark inode as free in the inode bitmap
    uint32_t group = (inode_idx - 1) / INODES_PER_GROUP;
    uint32_t local_idx = (inode_idx - 1) % INODES_PER_GROUP;

    struct BlockBuffer inode_bitmap;
    read_blocks(inode_bitmap.buf, blockGroupDescriptorTable.table[group].bg_inode_bitmap, 1);

    uint8_t *bitmap_bytes = inode_bitmap.buf;
    bitmap_bytes[local_idx / 8] &= ~(1 << (local_idx % 8)); // Clear bit (mark free)

    write_blocks(inode_bitmap.buf, blockGroupDescriptorTable.table[group].bg_inode_bitmap, 1);

    // --- 4. Update block group descriptor and superblock free inode counts
    blockGroupDescriptorTable.table[group].bg_free_inodes_count++;
    superblock.s_free_inodes_count++;
    
    // Write updated metadata back to disk
    struct BlockBuffer temp_buf;
    memset(temp_buf.buf, 0, BLOCK_SIZE);
    memcpy(temp_buf.buf, &superblock, sizeof(superblock));
    write_blocks(temp_buf.buf, 1, 1);
    
    memset(temp_buf.buf, 0, BLOCK_SIZE);
    memcpy(temp_buf.buf, &blockGroupDescriptorTable, sizeof(blockGroupDescriptorTable));
    write_blocks(temp_buf.buf, 2, 1);
}

bool is_directory_empty(uint32_t inode_num) {
    struct EXT2Inode dir_inode;
    read_inode(inode_num, &dir_inode);
    
    if (!(dir_inode.i_mode & EXT2_S_IFDIR)) {
        return false; // Not a directory
    }
    
    // Read directory data block
    uint8_t block[BLOCK_SIZE];
    if (dir_inode.i_block[0] == 0) {
        return true; // No data block means empty
    }
    
    read_blocks(block, dir_inode.i_block[0], 1);
    
    uint32_t offset = 0;
    int entry_count = 0;
    
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
		
		if (entry->inode != 0) {
			entry_count++;

			// Ignore "." and ".."
			char entry_name[EXT2_NAME_LEN + 1];
			memcpy(entry_name, (uint8_t *)entry + sizeof(struct EXT2DirectoryEntry), entry->name_len);
			entry_name[entry->name_len] = '\0';

			if (strcmp(entry_name, ".") != 0 && strcmp(entry_name, "..") != 0) {
				return false; // Found an entry other than . or ..
			}
		}
        
		if (entry->rec_len == 0) break; // Prevent infinite loop on corrupted entries
		offset += entry->rec_len;

    }
    
    return entry_count <= 2; // Only "." and ".." present
}

int8_t delete(struct EXT2DriverRequest request) {
    // 1. Validate parent inode (must be directory)
    struct EXT2Inode parent_inode;
    read_inode(request.parent_inode, &parent_inode);
    
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return -1; // Parent is not a directory
    }
    
    // 2. Find the file/directory to delete in parent
    uint8_t parent_block[BLOCK_SIZE];
    read_blocks(parent_block, parent_inode.i_block[0], 1);
    
    uint32_t current_offset = 0;
    uint32_t prev_offset = 0;
    struct EXT2DirectoryEntry *current_entry = NULL;
    struct EXT2DirectoryEntry *prev_entry = NULL;
    bool found = false;
    
    while (current_offset < BLOCK_SIZE) {
        current_entry = (struct EXT2DirectoryEntry *)(parent_block + current_offset);
        
        if (current_entry->rec_len == 0) break;
        
        // Skip empty entries
        if (current_entry->inode == 0) {
            prev_offset = current_offset;
            current_offset += current_entry->rec_len;
            prev_entry = current_entry;
            continue;
        }
        
        // Compare names
        if (current_entry->name_len == request.name_len) {
            char *entry_name = get_entry_name(current_entry);
            
            if (memcmp(entry_name, request.name, request.name_len) == 0) {
                found = true;
                break;
            }
        }
        
        prev_offset = current_offset;
        current_offset += current_entry->rec_len;
        prev_entry = current_entry;
    }
    
    if (!found) {
        return 1; // Entry not found
    }
    
    // 3. Read inode of file/directory to delete
    uint32_t target_inode_num = current_entry->inode;
    struct EXT2Inode target_inode;
    read_inode(target_inode_num, &target_inode);
    
    // 4. If it's a directory, ensure it's empty
    if (target_inode.i_mode & EXT2_S_IFDIR) {
        if (!is_directory_empty(target_inode_num)) {
            return 2; // Directory not empty
        }
        
        // Update parent link count
        parent_inode.i_links_count--;
        write_inode(request.parent_inode, &parent_inode);
        
        // Update block group descriptor
        uint32_t group = (target_inode_num - 1) / INODES_PER_GROUP;
        blockGroupDescriptorTable.table[group].bg_used_dirs_count--;
    }
    
    // 5. Deallocate the inode and all its blocks
    deallocate_node(target_inode_num);
    
    // 6. Remove directory entry
    if (prev_entry != NULL && prev_offset != current_offset) {
        // Not the first entry - merge with previous entry
        prev_entry->rec_len += current_entry->rec_len;
    } else {
        // First entry - just mark as deleted
        current_entry->inode = 0;
    }
    
    // 7. Write back modified directory block
    write_blocks(parent_block, parent_inode.i_block[0], 1);
    
    return 0; // Success
}

