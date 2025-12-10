#include "header/process/process.h"
#include "header/memory/paging.h"
#include "header/stdlib/string.h"
#include "header/cpu/gdt.h"
#include "header/process/scheduler.h"


struct ProcessState process_manager_state = {
    .active_process_count = 0,
    .last_pid = 0
};

struct ProcessControlBlock _process_list[PROCESS_COUNT_MAX];


static uint32_t ceil_div(uint32_t a, uint32_t b) {
    return (a + b - 1) / b;
}

uint32_t process_generate_new_pid(void) {
    if (process_manager_state.last_pid == UINT32_MAX) process_manager_state.last_pid = 0;
    return ++process_manager_state.last_pid;
}

int32_t process_list_get_inactive_index() {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i){
        if(_process_list[i].metadata.state == Inactive) return i;
    }
    return -1;
}

struct ProcessControlBlock* process_get_current_running_pcb_pointer(void) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if(_process_list[i].metadata.state == Active) return &_process_list[i];
    }
    return NULL;
}

int32_t process_create_user_process(struct EXT2DriverRequest request) {
    int32_t retcode = PROCESS_CREATE_SUCCESS; 
    if (process_manager_state.active_process_count >= PROCESS_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_MAX_PROCESS_EXCEEDED;
        goto exit_cleanup;
    }

    // Ensure entrypoint is not located at kernel's section at higher half
    if ((uint32_t) request.buf >= KERNEL_VIRTUAL_ADDRESS_BASE) {
        retcode = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
        goto exit_cleanup;
    }


    // Check whether memory is enough for the executable and additional frame for user stack
    uint32_t page_frame_count_needed = ceil_div(request.buffer_size + PAGE_FRAME_SIZE, PAGE_FRAME_SIZE);
    if (page_frame_count_needed == 0) page_frame_count_needed = 1;
    if (!paging_allocate_check(page_frame_count_needed) || page_frame_count_needed > PROCESS_PAGE_FRAME_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }

    // 1. Get Inactive PCB
    int32_t p_index = process_list_get_inactive_index();
    if (p_index < 0) {
        retcode = PROCESS_CREATE_FAIL_MAX_PROCESS_EXCEEDED;
        goto exit_cleanup;
    }
    struct ProcessControlBlock *new_pcb = &(_process_list[p_index]);
    memset(new_pcb, 0, sizeof(*new_pcb));
    new_pcb->metadata.state = Inactive; 

        char kernel_name[PROCESS_NAME_LENGTH_MAX];
    size_t name_copy_len = request.name_len;
    if (name_copy_len >= sizeof(kernel_name)) name_copy_len = sizeof(kernel_name) - 1;
    for (size_t i = 0; i < name_copy_len; ++i) {
        kernel_name[i] = request.name[i];
    }
    kernel_name[name_copy_len] = '\0';
    // 2. Create New Page Directory
    struct PageDirectory *new_pd = paging_create_new_page_directory();
    if (new_pd == NULL) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }
    
    // 3. Initialize PCB
    new_pcb->context.page_directory_virtual_addr = new_pd;
    new_pcb->metadata.pid = process_generate_new_pid();  
    // new_pcb->metadata.state = PROCESS_STATE_READY;       
    // process_manager_state.active_process_count++;
    struct PageDirectory *previous_pd = paging_get_current_page_directory_addr();
    paging_use_page_directory(new_pd);

    // 5. Allocate frames starting at virtual address 0
    for (uint32_t i = 0; i < page_frame_count_needed; i++) {
        paging_allocate_user_page_frame(new_pd, (void*)(i * PAGE_FRAME_SIZE));
    }

    // 6. Read the shell/program from filesystem into memory (at 0x0)
    struct EXT2DriverRequest read_req = request;
    read_req.buf = (void*)0; // Read directly into the new process's memory at 0x0
    read_req.buffer_size = request.buffer_size;
    read_req.name = kernel_name;
    read_req.name_len = (uint8_t)name_copy_len;
    
    int8_t res = read(read_req);
    
    if (res != 0) {
        new_pcb->metadata.state = Inactive;
        process_manager_state.active_process_count--;
        retcode = -1;
        paging_use_page_directory(previous_pd);
        goto exit_cleanup;
    } 

    // Set entry point (program loaded at virtual 0)
    new_pcb->context.eip = 0x00000000;

    // Set EFLAGS with interrupts enabled
    new_pcb->context.eflags = 0x00000202;

    // Page directory already stored earlier:
    // new_pcb->context.page_directory_virtual_addr = new_pd;

    // Initialize general registers to 0
    new_pcb->context.cpu.general.eax = 0;
    new_pcb->context.cpu.general.ebx = 0;
    new_pcb->context.cpu.general.ecx = 0;
    new_pcb->context.cpu.general.edx = 0;
    new_pcb->context.cpu.index.edi = 0;
    new_pcb->context.cpu.index.esi = 0;
    new_pcb->context.cpu.stack.ebp = 0;

    // Set user stack pointer to top of allocated user region
    // (frames allocated starting at virtual 0)
    uint32_t user_region_size = page_frame_count_needed * PAGE_FRAME_SIZE;
    new_pcb->context.cpu.stack.esp = user_region_size - 4;

    // Set user data segment selectors (user DPL=3)
    // Match what process_context_switch expects (0x23 for data)
    new_pcb->context.cpu.segment.ds = 0x23;
    new_pcb->context.cpu.segment.es = 0x23;
    new_pcb->context.cpu.segment.fs = 0x23;
    new_pcb->context.cpu.segment.gs = 0x23;
    // print all name 
    size_t copy_len = (name_copy_len < PROCESS_NAME_LENGTH_MAX - 1) 
                    ? name_copy_len 
                    : PROCESS_NAME_LENGTH_MAX - 1;
    for (size_t i = 0; i < copy_len; i++) {
        new_pcb->metadata.process_name[i] = kernel_name[i];
    }
    new_pcb->metadata.process_name[copy_len] = '\0';

    // Mark as READY and increment active count
    new_pcb->metadata.state = PROCESS_STATE_READY;
    process_manager_state.active_process_count++;
    retcode = new_pcb->metadata.pid;

    // 7. Restore Kernel PD
    paging_use_page_directory(previous_pd);

