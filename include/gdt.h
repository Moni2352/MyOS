#pragma once
#include <stdint.h>

// Segment selectors (the low 2 bits are the privilege level, RPL).
#define GDT_KERNEL_CODE 0x08
#define GDT_KERNEL_DATA 0x10
#define GDT_USER_DATA   0x1B   // 0x18 | 3
#define GDT_USER_CODE   0x23   // 0x20 | 3
#define GDT_TSS         0x28

void gdt_init(void);

// Sets the stack the CPU switches to when an interrupt arrives from ring 3.
// You'll call this on every switch to a different process later.
void gdt_set_kernel_stack(uint64_t rsp0);