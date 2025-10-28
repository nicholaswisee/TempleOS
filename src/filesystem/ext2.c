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

uint32_t inode_to_bgd(uint32_t inode){
    return (inode - 1) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode){
    return (inode - 1) % INODES_PER_GROUP;
}

void read_inode(uint32_t inode_num, struct EXT2Inode *inode_out){
	if (inode_num == 0 || inode_num > superblock.s_inodes_count) return;
    uint32_t bgd_index = inode_to_bgd(inode_num); 
    uint32_t local_index = inode_to_local(inode_num); 

    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table; 

    // reading the inode table from the disk
    struct BlockBuffer tempBuf; 
    memset(tempBuf.buf, 0, BLOCK_SIZE);
    read_blocks(tempBuf.buf, inode_table_block + (local_index / INODES_PER_TABLE), 1);

    struct EXT2Inode *inode_table = (struct EXT2Inode *)tempBuf.buf;

    *inode_out = inode_table[local_index % INODES_PER_TABLE];

}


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

/* ADDITIONAL EXT2.H IMPLEMENTATION */

bool is_empty_storage(void){
    struct BlockBuffer temp;
    
    memset(temp.buf, 0, BLOCK_SIZE);
    read_blocks(temp.buf, BOOT_SECTOR, 1);

    return memcmp(temp.buf, fs_signature, BLOCK_SIZE) != 0;
    //Bernilai true jika komparasi nilai fs_signature dan boot sector menghasilkan inequality.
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

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset){
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry){
    return (struct EXT2DirectoryEntry *)((char *)entry + entry->rec_len);
}

uint16_t get_entry_record_len(uint8_t name_len){
    return ((8 + name_len + 3) & ~3);
}

uint32_t get_dir_first_child_offset(void *ptr){
    struct EXT2DirectoryEntry *titik = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *titiktitik = get_next_directory_entry(titik);
    uint32_t offset = (uint32_t)((uint8_t *)titiktitik - (uint8_t *)ptr);
    offset += titiktitik->rec_len;
    return offset;
}

void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode){
    if (node->i_block[0] == 0){
        return; 
    }

    uint32_t data_block_to_write = node->i_block[0];

    struct BlockBuffer dir_data_buffer; 
    memset(dir_data_buffer.buf, 0, BLOCK_SIZE); 

    // init "." , sama aja kayak di create_ext2
    struct EXT2DirectoryEntry *dot_entry = get_directory_entry(dir_data_buffer.buf, 0);
    dot_entry->inode = inode; 
    dot_entry->name_len = 1; 
    dot_entry->file_type = EXT2_FT_DIR;
    dot_entry->rec_len = get_entry_record_len(1); 
    char *dot_name = get_entry_name(dot_entry); 
    dot_name[0] = '.'; 

    // init ".."
    struct EXT2DirectoryEntry *dotdot_entry = get_next_directory_entry(dot_entry);
    dotdot_entry->inode = parent_inode; 
    dotdot_entry->name_len = 2; 
    dotdot_entry->file_type = EXT2_FT_DIR;
    dotdot_entry->rec_len = BLOCK_SIZE - dot_entry->rec_len; 
    char *dotdot_name = get_entry_name(dotdot_entry); 
    dotdot_name[0] = '.'; 
    dotdot_name[1] = '.'; 

    write_blocks(dir_data_buffer.buf, data_block_to_write, 1);
}

uint32_t find_entry_inode(struct EXT2DriverRequest *request, bool *checker){
    if (request == NULL || request->name == NULL || checker == NULL) {
        return 0; // Invalid arguments
    }

    struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)){
        return 0; 
    }

    struct BlockBuffer block_data; 

    for (uint32_t i = 0; i < 12; i++){
        uint32_t block_num = parent_inode.i_block[i];

        if (block_num == 0){
            continue; 
        }

        read_blocks(block_data.buf, block_num, 1); 

        uint32_t current_offset = 0; 

        struct EXT2DirectoryEntry *entry = get_directory_entry(block_data.buf, current_offset);

        while (current_offset < BLOCK_SIZE){
            if (entry->inode != 0){
                if (entry->name_len == request->name_len){
                    if (memcmp(request->name, get_entry_name(entry), request->name_len) == 0){
                        *checker = (entry->file_type == EXT2_FT_REG_FILE);
                        return entry->inode; 
                    }
                }
            }
			if (entry->rec_len == 0){
				break;
			}
			current_offset += entry->rec_len;
			entry = get_next_directory_entry(entry);
        }
    }

    return 0;

}

