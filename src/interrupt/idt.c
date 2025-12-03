#include "../header/cpu/interrupt.h"
#include "../header/cpu/idt.h"
#include "../header/cpu/gdt.h"

struct InterruptDescriptorTable interrupt_descriptor_table; 

struct IDTR _idt_idtr = {
    .size = sizeof(interrupt_descriptor_table) - 1, // size of IDT
    .address = &interrupt_descriptor_table, // Address of IDT 
};


void initialize_idt(void) {
    /* 
     * TODO: 
     * Iterate all isr_stub_table,
     * Set all IDT entry with set_interrupt_gate()
     * with following values:
     * Vector: i
     * Handler Address: isr_stub_table[i]
     * Segment: GDT_KERNEL_CODE_SEGMENT_SELECTOR
     * Privilege: 0
     */
    for (int i = 0; i < ISR_STUB_TABLE_LIMIT; i++){
        set_interrupt_gate(i, isr_stub_table[i], GDT_KERNEL_CODE_SEGMENT_SELECTOR, 0);
    }
    set_interrupt_gate(0x30, isr_stub_table[0x30], GDT_KERNEL_CODE_SEGMENT_SELECTOR, 3);
    __asm__ volatile("lidt %0" : : "m"(_idt_idtr));
    __asm__ volatile("sti");

}

void set_interrupt_gate(
    uint8_t  int_vector, 
    void     *handler_address, 
    uint16_t gdt_seg_selector, 
    uint8_t  privilege
) {
    // TODO : Set handler offset, privilege & segment
    // Use &-bitmask, bitshift, and casting for offset 
    uint32_t handler_addr = (uint32_t) handler_address;
    struct IDTGate *gate = &interrupt_descriptor_table.table[int_vector];

    // Target system 32-bit and flag this as valid interrupt gate
    gate->offset_low = handler_addr & 0xFFFF;  //bitmask 
    gate->offset_high = (handler_addr >> 16) & 0XFFFF; //bitmask 

    gate->segment = gdt_seg_selector;
    
    gate->_r_bit_1 = INTERRUPT_GATE_R_BIT_1;
    gate->_r_bit_2 = INTERRUPT_GATE_R_BIT_2;
    gate->_r_bit_3 = INTERRUPT_GATE_R_BIT_3;

    gate->gate_32 = 1; 
    gate->present_bit = 1; 

    gate->dpl = privilege; 
}





