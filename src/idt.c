#include <idt.h>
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

extern void isr_keyboard_stub(void);   // defined in isr.S

// NEW: table of the 32 exception stubs, defined in exceptions.S
extern void (*const isr_stub_table[32])(void);

static void idt_set_gate(int vector, void (*handler)(void), uint16_t selector)
{
    uint64_t addr = (uint64_t)handler;

    idt[vector].offset_low  = addr & 0xFFFF;
    idt[vector].selector    = selector;
    idt[vector].ist         = 0;
    idt[vector].type_attr   = 0x8E;            // present, ring 0, interrupt gate
    idt[vector].offset_mid  = (addr >> 16) & 0xFFFF;
    idt[vector].offset_high = (uint32_t)(addr >> 32);
    idt[vector].zero        = 0;
}

void idt_init(void)
{
    // Reuse the code segment Limine already loaded.
    uint16_t cs;
    __asm__ volatile ("mov %%cs, %0" : "=r"(cs));

    // NEW: CPU exceptions, vectors 0-31
    for (int i = 0; i < 32; i++) {
        idt_set_gate(i, isr_stub_table[i], cs);
    }

    idt_set_gate(33, isr_keyboard_stub, cs);   // 32 + IRQ1

    struct idt_ptr ptr = { sizeof(idt) - 1, (uint64_t)&idt };
    __asm__ volatile ("lidt %0" : : "m"(ptr));
}