bool is_directory_empty(uint32_t inode) {
    struct EXT2Inode dir_inode;
    read_inode(inode, &dir_inode);

    if (!(dir_inode.i_mode & EXT2_S_IFDIR)) {
        return false;
    }

	struct BlockBuffer block_data;

	for (uint32_t i = 0; i < 12; i++) {
		uint32_t block_num = dir_inode.i_block[i];
		if (block_num == 0) continue; 

		read_blocks(block_data.buf, block_num, 1);
		uint32_t offset = 0;
		while (offset < BLOCK_SIZE) {
			struct EXT2DirectoryEntry *entry = get_directory_entry(block_data.buf, offset);
			if (entry->inode != 0) {
				char name[4] = {0};
				memcpy(name, get_entry_name(entry), entry->name_len);
				name[entry->name_len] = '\0';
				if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) {
					return false;
				}
			}

			if (entry->rec_len == 0) break;
			offset += entry->rec_len;
		}

	}

	return true;
}

/*  =================== MEMORY FUNCTIONS ============== */
uint32_t allocate_node(void) {
    struct BlockBuffer bitmap_buf;
    uint32_t bg_index = 0; // hanya satu block group

    // Baca inode bitmap dari disk
    read_blocks(bitmap_buf.buf, bgdt.table[bg_index].bg_inode_bitmap, 1);

    // Cari inode kosong (bit = 0)
    for (uint32_t i = 1; i < superblock.s_inodes_count; i++) {
        uint32_t byte_index = i / 8;
        uint8_t bit_mask = 1 << (i % 8);

        if (!(bitmap_buf.buf[byte_index] & bit_mask)) {
            // Tandai inode sebagai digunakan
            bitmap_buf.buf[byte_index] |= bit_mask;
            write_blocks(bitmap_buf.buf, bgdt.table[bg_index].bg_inode_bitmap, 1);

            // Update superblock dan block group descriptor
            superblock.s_free_inodes_count--;
            bgdt.table[bg_index].bg_free_inodes_count--;

            // Sync superblock ke disk
            struct BlockBuffer sbuf;
            memset(sbuf.buf, 0, BLOCK_SIZE);
            memcpy(sbuf.buf, &superblock, sizeof(superblock));
            write_blocks(sbuf.buf, 1, 1);

            // Sync block group descriptor table ke disk
            memset(sbuf.buf, 0, BLOCK_SIZE);
            memcpy(sbuf.buf, &bgdt, sizeof(bgdt));
            write_blocks(sbuf.buf, 2, 1);

            // Kembalikan nomor inode (EXT2 numbering mulai dari 1)
            return i + 1;
        }
    }

    // Tidak ada inode kosong
    return 0;
}

void deallocate_blocks(void *loc, uint32_t blocks) {
    if (loc == NULL || blocks == 0) return;

    uint32_t *block_nums = (uint32_t *)loc;
    struct BlockBuffer bitmap_buf;

    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t block_num = block_nums[i];
        if (block_num == 0) continue;

        // Tentukan block group dari block number
        uint32_t bgd_index = block_num / BLOCKS_PER_GROUP;
        uint32_t local_block_index = block_num % BLOCKS_PER_GROUP;

        // Baca block bitmap
        read_blocks(bitmap_buf.buf, bgdt.table[bgd_index].bg_block_bitmap, 1);

        uint32_t byte_index = local_block_index / 8;
        uint8_t bit_index = local_block_index % 8;

        // Clear bit di bitmap (mark as free)
        bitmap_buf.buf[byte_index] &= ~(1 << bit_index);

        // Update counters
        superblock.s_free_blocks_count++;
        bgdt.table[bgd_index].bg_free_blocks_count++;

        // Tulis bitmap kembali ke disk
        write_blocks(bitmap_buf.buf, bgdt.table[bgd_index].bg_block_bitmap, 1);
    }

    // Update superblock dan bgdt ke disk
    struct BlockBuffer buf;
    memcpy(buf.buf, &superblock, sizeof(superblock));
    write_blocks(buf.buf, 1, 1);
    memcpy(buf.buf, &bgdt, sizeof(bgdt));
    write_blocks(buf.buf, 2, 1);
}


