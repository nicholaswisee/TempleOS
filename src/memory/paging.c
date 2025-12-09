#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/memory/paging.h"

// Kernel virtual address base (higher half kernel at 0xC0000000)
#define KERNEL_VIRTUAL_ADDRESS_BASE 0xC0000000

// // Forward declaration for memset if not available
// void memset(void *s, int c, size_t n);

__attribute__((aligned(0x1000))) struct PageDirectory _paging_kernel_page_directory = {
    .table = {
        [0] = {
            .present_bit       = 1,
            .write_bit         = 1,
            .user_supervisor_bit = 1,
            .use_pagesize_4_mb = 1,
            .lower_address     = 0,
        },
        [0x300] = {
            .present_bit       = 1,
            .write_bit         = 1,
            .use_pagesize_4_mb = 1,
            .lower_address     = 0,
        },
    }
};

static struct PageManagerState page_manager_state = {
    .page_frame_map = {
        [0]                            = true,
        [1 ... PAGE_FRAME_MAX_COUNT-1] = false
    },
    .free_page_frame_count = PAGE_FRAME_MAX_COUNT - 1,
    .physical_addr_pointer = (uint8_t *) 0,
};

void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr,
    void *virtual_addr,
    struct PageDirectoryEntryFlag flag
) {
    uint32_t page_index = ((uint32_t) virtual_addr >> 22) & 0x3FF;
    
    // Set flags from the flag struct
    page_dir->table[page_index].present_bit         = flag.present_bit;
    page_dir->table[page_index].write_bit           = flag.write_bit;
    page_dir->table[page_index].user_supervisor_bit = flag.user_supervisor_bit;
    page_dir->table[page_index].write_through_bit   = flag.write_through_bit;
    page_dir->table[page_index].cache_disable_bit   = flag.cache_disable_bit;
    page_dir->table[page_index].accessed_bit        = flag.accessed_bit;
    page_dir->table[page_index].dirty_bit           = flag.dirty_bit;
    page_dir->table[page_index].use_pagesize_4_mb   = flag.use_pagesize_4_mb;
    
    // Set physical address (bits 31:22 for 4MB page)
    page_dir->table[page_index].lower_address = ((uint32_t) physical_addr >> 22);
    
    // For 32-bit paging with 4MB pages, higher_address is typically 0
    page_dir->table[page_index].higher_address = 0;
    page_dir->table[page_index].reserved = 0;
    
    flush_single_tlb(virtual_addr);
}

void flush_single_tlb(void *virtual_addr) {
    asm volatile("invlpg (%0)" : /* <Empty> */ : "b"(virtual_addr): "memory");
}


/* --- Memory Management --- */

bool paging_allocate_check(uint32_t amount) {
    // Calculate frames needed (4 MiB per frame)
    uint32_t frames_needed = (amount + PAGE_FRAME_SIZE - 1) / PAGE_FRAME_SIZE;
    return page_manager_state.free_page_frame_count >= frames_needed;
}

bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    // Find free physical frame
    uint32_t free_frame = PAGE_FRAME_MAX_COUNT; // Invalid sentinel value
    
    for (uint32_t i = 0; i < PAGE_FRAME_MAX_COUNT; i++) {
        if (!page_manager_state.page_frame_map[i]) {
            free_frame = i;
            page_manager_state.page_frame_map[i] = true;
            page_manager_state.free_page_frame_count--;
            break;
        }
    }

    // No free frame found
    if (free_frame == PAGE_FRAME_MAX_COUNT) {
        return false;
    }

    // Set up user page flags
    struct PageDirectoryEntryFlag flag = {
        .present_bit         = 1,
        .write_bit           = 1,
        .user_supervisor_bit = 1,
        .use_pagesize_4_mb   = 1,
        .write_through_bit   = 0,
        .cache_disable_bit   = 0,
        .accessed_bit        = 0,
        .dirty_bit           = 0,
    };

    // Map the physical frame to virtual address
    void *physical_addr = (void *)(free_frame * PAGE_FRAME_SIZE);
    update_page_directory_entry(page_dir, physical_addr, virtual_addr, flag);

    return true;
}

bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    uint32_t page_dir_index = ((uint32_t) virtual_addr >> 22) & 0x3FF;
    struct PageDirectoryEntry *entry = &page_dir->table[page_dir_index];

    // Check if entry is present
    if (entry->present_bit == 0) {
        return false;
    }

    // Get physical frame index from lower_address
    uint32_t frame_index = entry->lower_address;

    // Validate frame index (frame 0 is reserved for kernel)
    if (frame_index == 0 || frame_index >= PAGE_FRAME_MAX_COUNT) {
        return false;
    }

    // Mark frame as free
    page_manager_state.page_frame_map[frame_index] = false;
    page_manager_state.free_page_frame_count++;

    // Clear the page directory entry
    entry->present_bit = 0;
    entry->lower_address = 0;
    entry->write_bit = 0;
    entry->user_supervisor_bit = 0;
    entry->use_pagesize_4_mb = 0;

    flush_single_tlb(virtual_addr);

    return true;
}


/* --- Process-related Memory Management --- */
#define PAGING_DIRECTORY_TABLE_MAX_COUNT 32

__attribute__((aligned(0x1000))) static struct PageDirectory page_directory_list[PAGING_DIRECTORY_TABLE_MAX_COUNT] = {0};

static struct {
    bool page_directory_used[PAGING_DIRECTORY_TABLE_MAX_COUNT];
} page_directory_manager = {
    .page_directory_used = {false},
};

struct PageDirectory* paging_create_new_page_directory(void) {
    // Find unused page directory
    int i;
    for (i = 0; i < PAGING_DIRECTORY_TABLE_MAX_COUNT; i++) {
        if (!page_directory_manager.page_directory_used[i]) {
            page_directory_manager.page_directory_used[i] = true;
            break;
        }
    }
    
    // No free page directory available
    if (i == PAGING_DIRECTORY_TABLE_MAX_COUNT) {
        return NULL;
    }

    // Clear the page directory
    for (int j = 0; j < PAGE_ENTRY_COUNT; j++) {
        page_directory_list[i].table[j] = (struct PageDirectoryEntry){0};
    }

    // Set up kernel higher half mapping (0xC0000000 = index 0x300)
    // page_directory_list[i].table[0x300] = (struct PageDirectoryEntry) {
    //     .present_bit       = 1,
    //     .write_bit         = 1,
    //     .use_pagesize_4_mb = 1,
    //     .lower_address     = 0,
    // };
    struct PageDirectory *current_pd = paging_get_current_page_directory_addr();
    for (int j = 0x300; j < 1024; j++) {
        page_directory_list[i].table[j] = current_pd->table[j];
    }

    return &page_directory_list[i];
}

bool paging_free_page_directory(struct PageDirectory *page_dir) {
    for (int i = 0; i < PAGING_DIRECTORY_TABLE_MAX_COUNT; i++) {
        if (&page_directory_list[i] == page_dir) {
            // Free all user page frames (skip kernel entries like 0x300)
            for (int j = 0; j < PAGE_ENTRY_COUNT; j++) {
                struct PageDirectoryEntry *entry = &page_directory_list[i].table[j];
                // Skip kernel higher-half entry and non-present entries
                if (j != 0x300 && entry->present_bit) {
                    paging_free_user_page_frame(&page_directory_list[i], (void *)((uint32_t)j * PAGE_FRAME_SIZE));
                }
            }
            
            // Clear entire page directory
            for (int j = 0; j < PAGE_ENTRY_COUNT; j++) {
                page_directory_list[i].table[j] = (struct PageDirectoryEntry){0};
            }
            
            page_directory_manager.page_directory_used[i] = false;
            return true;
        }
    }
    return false;
}

struct PageDirectory* paging_get_current_page_directory_addr(void) {
    uint32_t current_page_directory_phys_addr;
    __asm__ volatile("mov %%cr3, %0" : "=r"(current_page_directory_phys_addr): /* <Empty> */);
    
    // Convert physical address to virtual address (add kernel base)
    uint32_t virtual_addr_page_dir = current_page_directory_phys_addr + KERNEL_VIRTUAL_ADDRESS_BASE;
    return (struct PageDirectory*) virtual_addr_page_dir;
}

void paging_use_page_directory(struct PageDirectory *page_dir_virtual_addr) {

    if (page_dir_virtual_addr == NULL) return;
    uint32_t physical_addr_page_dir = (uint32_t) page_dir_virtual_addr;
    
    // Convert virtual address to physical if in kernel space
    if ((uint32_t) page_dir_virtual_addr >= KERNEL_VIRTUAL_ADDRESS_BASE) {
        physical_addr_page_dir -= KERNEL_VIRTUAL_ADDRESS_BASE;
    }
    
    __asm__ volatile("mov %0, %%cr3" : /* <Empty> */ : "r"(physical_addr_page_dir): "memory");
}