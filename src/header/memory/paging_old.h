#ifndef _PAGING_H
#define _PAGING_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Note: MB often referring to MiB in context of memory management
#define SYSTEM_MEMORY_MB     128

#define PAGE_ENTRY_COUNT     1024
// Page Frame (PF) Size: (1 << 22) B = 4*1024*1024 B = 4 MiB
#define PAGE_FRAME_SIZE      (1 << (2 + 10 + 10))
// Maximum usable page frame. Default count: 128 / 4 = 32 page frame
#define PAGE_FRAME_MAX_COUNT ((SYSTEM_MEMORY_MB << 20) / PAGE_FRAME_SIZE)

#define PAGING_DIRECTORY_TABLE_MAX_COUNT 32 
// Operating system page directory, using page size PAGE_FRAME_SIZE (4 MiB)
extern struct PageDirectory _paging_kernel_page_directory;




/**
 * Page Directory Entry Flag (lowest 8 bits).
 * Bit layout follows Intel SDM Vol. 3A “PDE: 4MB page”.
 * 
 * @param present_bit          Present bit (P), 1 if the entry maps a page
 * @param write_bit            Read/Write bit (RW), 1 to allow writes
 * @param user_bit             User/Supervisor bit (US), 1 to allow user-mode access
 * @param write_through_bit    Page Write-Through (PWT), 1 to enable write-through
 * @param cache_disable_bit    Page Cache-Disable (PCD), 1 to disable caching
 * @param accessed_bit         Accessed bit (A), set by CPU on access
 * @param dirty_bit            Dirty bit (D), valid for 4 MiB pages
 * @param use_pagesize_4_mb    Page Size (PS), 1 indicates a 4 MiB page
 */
struct PageDirectoryEntryFlag {
    uint8_t present_bit        : 1; // P
    uint8_t write_bit          : 1; // RW
    uint8_t user_bit           : 1; // US
    uint8_t write_through_bit  : 1; // PWT
    uint8_t cache_disable_bit  : 1; // PCD
    uint8_t accessed_bit       : 1; // A
    uint8_t dirty_bit          : 1; // D
    uint8_t use_pagesize_4_mb  : 1; // PS = 1 (4 MiB page)
} __attribute__((packed));

/**
 * Page Directory Entry for 4 MiB page size.
 * Layout matches Intel SDM Vol. 3A “PDE: 4MB page”.
 *
 * Notes (kit compatibility):
 * - “Bits 39:32 of address” (higher_address) is 8 bits
 * - “Bits 31:22 of address” (lower_address) is 10 bits (4 MiB aligned base)
 * - In 32-bit non-PAE mode, higher_address must be 0
 *
 * @param flag                 8-bit flag field (see PageDirectoryEntryFlag)
 * @param global_page          Global bit (G), 1 to mark translation as global
 * @param available            Software-available bits (bits 9..11)
 * @param page_attribute_table Page Attribute Table (PAT) bit for 4 MiB pages
 * @param reserved_1           Reserved bits (bits 13..21), must be 0 in 32-bit non-PAE
 * @param lower_address        Bits 31..22 of the physical base (10 bits), 4 MiB aligned
 * @param higher_address       Bits 39..32 of the physical base (8 bits), 0 in non-PAE
 */
struct PageDirectoryEntry {
    struct PageDirectoryEntryFlag flag;  // bits 0..7

    // use uint16_t to keep stable packing/ordering on 32-bit targets
    uint16_t global_page         : 1;  // bit 8
    uint16_t available           : 3;  // bits 9..11 (software use)
    uint16_t page_attribute_table: 1;  // bit 12 (PAT for 4 MiB)
    uint16_t reserved_1          : 9;  // bits 13..21 (must be 0)
    uint16_t lower_address       : 10; // bits 31..22 of physical base (4 MiB aligned)

    uint8_t  higher_address;           // bits 39..32 (0 in 32-bit non-PAE)
} __attribute__((packed));

/**
 * Page Directory, contain array of PageDirectoryEntry.
 * Note: This data structure is volatile (can be modified from outside this code, check "C volatile keyword"). 
 * MMU operation, TLB hit & miss also affecting this data structure (dirty, accessed bit, etc).
 * 
 * Warning: Address must be aligned in 4 KB (listed on Intel Manual), use __attribute__((aligned(0x1000))), 
 *   unaligned definition of PageDirectory will cause triple fault
 * 
 * @param table Fixed-width array of PageDirectoryEntry with size PAGE_ENTRY_COUNT
 */
struct PageDirectory {
    struct PageDirectoryEntry table[PAGE_ENTRY_COUNT];
} __attribute__((packed, aligned(0x1000)));

/**
 * Containing page manager states.
 * 
 * @param page_frame_map       Bitmap of frame usage; true if the frame is allocated
 * @param free_page_frame_count Number of free 4 MiB frames available
 */
struct PageManagerState {
    bool     page_frame_map[PAGE_FRAME_MAX_COUNT];
    uint32_t free_page_frame_count;
    // Add more fields if needed (e.g., next-fit pointer)
} __attribute__((packed));





/**
 * Edit page directory with respective parameter
 * 
 * @param page_dir      Page directory to update
 * @param physical_addr Physical address to map
 * @param virtual_addr  Virtual address to map
 * @param flag          Page entry flags
 */
void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr, 
    void *virtual_addr, 
    struct PageDirectoryEntryFlag flag
);

/**
 * Invalidate page that contain virtual address in parameter
 * 
 * @param virtual_addr Virtual address to flush
 */
void flush_single_tlb(void *virtual_addr);


void paging_init_kernel_directory(void);



/* --- Memory Management --- */
/**
 * Check whether a certain amount of physical memory is available
 * 
 * @param amount Requested amount of physical memory in bytes
 * @return       Return true when there's enough free memory available
 */
bool paging_allocate_check(uint32_t amount);

/**
 * Allocate single user page frame in page directory
 * 
 * @param page_dir     Page directory to update
 * @param virtual_addr Virtual address to be allocated
 * @return             Physical address of allocated frame
 */
bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);

/**
 * Deallocate single user page frame in page directory
 * 
 * @param page_dir      Page directory to update
 * @param virtual_addr  Virtual address to be allocated
 * @return              Will return true if success, false otherwise
 */
bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);

struct PageDirectory* paging_create_new_page_directory(void);

bool paging_free_page_directory(struct PageDirectory* page_dir);

struct PageDirectory* paging_get_current_page_directory_addr(void);

void paging_use_page_directory(struct PageDirectory *page_dir_virtual_addr);

#endif