uint32_t deallocate_block(
    uint32_t *locations,
    uint32_t blocks,
    struct BlockBuffer *bitmap,
    uint32_t depth,
    uint32_t *last_bgd,
    bool bgd_loaded
) {
	struct BlockBuffer current_bitmap; // Buffer untuk bitmap yang sedang dioperasikan
    bool current_bitmap_loaded = false;
    uint32_t current_bgd_index = 0; // BGD index untuk current_bitmap

    // Jika pemanggil sudah memuat bitmap, salin ke buffer lokal kita
    if (bgd_loaded) {
        memcpy(current_bitmap.buf, bitmap->buf, BLOCK_SIZE);
        current_bitmap_loaded = true;
        current_bgd_index = *last_bgd;
    }

    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t block_num = locations[i];
        if (block_num == 0) continue;

        uint32_t bgd_index = block_num / BLOCKS_PER_GROUP; 

        uint32_t block_index_in_bitmap = block_num;

        // Jika BGD berubah atau bitmap belum dimuat untuk BGD ini
        if (!current_bitmap_loaded || bgd_index != current_bgd_index) {
            // Tulis bitmap lama jika ada perubahan sebelumnya
            if (current_bitmap_loaded) {
                write_blocks(current_bitmap.buf, bgdt.table[current_bgd_index].bg_block_bitmap, 1);
            }
            // Baca bitmap baru
            read_blocks(current_bitmap.buf, bgdt.table[bgd_index].bg_block_bitmap, 1);
            current_bgd_index = bgd_index;
            current_bitmap_loaded = true;
        }

        uint32_t byte_index = block_index_in_bitmap / 8;
        uint8_t bit_index = block_index_in_bitmap % 8;
        bool bit_was_set = (current_bitmap.buf[byte_index] & (1 << bit_index));

        if (depth == 0) {
            if (bit_was_set) { 
                current_bitmap.buf[byte_index] &= ~(1 << bit_index); 
                superblock.s_free_blocks_count++;
                bgdt.table[bgd_index].bg_free_blocks_count++;
            }
        } else {
            struct BlockBuffer indirect_buf;
            read_blocks(indirect_buf.buf, block_num, 1);
            uint32_t *child_blocks = (uint32_t *)indirect_buf.buf;

            current_bgd_index = deallocate_block(child_blocks, BLOCK_SIZE / sizeof(uint32_t),
                                     &current_bitmap, depth - 1, &current_bgd_index, current_bitmap_loaded);
            current_bitmap_loaded = true; 
            read_blocks(current_bitmap.buf, bgdt.table[current_bgd_index].bg_block_bitmap, 1);

            byte_index = block_index_in_bitmap / 8;
            bit_index = block_index_in_bitmap % 8;
            bit_was_set = (current_bitmap.buf[byte_index] & (1 << bit_index)); 
            if (bit_was_set) {
                current_bitmap.buf[byte_index] &= ~(1 << bit_index); 
                superblock.s_free_blocks_count++;
                bgdt.table[bgd_index].bg_free_blocks_count++;
            }
        }
    } // Akhir loop for

    if (current_bitmap_loaded) {
        write_blocks(current_bitmap.buf, bgdt.table[current_bgd_index].bg_block_bitmap, 1);
        memcpy(bitmap->buf, current_bitmap.buf, BLOCK_SIZE);
        *last_bgd = current_bgd_index; 
    }

    return *last_bgd; // Kembalikan BGD terakhir yang diproses
}

