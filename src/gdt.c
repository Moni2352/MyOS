#include <gdt.h>
#include <stdint.h>

#define STACK_SIZE 16384

// Static stacks live in .bss, so gdt_init works before the allocator exists
// and a bug in the allocator still gets a readable fault report.
static uint8_t kernel_stack[STACK_SIZE]      __attribute__((aligned(16)));
static uint8_t double_fault_stack[STACK_SIZE] __attribute__((aligned(16)));

// 64-bit Task State Segment. It no longer switches tasks; it just holds stacks.
struct tss {
    uint32_t reserved0;
    uint64_t rsp0;          // stack loaded on a ring 3 -> ring 0 transition
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist[7];        // ist[0] is "IST1", and so on
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb_offset;   // offset of the I/O permission bitmap
} __attribute__((packed));

// A TSS descriptor is 16 bytes in 64-bit mode (two GDT slots).
struct tss_desc {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  limit_high_flags;
    uint8_t  base_high;
    uint32_t base_upper;
    uint32_t reserved;
} __attribute__((packed));

struct gdt_table {
    uint64_t entries[5];    // null, kernel code, kernel data, user data, user code
    struct tss_desc tss;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct tss tss;
static struct gdt_table gdt __attribute__((aligned(16)));

void gdt_set_kernel_stack(uint64_t rsp0)
{
    tss.rsp0 = rsp0;
}

void gdt_init(void)
{
    // Flat 64-bit segments. Base and limit are ignored in long mode;
    // what matters is the privilege level (DPL) and the code/data type.
    gdt.entries[0] = 0;
    gdt.entries[1] = 0x00AF9A000000FFFFULL;   // kernel code, ring 0
    gdt.entries[2] = 0x00CF92000000FFFFULL;   // kernel data, ring 0
    gdt.entries[3] = 0x00CFF2000000FFFFULL;   // user data,   ring 3
    gdt.entries[4] = 0x00AFFA000000FFFFULL;   // user code,   ring 3

    // TSS: stacks are given as the TOP address, because stacks grow down.
    tss.rsp0 = (uint64_t)&kernel_stack[STACK_SIZE];
    tss.ist[0] = (uint64_t)&double_fault_stack[STACK_SIZE];   // IST1
    // Pointing past the TSS limit means "no I/O bitmap": ring 3 gets no ports.
    tss.iopb_offset = sizeof(struct tss);

    uint64_t base = (uint64_t)&tss;
    gdt.tss.limit_low        = sizeof(struct tss) - 1;
    gdt.tss.base_low         = base & 0xFFFF;
    gdt.tss.base_mid         = (base >> 16) & 0xFF;
    gdt.tss.access           = 0x89;          // present, ring 0, 64-bit TSS (available)
    gdt.tss.limit_high_flags = 0;
    gdt.tss.base_high        = (base >> 24) & 0xFF;
    gdt.tss.base_upper       = (uint32_t)(base >> 32);
    gdt.tss.reserved         = 0;

    struct gdt_ptr ptr = { sizeof(gdt) - 1, (uint64_t)&gdt };
    __asm__ volatile ("lgdt %0" : : "m"(ptr));

    // Reload CS with a far return (0x08 = kernel code).
    __asm__ volatile (
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n"
        "1:\n\t"
        : : : "rax", "memory");

    // Reload the data segments (0x10 = kernel data).
    __asm__ volatile (
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "mov %%ax, %%ss\n\t"
        : : "a"((uint16_t)GDT_KERNEL_DATA) : "memory");

    // Load the task register.
    __asm__ volatile ("ltr %%ax" : : "a"((uint16_t)GDT_TSS));
}