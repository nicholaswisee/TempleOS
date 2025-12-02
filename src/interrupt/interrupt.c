#include "../header/cpu/interrupt.h"
#include "../header/cpu/portio.h"
#include "../header/cpu/gdt.h"
#include "../header/text/framebuffer.h"
#include "../header/driver/keyboard.h"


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
        case 0xE:  framebuffer_write(0,14, 'E', 0xC, 0); __asm__("hlt"); break; // Page fault
        case 0x10 ... 0x1F:
            framebuffer_write(0,15, 'X', 0xC, 0);
            __asm__("hlt");
            break;


        // Hardware IRQ
        case PIC1_OFFSET + IRQ_KEYBOARD:
            keyboard_isr();
            pic_ack(IRQ_KEYBOARD);
            break;

		case PIC1_OFFSET + IRQ_TIMER:
            pic_ack(IRQ_TIMER);
            break;
        
		case PIC1_OFFSET + IRQ_CASCADE:
        case PIC1_OFFSET + IRQ_COM2:
        case PIC1_OFFSET + IRQ_COM1:
        case PIC1_OFFSET + IRQ_LPT2:
        case PIC1_OFFSET + IRQ_FLOPPY_DISK:
        case PIC1_OFFSET + IRQ_LPT1_SPUR:
        case PIC2_OFFSET + IRQ_CMOS:
        case PIC2_OFFSET + IRQ_PERIPHERAL_1:
        case PIC2_OFFSET + IRQ_PERIPHERAL_2:
        case PIC2_OFFSET + IRQ_PERIPHERAL_3:
        case PIC2_OFFSET + IRQ_MOUSE:
        case PIC2_OFFSET + IRQ_FPU:
        case PIC2_OFFSET + IRQ_PRIMARY_ATA:
        case PIC2_OFFSET + IRQ_SECOND_ATA:
            pic_ack(frame.int_number - PIC1_OFFSET);
            break;


		// Software Interrupt, placeholder for syscall
        case 0x80:
            framebuffer_write(5, 0, 'S', 0xE, 0);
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