void deallocate_node(uint32_t inode) {
    if (inode <= 1) return; // Jangan hapus root atau inode 0/1

    struct EXT2Inode node;
    read_inode(inode, &node);

    // Dealokasikan data block
    struct BlockBuffer bitmap_temp_buffer; // Buffer sementara tak terpakai, hanya untuk memenuhi parameter
    uint32_t last_bgd = 0; // BGD terakhir yg bitmapnya di-load/ditulis
    bool bgd_loaded = false; // Status apakah bitmap sudah pernah di-load

    uint32_t blocks_to_check[EXT2_N_BLOCKS];
    memcpy(blocks_to_check, node.i_block, sizeof(blocks_to_check)); 

    // Dealokasi Direct blocks
    last_bgd = deallocate_block(blocks_to_check, EXT2_NDIR_BLOCKS, &bitmap_temp_buffer, 0, &last_bgd, bgd_loaded);
    bgd_loaded = true; // Setelah panggilan pertama, bitmap pasti sudah pernah dimuat

    // Dealokasi Single indirect
    if (blocks_to_check[EXT2_IND_BLOCK] != 0){
        last_bgd = deallocate_block(&blocks_to_check[EXT2_IND_BLOCK], 1, &bitmap_temp_buffer, 1, &last_bgd, bgd_loaded);
    }

    // Dealokasi Double indirect
    if (blocks_to_check[EXT2_DIND_BLOCK] != 0) {
        last_bgd = deallocate_block(&blocks_to_check[EXT2_DIND_BLOCK], 1, &bitmap_temp_buffer, 2, &last_bgd, bgd_loaded);
    }

    // Dealokasi Triple indirect
    if (blocks_to_check[EXT2_TIND_BLOCK] != 0) {
        last_bgd = deallocate_block(&blocks_to_check[EXT2_TIND_BLOCK], 1, &bitmap_temp_buffer, 3, &last_bgd, bgd_loaded);
    }

    // --- Update Inode Bitmap ---
    uint32_t bg_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);

    struct BlockBuffer inode_bitmap_buf;
    read_blocks(inode_bitmap_buf.buf, bgdt.table[bg_index].bg_inode_bitmap, 1);

    uint32_t inode_index_in_bitmap = local_index; 
    uint32_t byte_index = inode_index_in_bitmap / 8;
    uint8_t bit_index = inode_index_in_bitmap % 8;

    if (inode_bitmap_buf.buf[byte_index] & (1 << bit_index)) { // Hanya jika bit memang 1
        inode_bitmap_buf.buf[byte_index] &= ~(1 << bit_index); // Bersihkan bit inode
        write_blocks(inode_bitmap_buf.buf, bgdt.table[bg_index].bg_inode_bitmap, 1); // Tulis inode bitmap

        superblock.s_free_inodes_count++;
        bgdt.table[bg_index].bg_free_inodes_count--;
        // Jika inode adalah direktori, kurangi juga bg_used_dirs_count
        if (node.i_mode & EXT2_S_IFDIR) {
             if (bgdt.table[bg_index].bg_used_dirs_count > 0) { // Hindari underflow
                 bgdt.table[bg_index].bg_used_dirs_count--;
             }
        }
    }

    struct BlockBuffer temp;
    // Tulis Superblock
    memcpy(temp.buf, &superblock, sizeof(superblock));
    write_blocks(temp.buf, 1, 1);
    // Tulis BGDT
    memcpy(temp.buf, &bgdt, sizeof(bgdt));
    write_blocks(temp.buf, 2, 1);

    memset(&node, 0, sizeof(struct EXT2Inode));
    sync_node(&node, inode);
}


void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd) {
    if (ptr == NULL || node == NULL) return;

    uint32_t total_size = node->i_size;
    uint8_t *src = (uint8_t *)ptr;
    uint32_t bytes_written = 0;

    // Direct blocks
    for (uint32_t i = 0; i < 12 && bytes_written < total_size; i++) {
        uint32_t block_num = allocate_free_block(prefered_bgd);
        node->i_block[i] = block_num;

        struct BlockBuffer buf;
        memset(buf.buf, 0, BLOCK_SIZE);
        uint32_t bytes_left = total_size - bytes_written;
        uint32_t bytes_to_copy = bytes_left > BLOCK_SIZE ? BLOCK_SIZE : bytes_left;

        memcpy(buf.buf, src + bytes_written, bytes_to_copy);
        write_blocks(buf.buf, block_num, 1);

        bytes_written += bytes_to_copy;
    }

    // Single indirect
	uint32_t blk12 = node->i_block[12];
	allocate_indirect_block(&blk12, 1, src, &bytes_written, total_size);
	node->i_block[12] = blk12;

    // Double indirect
	uint32_t blk13 = node->i_block[13];
	allocate_indirect_block(&blk13, 2, src, &bytes_written, total_size);
	node->i_block[13] = blk13;
	
    // Triple indirect
	uint32_t blk14 = node->i_block[14];
	allocate_indirect_block(&blk14, 3, src, &bytes_written, total_size);
	node->i_block[14] = blk14;

	node->i_blocks = (bytes_written + 511) / 512; // jumlah sektor (512B)
}

