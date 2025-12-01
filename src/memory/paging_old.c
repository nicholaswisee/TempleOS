#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../header/memory/paging.h"

__attribute__((aligned(0x1000))) struct PageDirectory _paging_kernel_page_directory = {
    .table = {
        [0] = {
            .flag = {
                .present_bit       = 1,
                .write_bit         = 1,
                .use_pagesize_4_mb = 1,
                .user_bit          = 0,
                .write_through_bit = 0,
                .cache_disable_bit = 0,
                .accessed_bit      = 0,
                .dirty_bit         = 0,
            },
            .global_page       = 1,
            .lower_address     = 0,
        },
        [0x300] = {
            .flag = {
                .present_bit       = 1,
                .write_bit         = 1,
                .use_pagesize_4_mb = 1,
                .user_bit          = 0,
                .write_through_bit = 0,
                .cache_disable_bit = 0,
                .accessed_bit      = 0,
                .dirty_bit         = 0,
            },
            .global_page       = 1,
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
};

/* Internal helpers */
static inline uint32_t vaddr_to_pde_index(void *vaddr) {
    return ((uint32_t)vaddr >> 22) & 0x3FFu;
}

static inline uint32_t phys_to_frame_index(uint32_t phys) {
    return (phys / PAGE_FRAME_SIZE);
}

static inline uint32_t frame_index_to_phys(uint32_t idx) {
    return (idx * PAGE_FRAME_SIZE);
}

static inline bool is_4mb_aligned(uint32_t addr) {
    return (addr & (PAGE_FRAME_SIZE - 1)) == 0;
}
static void page_manager_init_if_needed(void) {
    /* Already initialized statically; keep this hook for future extensions. */
    (void)0;
}

void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr, 
    void *virtual_addr, 
    struct PageDirectoryEntryFlag flag
) {
    uint32_t v = (uint32_t) virtual_addr;
    uint32_t p = (uint32_t) physical_addr;

    /* Require 4 MiB alignment when PS=1 */
    if (!is_4mb_aligned(v) || !is_4mb_aligned(p)) {
        // TODO: Might assert/panic here.
        return;
    }

    uint32_t page_index = vaddr_to_pde_index(virtual_addr);
    page_dir->table[page_index].flag          = flag;
    page_dir->table[page_index].global_page   = 0;
    page_dir->table[page_index].available     = 0;
    page_dir->table[page_index].page_attribute_table = 0;
    page_dir->table[page_index].reserved_1    = 0;
    page_dir->table[page_index].lower_address = (p >> 22) & 0x3FFu;
    page_dir->table[page_index].higher_address = 0;
    
    flush_single_tlb(virtual_addr);
}

void flush_single_tlb(void *virtual_addr) {
    asm volatile("invlpg (%0)" : /* <Empty> */ : "b"(virtual_addr): "memory");
}



/* --- Memory Management --- */
bool paging_allocate_check(uint32_t amount) {
    page_manager_init_if_needed();
    /* How many 4 MiB frames needed */
    if (amount == 0) return true;
    uint32_t frames_needed = (amount + PAGE_FRAME_SIZE - 1) / PAGE_FRAME_SIZE;
    return (page_manager_state.free_page_frame_count >= frames_needed);
}


bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    page_manager_init_if_needed();

    uint32_t v = (uint32_t) virtual_addr;
    if (!is_4mb_aligned(v)) {
        return false;
    }

    /* Find a free physical 4 MiB frame (skip frame #0 which is reserved) */
    uint32_t chosen = UINT32_MAX;
    for (uint32_t i = 1; i < PAGE_FRAME_MAX_COUNT; i++) {
        if (!page_manager_state.page_frame_map[i]) {
            chosen = i;
            break;
        }
    }
    if (chosen == UINT32_MAX) {
        return false;  /* out of physical frames */
    }

    uint32_t phys = frame_index_to_phys(chosen);

    /* Build user-accessible 4 MiB PDE flags */
    struct PageDirectoryEntryFlag f = {
        .present_bit        = 1,
        .write_bit          = 1,
        .user_bit           = 1,
        .write_through_bit  = 0,
        .cache_disable_bit  = 0,
        .accessed_bit       = 0,
        .dirty_bit          = 0,   /* CPU may set on write */
        .use_pagesize_4_mb  = 1,
    };

    update_page_directory_entry(page_dir, (void*)phys, virtual_addr, f);

    /* Mark frame used */
    page_manager_state.page_frame_map[chosen] = true;
    if (page_manager_state.free_page_frame_count > 0)
        page_manager_state.free_page_frame_count--;

    return true;
}

bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    page_manager_init_if_needed();

    uint32_t v = (uint32_t) virtual_addr;
    if (!is_4mb_aligned(v)) {
        return false;
    }

    uint32_t idx = vaddr_to_pde_index(virtual_addr);
    struct PageDirectoryEntry *e = &page_dir->table[idx];

    if (!e->flag.present_bit || !e->flag.use_pagesize_4_mb) {
        return false;  /* nothing mapped or not a 4 MiB mapping */
    }

    /* Recover physical frame index from PDE lower_address */
    uint32_t phys_base = ((uint32_t)e->lower_address) << 22;
    uint32_t frame_idx = phys_to_frame_index(phys_base);

    /* Clear PDE */
    e->flag.present_bit        = 0;
    e->flag.write_bit          = 0;
    e->flag.user_bit           = 0;
    e->flag.write_through_bit  = 0;
    e->flag.cache_disable_bit  = 0;
    e->flag.accessed_bit       = 0;
    e->flag.dirty_bit          = 0;
    e->flag.use_pagesize_4_mb  = 0;
    e->global_page             = 0;
    e->available               = 0;
    e->page_attribute_table    = 0;
    e->reserved_1              = 0;
    e->lower_address           = 0;
    e->higher_address          = 0;

    flush_single_tlb(virtual_addr);

    /* Return the physical frame to the free list, but keep frame #0 reserved */
    if (frame_idx < PAGE_FRAME_MAX_COUNT && frame_idx != 0) {
        if (page_manager_state.page_frame_map[frame_idx]) {
            page_manager_state.page_frame_map[frame_idx] = false;
            page_manager_state.free_page_frame_count++;
        }
    }

    return true;
}

__attribute__((aligned(0x1000))) static struct PageDirectory page_directory_list[PAGING_DIRECTORY_TABLE_MAX_COUNT] = {0};


static struct {
    bool page_directory_used[PAGING_DIRECTORY_TABLE_MAX_COUNT];
} page_directory_manager = {
    .page_directory_used = {false},
};

struct PageDirectory* paging_create_new_page_directory(void){
    int i; 
    for (i = 0; i < PAGING_DIRECTORY_TABLE_MAX_COUNT;i++){
        if (!page_directory_manager.page_directory_used[i]){
            page_directory_manager.page_directory_used[i] = true;
            break; 
        }        
    }
    if (i == PAGING_DIRECTORY_TABLE_MAX_COUNT){
        return NULL; 
    }

    for (int j = 0; j < PAGE_ENTRY_COUNT; j++){
        page_directory_list[i].table[j] = (struct PageDirectoryEntry){0};
    }

    // page_directory_list[i].table[0x300] = (struct PageDirectoryEntry) {
    //         .flag.present_bit       = 1,
    //         .flag.write_bit         = 1,
    //         .flag.use_pagesize_4_mb = 1,
    //         .lower_address          = 0,
    // };
    



    // page_directory_list[i].table[0] = _paging_kernel_page_directory.table[0];

    for (int j = 0x300; j < PAGE_ENTRY_COUNT; j++){
            page_directory_list[i].table[j] = _paging_kernel_page_directory.table[j];
    }

    page_directory_list[i].table[0] = (struct PageDirectoryEntry) {
        .flag = {
            .present_bit = 1,
            .write_bit = 1,
            .use_pagesize_4_mb = 1,
        },
        .lower_address = 0,
    };

    return &page_directory_list[i];
}

bool paging_free_page_directory(struct PageDirectory* page_dir){
    int i; 
    for (i = 0; i < PAGING_DIRECTORY_TABLE_MAX_COUNT;i++){
        if (&page_directory_list[i] == page_dir){
            for (int j = 0; j < PAGE_ENTRY_COUNT;j++){
                struct PageDirectoryEntry* entry = &page_directory_list[i].table[j];
                if (entry->flag.present_bit){
                    paging_free_user_page_frame(&page_directory_list[i], (void*)(PAGE_FRAME_SIZE * j));
                } 
            }
            
            page_directory_manager.page_directory_used[i] = false;

            return true;

        }
    }
    return false; 
}

struct PageDirectory* paging_get_current_page_directory_addr(void) {
    uint32_t current_page_directory_phys_addr;
    __asm__ volatile("mov %%cr3, %0" : "=r"(current_page_directory_phys_addr) : : "memory");
    
    // Convert physical address back to virtual (add kernel offset)
    uint32_t virtual_addr_page_dir = current_page_directory_phys_addr + 0xC0000000;
    
    return (struct PageDirectory*) virtual_addr_page_dir;
}

void paging_use_page_directory(struct PageDirectory *page_dir_virtual_addr) {
    uint32_t virtual_addr = (uint32_t) page_dir_virtual_addr;
    uint32_t physical_addr;
    
    // Convert virtual address to physical if in higher half
    if (virtual_addr >= 0xC0000000) {
        physical_addr = virtual_addr - 0xC0000000;
    } else {
        physical_addr = virtual_addr;
    }
    
    // Ensure the address is 4KB aligned (required for CR3)
    // physical_addr_page_dir &= 0xFFFFF000;
    
    // Load CR3 directly without intermediate register
    __asm__  volatile("mov %0, %%cr3" : /* <Empty> */ : "r"(physical_addr): "memory");
}