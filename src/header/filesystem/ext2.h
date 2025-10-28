#ifndef _EXT2_H
#define _EXT2_H

#include "../driver/disk.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../stdlib/string.h"


/* -- IF2130 File System constants -- */
#define BOOT_SECTOR 0 // legacy from FAT32 filesystem IF2130 OS
#define DISK_SPACE 4194304u // 4MB disk space (because our disk or storage.bin is 4MB)
#define EXT2_SUPER_MAGIC 0xEF53 // this indicating that the filesystem used by OS is ext2
#define INODE_SIZE sizeof(struct EXT2Inode) // size of inode
#define INODES_PER_TABLE (BLOCK_SIZE / INODE_SIZE) // number of inode per block (512 / )
#define GROUPS_COUNT (BLOCK_SIZE / sizeof(struct EXT2BlockGroupDescriptor)) / 2u // number of groups in the filesystem
#define BLOCKS_PER_GROUP (DISK_SPACE / BLOCK_SIZE / GROUPS_COUNT) // number of blocks per group
#define INODES_TABLE_BLOCK_COUNT 16u 
#define INODES_PER_GROUP (INODES_PER_TABLE * INODES_TABLE_BLOCK_COUNT) // number of inodes per group



/**
 * inodes constant 
 * - reference: https://www.nongnu.org/ext2-doc/ext2.html#inode-table
 */
#define EXT2_S_IFREG 0x8000 // regular file 
#define EXT2_S_IFDIR 0x4000 // directory


/* FILE TYPE CONSTANT*/
/**
 * reference: 
 * - https://www.nongnu.org/ext2-doc/ext2.html#linked-directories
 * - Table 4.2. Defined Inode File Type Values
 */

#define EXT2_FT_UNKNOWN 0 // Unknown File Type
#define EXT2_FT_REG_FILE 1 // Regular File
#define EXT2_FT_DIR 2 // Directory
#define EXT2_FT_NEXT 3 // Character Special File


#define EXT2_NDIR_BLOCKS 12
#define EXT2_IND_BLOCK 12 
#define EXT2_DIND_BLOCK 13
#define EXT2_TIND_BLOCK 14 
#define EXT2_N_BLOCKS 15
#define NUM_POINTERS_PER_BLOCK (BLOCK_SIZE / sizeof(uint32_t))

/**
 * EXT2DriverRequest
 * Derived dand modified from FAT32DriverRequest legacy IF2130 OS 
 */
struct EXT2DriverRequest
{
    void *buf; 
    char *name; 
    uint8_t name_len; 
    uint32_t parent_inode; 
    uint32_t buffer_size; 

    bool is_directory; 
}__attribute__((packed));

/**
 * EXT2Superblock: 
 * - https://www.nongnu.org/ext2-doc/ext2.html#superblock
 */
struct EXT2Superblock
{
    uint32_t s_inodes_count;        // 32bit value indicating the total number of inodes, both used and free, in the file system 
    uint32_t s_blocks_count;        // 32bit value indicating the total number of blocks in the system including all used, free and reserved 

    uint32_t s_r_blocks_count;      // 32bit value indicating the total number of blocks reserved for the usage of the super user. {maybe not used because there is no superuser in our system} 
    uint32_t s_free_blocks_count;   // 32bit value indicating the total number of free blocks, including the number of reserved blocks 
    uint32_t s_free_inodes_count;   // 32bit value indicating the total number of free inodes. This is a sum of all free inodes of all the block groups.
    uint32_t s_first_data_block;    // 32bit value identifying the first data block, in other word the id of the block containing the superblock structure.
    uint32_t s_first_ino;           // 32bit value indicating the first inode that can be used. Set this to 1, indicating root inode (maybe)

    uint32_t s_blocks_per_group;    
    /** 32bit value indicating the total number of blocks per group. 
     *  This value in combination with s_first_data_block can be used to determine the block groups boundaries. 
     *  Due to volume size boundaries, the last block group might have a smaller number of blocks than what is specified in this field. */

    uint32_t s_frags_per_group; 
    /**
     * 32bit value indicating the total number of fragments per group. It is also used to determine the size of the block bitmap of each block group.
     */