uint32_t allocate_free_block(uint32_t bgd_index) {
    struct BlockBuffer bitmap_buf;
    read_blocks(bitmap_buf.buf, bgdt.table[bgd_index].bg_block_bitmap, 1);

    for (uint32_t j = 0; j < BLOCKS_PER_GROUP; j++) {
        uint32_t byte_index = j / 8;
        uint8_t bit_mask = 1 << (j % 8);

        if (!(bitmap_buf.buf[byte_index] & bit_mask)) {
            // Mark as used
            bitmap_buf.buf[byte_index] |= bit_mask;
            write_blocks(bitmap_buf.buf, bgdt.table[bgd_index].bg_block_bitmap, 1);

            // Update superblock & BGDT
            superblock.s_free_blocks_count--;
            bgdt.table[bgd_index].bg_free_blocks_count--;

            struct BlockBuffer temp;
            memcpy(temp.buf, &superblock, sizeof(superblock));
            write_blocks(temp.buf, 1, 1);
            memcpy(temp.buf, &bgdt, sizeof(bgdt));
            write_blocks(temp.buf, 2, 1);

            // Hitung nomor block sebenarnya
            return bgdt.table[bgd_index].bg_inode_table + INODES_TABLE_BLOCK_COUNT + j;
        }
    }
	
    return 0; // Tidak ada block kosong
}

void allocate_indirect_block(uint32_t *block_ptr, uint32_t depth, uint8_t *src, uint32_t *bytes_written, uint32_t total_size) {
	if (*block_ptr == 0)
		*block_ptr = allocate_free_block(0);

	struct BlockBuffer table_buf;
	read_blocks(table_buf.buf, *block_ptr, 1);
	uint32_t *table = (uint32_t *)table_buf.buf;

	uint32_t entries_per_block = BLOCK_SIZE / sizeof(uint32_t);
	for (uint32_t i = 0; i < entries_per_block && *bytes_written < total_size; i++) {
		if (depth == 1) {
			uint32_t new_block = allocate_free_block(0);
			table[i] = new_block;
			struct BlockBuffer data_buf;
			memset(data_buf.buf, 0, BLOCK_SIZE);
			memcpy(data_buf.buf, src + *bytes_written, BLOCK_SIZE);
			write_blocks(data_buf.buf, new_block, 1);
			*bytes_written += BLOCK_SIZE;
		} else {
			allocate_indirect_block(&table[i], depth - 1, src, bytes_written, total_size);
		}
	}
	write_blocks(table_buf.buf, *block_ptr, 1);
}

void sync_node(struct EXT2Inode *node, uint32_t inode) {
    if (node == NULL || inode == 0) return;

    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;

    struct BlockBuffer tempBuf;
    read_blocks(tempBuf.buf, inode_table_block + (local_index / INODES_PER_TABLE), 1);

    struct EXT2Inode *inode_table = (struct EXT2Inode *)tempBuf.buf;
    inode_table[local_index % INODES_PER_TABLE] = *node;

    write_blocks(tempBuf.buf, inode_table_block + (local_index / INODES_PER_TABLE), 1);
}

