#include "../header/cpu/interrupt.h"
#include "../header/cpu/portio.h"
#include "../header/cpu/gdt.h"
#include "../header/text/framebuffer.h"
#include "../header/driver/keyboard.h"
#include "../header/filesystem/ext2.h"
#include "header/process/process.h"
#include "header/driver/cmos.h"
#include "header/process/scheduler.h"
#include "header/driver/speaker.h"


void syscall_handler(struct InterruptFrame frame) {
    // framebuffer_write(24, 79, '0' + frame.cpu.general.eax, 0x0E, 0);
 
    switch (frame.cpu.general.eax) {
        case 0:  // SYS_READ - read file
            *((int8_t*) frame.cpu.general.ecx) = read(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
            
        case 1:  // SYS_READ_DIR - read directory
            *((int8_t*) frame.cpu.general.ecx) = read_directory(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
            
        case 2:  // SYS_WRITE - write file or create directory
            *((int8_t*) frame.cpu.general.ecx) = write(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
            
        case 3:  // SYS_DELETE - delete file or directory
            *((int8_t*) frame.cpu.general.ecx) = delete(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
            
        case 4:  // SYS_GET_KEYBOARD
            get_keyboard_buffer((char*) frame.cpu.general.ebx);
            break;
            
        case 5:  
            {
                char c = (char) frame.cpu.general.ebx;  // Value, not pointer!
                uint8_t color = (uint8_t) frame.cpu.general.ecx;
                putc(c, color);
            }
            break;
            
        case 6:  // SYS_PUTSTRING
            puts(
                (char*) frame.cpu.general.ebx, 
                frame.cpu.general.ecx, 
                frame.cpu.general.edx
            );
            break;
            
        case 7:  // SYS_ACTIVATE_KB
            keyboard_state_activate();
            break;

        case 8:  // SYS_EXEC 
        {
            struct EXT2DriverRequest *req = (struct EXT2DriverRequest*)frame.cpu.general.ebx;
            int32_t *ret_ptr = (int32_t*)frame.cpu.general.ecx;
            
            int32_t result = process_create_user_process(*req);
            
            *ret_ptr = result; 
            break;
        }
            

        case 9: 
        {
            uint32_t pid = (uint32_t) frame.cpu.general.ebx;
            int32_t *out = (int32_t*) frame.cpu.general.ecx;
            int32_t r = process_terminate_by_pid(pid);
            if (out) *out = r;
            break;
        }
        case 10 :
        {
            // b = buf, c = max, d = out_count_ptr
            struct ProcessInfo *buf = (struct ProcessInfo *)frame.cpu.general.ebx;
            uint32_t max = (uint32_t)frame.cpu.general.ecx;
            int32_t *out_count = (int32_t *)frame.cpu.general.edx;

            int32_t cnt = process_get_process_list(buf, max);

            if (out_count) {
                *out_count = cnt;
            }
            break;
        }
        case 11: // SYS_GET_DIR_ENTRY - get directory entry info
        {
            struct EXT2DriverRequest* req = (struct EXT2DriverRequest*) frame.cpu.general.ebx;
            int8_t* result = (int8_t*) frame.cpu.general.ecx;
            *result = get_dir_entry(req);
            break;
        }
        case 12: // SYS SET CURSOR
        {
            framebuffer_set_cursor(frame.cpu.general.ebx, frame.cpu.general.ecx);
            break;
        }
        case 13: // clear_screen
        {
            framebuffer_clear();
            break;
        }
        case 60: // SYS_EXIT
        {
            int status = (int)frame.cpu.general.ebx; 
            process_terminate_current(status); 
            break; 
        }
        case 61: // SYS_YIELD
        {
            struct Context ctx;
            ctx.cpu = frame.cpu;
            ctx.eip = frame.int_stack.eip;
            ctx.eflags = frame.int_stack.eflags;
            ctx.page_directory_virtual_addr = process_get_current_running_pcb_pointer()->context.page_directory_virtual_addr;
            
            scheduler_save_context_to_current_running_pcb(ctx);
            scheduler_switch_to_next_process();
            break;
        }
        case 62: // SYS_HALT_MACHINE
        {
            __asm__ volatile (
                "outw %%ax, %%dx"
                : 
                : "a" (0x2000), "d" (0x604) 
                : "memory" 
            );

            while (1) __asm__ volatile("hlt");
            break;
        }
        case 64: // SYS_GET_TIME
        {
            struct CMOSTime* time = (struct CMOSTime*) frame.cpu.general.ebx;
            cmos_get_time(time);
            break;
        }
        case 69: // SYS_SHOW_CLOCK
        {
            char c = (char) frame.cpu.general.ebx;
            uint8_t pos = (uint8_t) frame.cpu.general.ecx;
            uint8_t row = (uint8_t) frame.cpu.general.edx;
            framebuffer_write(row, pos, c, 0x0F, 0);
            break;
        }
        case 70: // SYS_SPEAKER_PLAY
        {
            uint32_t frequency = frame.cpu.general.ebx;
            speaker_play_tone(frequency);
            *((int8_t *)frame.cpu.general.ecx) = 0;
            break;
        }
        case 71: // SYS_SPEAKER_STOP
        {
            speaker_stop();
            *((int8_t *)frame.cpu.general.ecx) = 0;
            break;
        }
        case 72: // SYS_SPEAKER_BEEP
        {
            speaker_beep();
            *((int8_t *)frame.cpu.general.ecx) = 0;
            break;
        }
    }
}


void io_wait(void) {
    out(0x80, 0);
}

void pic_ack(uint8_t irq) {
    if (irq >= 8) out(PIC2_COMMAND, PIC_ACK);
    out(PIC1_COMMAND, PIC_ACK);
}

void pic_remap(void) {
    // Starts the initialization sequence in cascade mode
    out(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4); 
    io_wait();
    out(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
    io_wait();
    out(PIC1_DATA, PIC1_OFFSET); // ICW2: Master PIC vector offset
    io_wait();
    out(PIC2_DATA, PIC2_OFFSET); // ICW2: Slave PIC vector offset
    io_wait();
    out(PIC1_DATA, 0b0100); // ICW3: tell Master PIC, slave PIC at IRQ2 (0000 0100)
    io_wait();
    out(PIC2_DATA, 0b0010); // ICW3: tell Slave PIC its cascade identity (0000 0010)
    io_wait();

    out(PIC1_DATA, ICW4_8086);
    io_wait();
    out(PIC2_DATA, ICW4_8086);
    io_wait();

    // Disable all interrupts
    out(PIC1_DATA, PIC_DISABLE_ALL_MASK);
    out(PIC2_DATA, PIC_DISABLE_ALL_MASK);
}


struct TSSEntry _interrupt_tss_entry = {
    .ss0  = GDT_KERNEL_DATA_SEGMENT_SELECTOR,
};

void set_tss_kernel_current_stack(void) {
    uint32_t stack_ptr;
    // Reading base stack frame instead esp
    __asm__ volatile ("mov %%ebp, %0": "=r"(stack_ptr) : /* <Empty> */);
    // Add 8 because 4 for ret address and other 4 is for stack_ptr variable
    _interrupt_tss_entry.esp0 = stack_ptr + 8; 
}



void main_interrupt_handler(struct InterruptFrame frame){

    switch (frame.int_number) {
		// CPU Exceptions (https://wiki.osdev.org/Exceptions)
        case 0x0:  framebuffer_write(0, 0, '0', 0xC, 0); __asm__("hlt"); break; // Divide-by-zero
        case 0x1:  framebuffer_write(0, 1, '1', 0xC, 0); __asm__("hlt"); break; // Debug
        case 0x2:  framebuffer_write(0, 2, '2', 0xC, 0); __asm__("hlt"); break; // NMI
        case 0x3:  framebuffer_write(0, 3, '3', 0xC, 0); __asm__("hlt"); break; // Breakpoint
        case 0x4:  framebuffer_write(0, 4, '4', 0xC, 0); __asm__("hlt"); break; // Overflow
        case 0x5:  framebuffer_write(0, 5, '5', 0xC, 0); __asm__("hlt"); break; // Bound range exceeded
        case 0x6:  framebuffer_write(0, 6, '6', 0xC, 0); __asm__("hlt"); break; // Invalid opcode
        case 0x7:  framebuffer_write(0, 7, '7', 0xC, 0); __asm__("hlt"); break; // Device not available
        case 0x8:  framebuffer_write(0, 8, '8', 0xC, 0); __asm__("hlt"); break; // Double fault
        case 0x9:  framebuffer_write(0, 9, '9', 0xC, 0); __asm__("hlt"); break; // Coprocessor segment overrun
        case 0xA:  framebuffer_write(0,10, 'A', 0xC, 0); __asm__("hlt"); break; // Invalid TSS
        case 0xB:  framebuffer_write(0,11, 'B', 0xC, 0); __asm__("hlt"); break; // Segment not present
        case 0xC:  framebuffer_write(0,12, 'C', 0xC, 0); __asm__("hlt"); break; // Stack-segment fault
        case 0xD:  framebuffer_write(0,13, 'D', 0xC, 0); __asm__("hlt"); break; // General protection fault
        case 0xE:  framebuffer_write(0,14, 'E', 0xC, 0); __asm__("hlt"); break; // Page faulWt
        case 0x10 ... 0x1F:
            framebuffer_write(0,15, 'X', 0xC, 0);
            __asm__("hlt");
            break;


        
        case 0x20:  // IRQ_TIMER
            struct Context ctx;
            ctx.cpu = frame.cpu;
            ctx.eflags = frame.int_stack.eflags;
            ctx.eip = frame.int_stack.eip;
            ctx.page_directory_virtual_addr = process_get_current_running_pcb_pointer()->context.page_directory_virtual_addr;
            scheduler_save_context_to_current_running_pcb(ctx);
            pic_ack(IRQ_TIMER);
            scheduler_switch_to_next_process();
            break;

        case 0x21:  // IRQ_KEYBOARD
            keyboard_isr();
            pic_ack(IRQ_KEYBOARD);
            break;

        case 0x22 ... 0x2F:  // Other hardware IRQs
            pic_ack(frame.int_number - PIC1_OFFSET);
            break;

        // Software Interrupt - Syscall
        case 0x30:
            syscall_handler(frame);
            break;

        // Unknown Interrupt	
        default:
            framebuffer_write(10, 0, '?', 0xC, 0);
            break;
    }
}

void activate_keyboard_interrupt(void) {
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_KEYBOARD));
}