    uint32_t s_inodes_per_group; 
    /**
     * 32bit value indicating the total number of inodes per group. This is also used to determine the size of the inode bitmap of each block group. 
     * Note that you cannot have more than (block size in bytes * 8) inodes per group as the inode bitmap must fit within a single block. 
     * This value must be a perfect multiple of the number of inodes that can fit in a block ((1024<<s_log_block_size)/s_inode_size).
     */

    uint16_t s_magic; // 16bit value indicating the file system type. For ext2, this value is 0xEF53.(DEFINE as EXT2_SUPER_MAGIC)

    uint8_t s_prealloc_blocks; // 8bit value indicating the number of blocks to preallocate for files.
    uint8_t s_prealloc_dir_blocks; // 8bit value indicating the number of blocks to preallocate for directories.


}__attribute__((packed));


/**
 * reference: 
 * - https://www.nongnu.org/ext2-doc/ext2.html#block-group-descriptor-table
 */
struct EXT2BlockGroupDescriptor
{
    /**
     * 32bit block id of the first block of the “block bitmap” for the group represented.
     * The actual block bitmap is located within its own allocated blocks starting at the block ID specified by this value.    
     */
    uint32_t bg_block_bitmap; 

    /**
     * 32bit block id of the first block of the “inode bitmap” for the group represented.
     */
    uint32_t bg_inode_bitmap;

    /**
     * 16bit value indicating the total number of free blocks for the represented group.
     */
    uint32_t bg_inode_table;

    uint16_t bg_free_blocks_count;

    /**
     * 16bit value indicating the total number of free inodes for the represented group.
     */
    uint16_t bg_free_inodes_count;

    /**
     * 16bit value indicating the number of inodes allocated to directories for the represented group.
     */
    uint16_t bg_used_dirs_count;

    /**
     * 16bit value used for padding the structure on a 32bit boundary.
     */
    uint16_t bg_pad;

    /**
     * 12 bytes of reserved space for future revisions.
     */
    uint32_t bg_reserved[3]; // 12 bytes of reserved space for future revisions. 
}__attribute__((packed));

/**
 * reference: 
 * - https://www.nongnu.org/ext2-doc/ext2.html#block-group-descriptor-table
 */
struct EXT2BlockGroupDescriptorTable
{
    struct EXT2BlockGroupDescriptor table[GROUPS_COUNT]; // can be change with fixed size array
};


/**
 * EXT2Inode
 * Inode stands for index node, it is a data structure in a Unix-style file system that describes a file-system object such as a file or a directory.
 */

struct EXT2Inode
{
    uint16_t i_mode; // 16bit value indicating the file type and the access rights.
    uint32_t i_size; // 32bit value indicating the size of the file in bytes.
    uint32_t i_blocks; // 32bit value indicating the number of blocks used by the file.

    /**
     * 15 x 32bit block numbers pointing to the blocks containing the data for this inode
     * 
     * - The first 12 blocks are direct blocks
     * - The 13th entry in this array is the block number of the first indirect block which is a block containing an array of block ID containing the data
     * Therefore, the 13th block of the file will be the first block ID contained in the indirect block. With a 1KiB block size, blocks 13 to 268 of the file data are contained in this indirect block.
     * - The 14th entry in this array is the block number of the first doubly-indirect block
     * - The 15th entry in this array is the block number of the triply-indirect block
     * 
     * maybe this video will help
     * - https://www.youtube.com/watch?v=tMVj22EWg6A
     *  
     */
    uint32_t i_block[15];

}__attribute__((packed));

struct EXT2InodeTable
{
    struct EXT2Inode table[INODES_PER_GROUP]; // can be change with fixed size array
};

/**
 * EXT2DirectoryEntry
 * Linked List Directory
 * reference: 
 * - https://www.nongnu.org/ext2-doc/ext2.html#linked-directories
 */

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
    uint16_t name_len;

    /**
     * 8bit unsigned value used to indicate file type.
     */
    uint8_t file_type;

}__attribute__((packed));

/**
 *  REGULAR function
 */

/**
 * get the name of the entry
 * @param entry the directory entry
 * @return the name of the entry
 */
char *get_entry_name(void *entry);

/**
 * get the directory entry from the buffer
 * @param ptr the buffer that contains the directory table
 * @param offset the offset of the entry 
 * @return the directory entry
 */
struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset);

/**
 * get the next directory entry from the current entry
 * @param entry the current entry
 * @return the next directory entry
 */
struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry);

/**
 * get the record length of the entry
 * @param name_len the length of the name of the entry
 * @return the record length of the entry
 */
uint16_t get_entry_record_len(uint8_t name_len);

/**
 * get the offset of the first child of the directory
 * @param ptr the buffer that contains the directory table
 * @return the offset of the first child of the directory
 */
uint32_t get_dir_first_child_offset(void *ptr);


/* =================== MAIN FUNCTION OF EXT32 FILESYSTEM ============================*/

/**
 * @brief get bgd index from inode, inode will starts at index 1
 * @param inode 1 to INODES_PER_GROUP * GROUP_COUNT
 * @return bgd index (0 to GROUP_COUNT - 1)
 */
uint32_t inode_to_bgd(uint32_t inode);

/**
 * @brief get inode local index in the corrresponding bgd
 * @param inode 1 to INODES_PER_GROUP * GROUP_COUNT
 * @return local index
 */
uint32_t inode_to_local(uint32_t inode);

/**
 * @brief create a new directory using given node
 * first item of directory table is its node location (name will be .)
 * second item of directory is its parent location (name will be ..)
 * @param node pointer of inode
 * @param inode inode that already allocated
 * @param parent_inode inode of parent directory (if root directory, the parent is itself)
 */
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode);
/**
 * @brief check whether filesystem signature is missing or not in boot sector
 *
 * @return true if memcmp(boot_sector, fs_signature) returning inequality
 */
bool is_empty_storage(void);

/**
 * @brief create a new EXT2 filesystem. Will write fs_signature into boot sector,
 * initialize super block, bgd table, block and inode bitmap, and create root directory
 */
void create_ext2(void);

/**
 * @brief Initialize file system driver state, if is_empty_storage() then create_ext2()
 * Else, read and cache super block (located at block 1) and bgd table (located at block 2) into state
 */
void initialize_filesystem_ext2(void);

/**
 * @brief check whether a directory table has children or not
 * @param inode of a directory table
 * @return true if first_child_entry->inode = 0
 */
bool is_directory_empty(uint32_t inode);

uint32_t find_entry_inode(struct EXT2DriverRequest *request, bool *checker);



/* =============================== CRUD FUNC ======================================== */

/**
 * @brief EXT2 Folder / Directory read
 * @param request buf point to struct EXT2 Directory
 * @return Error code: 0 success - 1 not a folder - 2 not found - 3 parent folder invalid - -1 unknown
 */
int8_t read_directory(struct EXT2DriverRequest *prequest);

/**
 * @brief EXT2 read, read a file from file system
 * @param request All attribute will be used except is_dir for read, buffer_size will limit reading count
 * @return Error code: 0 success - 1 not a file - 2 not enough buffer - 3 not found - 4 parent folder invalid - -1 unknown
 */
int8_t read(struct EXT2DriverRequest request);

/**
 * @brief EXT2 write, write a file or a folder to file system
 *
 * @param All attribute will be used for write except is_dir, buffer_size == 0 then create a folder / directory. It is possible that exist file with name same as a folder
 * @return Error code: 0 success - 1 file/folder already exist - 2 invalid parent folder - -1 unknown
 */
int8_t write(struct EXT2DriverRequest *request);

/**
 * @brief EXT2 delete, delete a file or empty directory in file system
 *  @param request buf and buffer_size is unused, is_dir == true means delete folder (possible file with name same as folder)
 * @return Error code: 0 success - 1 not found - 2 folder is not empty - 3 parent folder invalid -1 unknown
 */
int8_t delete(struct EXT2DriverRequest request);

/* =============================== MEMORY ==========================================*/

/**
 * @brief get a free inode from the disk, assuming it is always
 * available
 * @return new inode
 */
uint32_t allocate_node(void); 

/**
 * @brief deallocate node from the disk, will also deallocate its used blocks
 * also all of the blocks of indirect blocks if necessary
 * @param inode that needs to be deallocated
 */
void deallocate_node(uint32_t inode);

/**
 * @brief deallocate node blocks
 * @param locations node->block
 * @param blocks number of blocks
 */
void deallocate_blocks(void *loc, uint32_t blocks);