/*  =================== CRUD FUCTIONS ============== */
int8_t read_directory(struct EXT2DriverRequest *prequest){
    if (!prequest || !prequest->buf) {
        return -1; 
    }

    // Validate parent inode exists and is a directory
    struct EXT2Inode parent_inode; 
    read_inode(prequest->parent_inode, &parent_inode);

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 3; // Parent folder invalid (not a directory)
    }

    // Find the target directory entry
    bool is_file;
    uint32_t target_inode = find_entry_inode(prequest, &is_file);

    if (target_inode == 0) {
        return 2; // Not found
    }

    if (is_file) {
        return 1; // Not a folder
    }

    // Read the target directory inode
    struct EXT2Inode dir_inode;
    read_inode(target_inode, &dir_inode);

    if (!(dir_inode.i_mode & EXT2_S_IFDIR)) {
        return 1; // Not a folder
    }

    // Initialize the buffer to store directory entries
    uint8_t* buffer = (uint8_t*)prequest->buf;
    uint32_t buffer_offset = 0;
    uint32_t buffer_size = prequest->buffer_size;

    uint8_t block[BLOCK_SIZE];
    uint32_t entries_found = 0;

    // Read directory data blocks
    for (uint32_t i = 0; i < 12 && dir_inode.i_block[i] != 0; i++) {
        read_blocks(block, dir_inode.i_block[i], 1);
        uint32_t offset = 0;

        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
            
            if (entry->rec_len == 0) {
                break; // Invalid entry
            }

            if (entry->inode == 0) {
                offset += entry->rec_len;
                continue;
            }

            if (buffer_offset + entry->rec_len > buffer_size) {
                return -1; // Buffer too small
            }

            // Copy the entire directory entry including padding
            memcpy(buffer + buffer_offset, entry, entry->rec_len);
            
            buffer_offset += entry->rec_len;
            entries_found++;
            offset += entry->rec_len;
        }
    }

    return 0;
}


bool copy_block_data(const uint8_t* source_block_buffer, uint32_t *bytes_copied_so_far, uint32_t total_bytes_to_read, void* request_buf)
{
    if (*bytes_copied_so_far >= total_bytes_to_read){
        return true; 
    }

    uint32_t bytes_remaining = total_bytes_to_read - *bytes_copied_so_far;
    uint32_t bytes_to_copy_this_iter = BLOCK_SIZE;

    if (bytes_to_copy_this_iter > bytes_remaining){
        bytes_to_copy_this_iter = bytes_remaining;
    }

    // Salin ke buffer request pada offset yang benar
    memcpy((char*)request_buf + *bytes_copied_so_far, source_block_buffer, bytes_to_copy_this_iter);
    *bytes_copied_so_far += bytes_to_copy_this_iter;

    return (*bytes_copied_so_far >= total_bytes_to_read);
}

