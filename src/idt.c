#include <idt.h>
#include <gdt.h>
#include <stdint.h>

#define IDT_ENTRIES 256

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[IDT_ENTRIES];

extern void isr_keyboard_stub(void);                 // isr.S
extern void (*const isr_stub_table[32])(void);       // exceptions.S

// ist: 0 = use the current stack, 1..7 = use that IST stack from the TSS.
static void idt_set_gate(int vector, void (*handler)(void), uint16_t selector, uint8_t ist)
{
    uint64_t addr = (uint64_t)handler;

    idt[vector].offset_low  = addr & 0xFFFF;
    idt[vector].selector    = selector;
    idt[vector].ist         = ist & 0x7;
    idt[vector].type_attr   = 0x8E;            // present, ring 0, interrupt gate
    idt[vector].offset_mid  = (addr >> 16) & 0xFFFF;
    idt[vector].offset_high = (uint32_t)(addr >> 32);
    idt[vector].zero        = 0;
}

void idt_init(void)
{
    for (int i = 0; i < 32; i++) {
        // Vector 8 (double fault) always runs on its own known-good stack.
        idt_set_gate(i, isr_stub_table[i], GDT_KERNEL_CODE, i == 8 ? 1 : 0);
    }

    idt_set_gate(33, isr_keyboard_stub, GDT_KERNEL_CODE, 0);   // 32 + IRQ1

    struct idt_ptr ptr = { sizeof(idt) - 1, (uint64_t)&idt };
    __asm__ volatile ("lidt %0" : : "m"(ptr));
}