/**
 * @brief deallocate block from the disk
 * @param locations block locations
 * @param blocks number of blocks
 * @param bitmap block bitmap
 * @param depth depth of the block
 * @param last_bgd last bgd that is used
 * @param bgd_loaded whether bgd is loaded or not
 * @return new last bgd
 */
uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded);

/**
 * @brief allocate and write file blocks into inode (direct, single, double, triple)
 * 
 * This is the main entry point for file data allocation in the EXT2 filesystem.
 * It writes the content of a buffer into the blocks referenced by the inode.
 * 
 * - The first 12 blocks of i_block[] are direct data blocks.
 * - The 13th block (i_block[12]) points to a single indirect block.
 * - The 14th block (i_block[13]) points to a double indirect block.
 * - The 15th block (i_block[14]) points to a triple indirect block.
 * 
 * The function will allocate new data blocks as needed and update the inode fields:
 * - i_size : total file size in bytes
 * - i_blocks : number of 512-byte sectors used
 * 
 * @param ptr pointer to buffer containing file data
 * @param node pointer to the inode structure
 * @param prefered_bgd index of preferred block group descriptor to allocate blocks from
 * 
 * @attention this function supports up to triply-indirect blocks.
 * For real EXT2, triple-indirect addressing allows files larger than 2GB with 4KB block size.
 * In this project, due to limited disk space (4MB), this serves as a conceptual implementation.
 */
void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd);

/**
 * @brief allocate a free data block from the disk in the corresponding block group
 * 
 * This function scans the block bitmap in the given block group descriptor (BGD)
 * to find the first available (free) data block. When found, it marks the bit as used,
 * updates both the superblock and BGD metadata (free block count), and returns the 
 * absolute block number that can be used for writing file or directory data.
 * 
 * If no block is available in the current BGD, the function should continue searching
 * in the next available BGD.
 * 
 * @param bgd_index index of the block group descriptor to allocate from
 * @return uint32_t the allocated block number, or 0 if allocation failed
 */
uint32_t allocate_free_block(uint32_t bgd_index);

/**
 * @brief Recursively allocate indirect blocks (single, double, triple)
 * 
 * This function is used by allocate_node_blocks() to handle files that are larger 
 * than 12 direct blocks. It allocates data in a recursive manner:
 * - depth = 1 → single indirect block (1 level pointer)
 * - depth = 2 → double indirect block (2 levels pointer)
 * - depth = 3 → triple indirect block (3 levels pointer)
 * 
 * For each level, the function creates a new block table containing pointers to 
 * either more tables (if depth > 1) or to actual data blocks (if depth == 1). 
 * Each block table entry holds 32-bit block addresses.
 * 
 * The recursion stops when all data (up to inode->i_size) has been written.
 * 
 * @param block_ptr pointer to the current block pointer (e.g. &inode->i_block[13])
 * @param depth number of indirection levels remaining (1, 2, or 3)
 * @param src pointer to the buffer containing file data to write
 * @param bytes_written pointer to the number of bytes already written
 * @param total_size total file size to be written (in bytes)
 */
void allocate_indirect_block(uint32_t *block_ptr, uint32_t depth, uint8_t *src, uint32_t *bytes_written, uint32_t total_size);

/**
 * @brief update the node to the disk
 * @param node pointer of node
 * @param inode location of the node
 */
void sync_node(struct EXT2Inode *node, uint32_t inode);

/**
 * @brief read a inode from the disk
 * @param inode_num inode number
 * @param inode_out pointer of inode
 */
void read_inode(uint32_t inode_num, struct EXT2Inode *inode_out);

/**
 * @brief check whether a inode is a directory
 * @param inode inode to be checked
 */
bool if_dir_exist(uint32_t inode); 

/**
 * @brief check whether a inode is a file
 * @param inode inode to be checked
 * @attention will return false if inode is a directory
 */
bool if_file_exist(uint32_t inode);

/**
 * @brief copy data from a source block buffer to a request buffer
 * @param source_block_buffer pointer to the source block buffer
 * @param bytes_copied_so_far pointer to the number of bytes copied so far
 * @param total_bytes_to_read total number of bytes to read
 * @param request_buf pointer to the request buffer
 * @return true if successful, false otherwise
 */
bool copy_block_data(const uint8_t* source_block_buffer, uint32_t *bytes_copied_so_far, uint32_t total_bytes_to_read, void* request_buf);


#endif