int8_t read(struct EXT2DriverRequest request){
    if (request.name == NULL || request.name_len == 0 || request.parent_inode == 0) {
        return -1; // Invalid request parameters
    }

    struct EXT2Inode parent_inode;
    read_inode(request.parent_inode, &parent_inode);
    
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 4; // Parent folder invalid
    }

    struct EXT2DriverRequest find_request_params; 
    find_request_params.parent_inode = request.parent_inode;
    find_request_params.name = request.name;
    find_request_params.name_len = request.name_len;
    find_request_params.is_directory = false;
    find_request_params.buf = NULL;
    find_request_params.buffer_size = 0;

    bool checker; // check wheter type is correct or unknown 

    uint32_t inode_num = find_entry_inode(&find_request_params, &checker);

    if (inode_num == 0){
        return 3; //using negs biar bisa !() 
    }
    if (!checker){
        return 1;
    }

    struct EXT2Inode file_inode_data; 
    read_inode(inode_num, &file_inode_data);

    if (file_inode_data.i_mode & EXT2_S_IFDIR){
        return -3; 
    }

    uint32_t bytes_copied_so_far = 0;

    uint32_t total_bytes_to_read_from_file = file_inode_data.i_size; 

    if (request.buffer_size < total_bytes_to_read_from_file){
        total_bytes_to_read_from_file = request.buffer_size; 
    }

    if(total_bytes_to_read_from_file == 0){
        return 0; 
    }

    struct BlockBuffer data_block_buffer; 
    struct BlockBuffer indirect_block_buffer_1; 
    struct BlockBuffer indirect_block_buffer_2; 

    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    // 1. Direct Blocks 
    for (uint32_t i = 0; i < EXT2_NDIR_BLOCKS; i++){
        if (file_inode_data.i_block[i] == 0) continue; 
        if (bytes_copied_so_far >= total_bytes_to_read_from_file) break; 

        read_blocks(data_block_buffer.buf, file_inode_data.i_block[i], 1);

        if(copy_block_data(data_block_buffer.buf, &bytes_copied_so_far, total_bytes_to_read_from_file, request.buf)) return 0;    
    }
    // 2. Single Indirect Block
    if (bytes_copied_so_far < total_bytes_to_read_from_file && file_inode_data.i_block[EXT2_IND_BLOCK] != 0){
        read_blocks(indirect_block_buffer_1.buf, file_inode_data.i_block[EXT2_IND_BLOCK], 1);
        uint32_t *lvl1_pointer = (uint32_t*)indirect_block_buffer_1.buf;

        for (uint32_t i = 0; i < pointers_per_block; i++){
            if (lvl1_pointer[i] == 0) continue;
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

            read_blocks(data_block_buffer.buf, lvl1_pointer[i], 1);
            if (copy_block_data(data_block_buffer.buf, &bytes_copied_so_far, total_bytes_to_read_from_file, request.buf)) return 0;        
        }
    }
    // 3. Double Indirect Block 
    if (bytes_copied_so_far < total_bytes_to_read_from_file && file_inode_data.i_block[EXT2_DIND_BLOCK] != 0){
        read_blocks(indirect_block_buffer_2.buf, file_inode_data.i_block[EXT2_DIND_BLOCK], 1);
        uint32_t *lvl2_pointer = (uint32_t*)indirect_block_buffer_2.buf;

        for (uint32_t i = 0; i < pointers_per_block; i++){
            if (lvl2_pointer[i] == 0) continue;
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

            read_blocks(indirect_block_buffer_1.buf, lvl2_pointer[i], 1);
            uint32_t *lvl1_pointer = (uint32_t*)indirect_block_buffer_1.buf;

            for (uint32_t j = 0; j < pointers_per_block; j++){
                if (lvl1_pointer[j] == 0) continue;
                if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

                read_blocks(data_block_buffer.buf, lvl1_pointer[j], 1);
                if (copy_block_data(data_block_buffer.buf, &bytes_copied_so_far, total_bytes_to_read_from_file, request.buf)) return 0;            
            }

            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

        }

    }
    return 0;
}

int8_t write(struct EXT2DriverRequest *request) {
	if (request == NULL || request->name == NULL || request->parent_inode == 0) {
		return -1;
	}

	// Baca parent inode
	struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 2; // parent bukan directory
    }

	// cek apakah nama sudah ada di parent
	bool is_file;
    uint32_t existing_inode = find_entry_inode(request, &is_file);
    if (existing_inode != 0) {
        return 1; // entry dengan nama sama sudah ada
    }

	// Alokasikan inode baru
	uint32_t new_inode_num = allocate_node();
    if (new_inode_num == 0) {
        return -1; // tidak ada inode kosong
    }

    struct EXT2Inode new_inode;
    memset(&new_inode, 0, sizeof(new_inode));

	// Inisialisasi inode baru
	if (request->buffer_size == 0 || request->is_directory) {
        // Folder
        new_inode.i_mode = EXT2_S_IFDIR;
        new_inode.i_size = BLOCK_SIZE;
        new_inode.i_blocks = 2; // 1 block = 2 sektor
        uint32_t block = allocate_free_block(0);
        new_inode.i_block[0] = block;
        init_directory_table(&new_inode, new_inode_num, request->parent_inode);
    } else {
        // File
        new_inode.i_mode = EXT2_S_IFREG;
        new_inode.i_size = request->buffer_size;
        allocate_node_blocks(request->buf, &new_inode, 0);
    }

	sync_node(&new_inode, new_inode_num);

	// tambahin direntry ke parent
	struct BlockBuffer dir_buf;
    bool entry_added = false;

	for (uint32_t i = 0; i < 12 && !entry_added; i++) {
        if (parent_inode.i_block[i] == 0) {
            // Parent belum punya data block untuk direktori → buat baru
            parent_inode.i_block[i] = allocate_free_block(0);
            memset(dir_buf.buf, 0, BLOCK_SIZE);
            write_blocks(dir_buf.buf, parent_inode.i_block[i], 1);

            parent_inode.i_size += BLOCK_SIZE;
            parent_inode.i_blocks += 2; // 1 block = 2 sectors
        }

        read_blocks(dir_buf.buf, parent_inode.i_block[i], 1);

        uint32_t offset = 0;
        struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buf.buf, 0);

        while (offset < BLOCK_SIZE) {
            entry = get_directory_entry(dir_buf.buf, offset);

            if (entry->inode == 0) {
                // slot kosong, bisa dipakai langsung
                entry->inode = new_inode_num;
                entry->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                entry->name_len = request->name_len;
                entry->rec_len = get_entry_record_len(request->name_len);
                memcpy(get_entry_name(entry), request->name, request->name_len);
                entry_added = true;
                break;
            }

            uint32_t used_len = get_entry_record_len(entry->name_len);
            if (entry->rec_len - used_len >= get_entry_record_len(request->name_len)) {
                // masih ada ruang di belakang entry ini
                struct EXT2DirectoryEntry *new_entry = (struct EXT2DirectoryEntry *)((uint8_t *)entry + used_len);
                new_entry->inode = new_inode_num;
                new_entry->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                new_entry->name_len = request->name_len;
                new_entry->rec_len = entry->rec_len - used_len;
                entry->rec_len = used_len;
                memcpy(get_entry_name(new_entry), request->name, request->name_len);
                entry_added = true;
                break;
            }

            if (entry->rec_len == 0) break;
            offset += entry->rec_len;
        }

        if (entry_added) {
            write_blocks(dir_buf.buf, parent_inode.i_block[i], 1);
            break;
        }
    }
    
	if (!entry_added) {
        return -1; // direktori penuh (tidak ada ruang untuk entry baru)
    }

    // Update metadata parent inode di disk
    sync_node(&parent_inode, request->parent_inode);

    return 0;

}