exit_cleanup:
    return retcode;
}

void process_terminate_current(int status) {
    struct ProcessControlBlock *pcb = process_get_current_running_pcb_pointer();
    if (!pcb) {
        // nothing to do — fallback to halting
        while (1) __asm__ volatile("hlt");
    }

    // store exit code if PCB has a field, otherwise ignore
    pcb->metadata.exit_code = status; // add field if missing
    pcb->metadata.state = PROCESS_STATE_FINISHED;
    if (process_manager_state.active_process_count > 0)
        process_manager_state.active_process_count--;

    // process_cleanup_resources(pcb);

    // switch to next process (this is expected to be noreturn)
    scheduler_switch_to_next_process();

    // If scheduler returns (it shouldn't), halt
    while (1) __asm__ volatile("hlt");
}


// returns 0 on success, non-zero on failure (e.g., pid not found)
int32_t process_terminate_by_pid(uint32_t pid) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if (_process_list[i].metadata.pid == pid) {
            if (_process_list[i].metadata.state == PROCESS_STATE_FINISHED ||
                _process_list[i].metadata.state == 3) {
                return -1; // already terminated / invalid
            }

            _process_list[i].metadata.state = PROCESS_STATE_FINISHED;
            // decrement active count if tracked
            if (process_manager_state.active_process_count > 0) {
                process_manager_state.active_process_count--;
            }
            // free resources here if you have an allocator for pages (optional)
            return 0;
        }
    }
    return -1; // pid not found
}

// Fill buf with up to max_entries processes info.
// Returns number of entries written.
int32_t process_get_process_list(struct ProcessInfo *buf, uint32_t max_entries) {
    if (!buf || max_entries == 0) return 0;
    uint32_t written = 0;
    for (int i = 0; i < PROCESS_COUNT_MAX && written < max_entries; ++i) {
        if (_process_list[i].metadata.state != Inactive){
            struct ProcessControlBlock *pcb = &_process_list[i];
            if (pcb->metadata.state == Inactive) continue;

            buf[written].pid = pcb->metadata.pid;
            buf[written].state = pcb->metadata.state;
            if (pcb->metadata.process_name && pcb->metadata.process_name[0] != '\0') {
                // safe copy up to 31 chars
                size_t j;
                for (j = 0; j < 31 && pcb->metadata.process_name[j]; ++j) {
                    buf[written].process_name[j] = pcb->metadata.process_name[j];
                }
                buf[written].process_name[j] = '\0';
            } else {
                buf[written].process_name[0] = '\0';
            }
            ++written;

        }
    }
    return written;
}