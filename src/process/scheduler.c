#include "header/process/scheduler.h"
#include "header/text/framebuffer.h"




/**
 * Read all general purpose register values and set control register.
 * Resume the execution flow back to ctx.eip and ctx.eflags
 * 
 * @note          Implemented in assembly
 * @param context Target context to switch into
 */


void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) (pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) ((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}


/* --- Scheduler --- */
/**
 * Initialize scheduler before executing init process 
 */
void scheduler_init(void){
    activate_timer_interrupt(); 

    // for (int i = 0; i < PROCESS_COUNT_MAX; i++){
    //     if (process_manager_state.active_process_count == 0){
    //         return; // full -> return, don't init  
    //     }else{
    //         _process_list[i].metadata.state = Active;
    //     }
    // }
} 



/**
 * Save context to current running process
 * 
 * @param ctx Context to save to current running process control block
 */
void scheduler_save_context_to_current_running_pcb(struct Context ctx){
    struct ProcessControlBlock* current_pcb = process_get_current_running_pcb_pointer();
    if (current_pcb == NULL){
        return; // no running process
    }

    current_pcb->context = ctx;
}

/**
 * Trigger the scheduler algorithm and context switch to new process
 */
__attribute__((noreturn)) void scheduler_switch_to_next_process(void){
   // process 
   /* 
   1/ take currently running process
   2. change to waiting state 
   3. take next process
   4. set that next process to active
   5. if not found, back to shell
   */

   struct ProcessControlBlock* current_running_pcb = process_get_current_running_pcb_pointer(); 

    if (current_running_pcb != NULL && current_running_pcb->metadata.state != Terminated){
    current_running_pcb->metadata.state = Waiting; 
    }

    int idx = 0; 
    bool found = false; 

    if (current_running_pcb != NULL){
        for (int i = 0; i < PROCESS_COUNT_MAX; i++){
            if (&_process_list[i] == current_running_pcb){
                idx = i; 
                break; 
            }
        }
    }
    

    // start context switch 
    int next = (idx + 1) % PROCESS_COUNT_MAX; 
    for (int count = 0; count < PROCESS_COUNT_MAX; count++){
        if (_process_list[next].metadata.state == Waiting){
            _process_list[next].metadata.state = Active; 
            found = true; 
            break; 
        }
        next = (next + 1) % PROCESS_COUNT_MAX; 
    }

    if (found){
        // struct Context ctx = _process_list[next].context;
        paging_use_page_directory(_process_list[next].context.page_directory_virtual_addr);
        // ya tuhan jangan bootloop lagi ya please 
        process_context_switch(_process_list[next].context);
    }else{
        // falling back
        // if no process active, just go back to shell 

        //cleanup 
        scheduler_cleanup_terminated_processes(); 
        // we know that shell is currenty at process list index 0
        paging_use_page_directory(_process_list[0].context.page_directory_virtual_addr);
        process_context_switch(_process_list[0].context);
        
    }
}



// cleanup 
void scheduler_cleanup_terminated_processes() {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if (_process_list[i].metadata.state == Terminated) {
            _process_list[i].metadata.pid = PROCESS_COUNT_MAX+1;
            _process_list[i].metadata.state = Inactive;
            _process_list[i].metadata.process_name[0] = '\0';
            memset(&_process_list[i], 0, sizeof(struct ProcessControlBlock));
            
            // Decrement active process count
            if (process_manager_state.active_process_count > 0) {
                process_manager_state.active_process_count--;
            }
        }
    }
}