int8_t delete(struct EXT2DriverRequest request) {
    // 1. Validasi parameter dasar
    if (request.name == NULL || request.name_len == 0 || request.parent_inode == 0) {
        return -1; // invalid request
    }

    // 2. Pastikan parent inode valid dan bertipe directory
    struct EXT2Inode parent_inode;
    read_inode(request.parent_inode, &parent_inode);
    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 3; // parent bukan directory
    }

    // 3. Temukan inode dari entry yang ingin dihapus
    bool is_file;
    uint32_t target_inode_num = find_entry_inode(&request, &is_file);
    if (target_inode_num == 0) {
        return 1; // tidak ditemukan
    }

    struct EXT2Inode target_inode;
    read_inode(target_inode_num, &target_inode);

    // 4. Kalau dia folder, pastikan kosong
    if (target_inode.i_mode & EXT2_S_IFDIR) {
        if (!is_directory_empty(target_inode_num)) {
            return 2; // folder tidak kosong
        }
    }

    // 5. Dealokasi semua blok (direct, single, double, triple indirect)
    deallocate_node(target_inode_num);

    // 6. Hapus entry dari parent directory
    struct BlockBuffer block_data;
    for (uint32_t i = 0; i < 12; i++) {
        uint32_t block_num = parent_inode.i_block[i];
        if (block_num == 0) continue;

        read_blocks(block_data.buf, block_num, 1);
        uint32_t offset = 0;

        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)block_data.buf;
        struct EXT2DirectoryEntry *prev = NULL;

        while (offset < BLOCK_SIZE) {
            if (entry->inode != 0 &&
                entry->name_len == request.name_len &&
                memcmp(get_entry_name(entry), request.name, request.name_len) == 0) {

                if (prev) {
                    // extend prev entry supaya menutupi yang dihapus
                    prev->rec_len += entry->rec_len;
                } else {
                    // kalau dia entry pertama, kosongkan saja inode-nya
                    entry->inode = 0;
                }

                write_blocks(block_data.buf, block_num, 1);
                goto cleanup;
            }

            if (entry->rec_len == 0) break;
            offset += entry->rec_len;
            prev = entry;
            entry = get_next_directory_entry(entry);
        }
    }

cleanup:
    // 7. Update metadata superblock dan bgdt di disk
    struct BlockBuffer buf;
    memcpy(buf.buf, &superblock, sizeof(superblock));
    write_blocks(buf.buf, 1, 1);
    memcpy(buf.buf, &bgdt, sizeof(bgdt));
    write_blocks(buf.buf, 2, 1);

    return 0; // sukses
}

/*=========================  =======================*/




