#include "header/process/process.h"
#include "header/memory/paging.h"
#include "header/stdlib/string.h"
#include "header/cpu/gdt.h"

struct ProcessState process_manager_state = {
    .active_process_count = 0,
    .last_pid = 0
};

struct ProcessControlBlock _process_list[PROCESS_COUNT_MAX];


static uint32_t ceil_div(uint32_t a, uint32_t b) {
    return (a + b - 1) / b;
}

uint32_t process_generate_new_pid(void) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if(_process_list[i].metadata.state == Inactive) return i;
    }
    return process_manager_state.last_pid++;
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
    struct ProcessControlBlock *new_pcb = &(_process_list[p_index]);

    // 2. Create New Page Directory
    struct PageDirectory *new_pd = paging_create_new_page_directory();
    if (new_pd == NULL) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }
    
    // 3. Initialize PCB
    new_pcb->context.page_directory_virtual_addr = new_pd;
    new_pcb->metadata.pid = process_generate_new_pid();
    new_pcb->metadata.state = PROCESS_STATE_READY;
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
    
    int8_t res = read(read_req);
    
    if (res != 0) {
        retcode = 1; // Read failed
        new_pcb->metadata.state = PROCESS_STATE_FINISHED;
    } else {
        process_manager_state.active_process_count++;
                process_manager_state.active_process_count++;

        // ===== Initialize process context so context switch has valid values =====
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
    }

    // 7. Restore Kernel PD
    paging_use_page_directory(previous_pd);

exit_cleanup:
    return retcode;
}