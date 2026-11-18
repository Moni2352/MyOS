#include <stdint.h>
#include <console.h>

// Layout of the stack when exception_handler is called. The fields are in
// reverse push order: isr_common pushes rax first and r15 last, so r15 sits
// at the lowest address (the start of the struct).
struct exception_frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector, error_code;                      // pushed by the stubs / CPU
    uint64_t rip, cs, rflags, rsp, ss;                // pushed by the CPU
};

static const char *exception_names[32] = {
    "Divide Error", "Debug", "Non-Maskable Interrupt", "Breakpoint",
    "Overflow", "Bound Range Exceeded", "Invalid Opcode", "Device Not Available",
    "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS", "Segment Not Present",
    "Stack-Segment Fault", "General Protection Fault", "Page Fault", "Reserved",
    "x87 Floating-Point", "Alignment Check", "Machine Check", "SIMD Floating-Point",
    "Virtualization", "Control Protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor Injection", "VMM Communication", "Security Exception", "Reserved"
};

static void print_hex(uint64_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    char buf[19];

    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = digits[(v >> (60 - 4 * i)) & 0xF];
    }
    buf[18] = '\0';

    console_write(buf);
}

static void print_reg(const char *name, uint64_t value)
{
    console_write(name);
    console_write(" ");
    print_hex(value);
    console_write("\n");
}

// Called from isr_common in exceptions.S. Must NOT be static.
__attribute__((noreturn))
void exception_handler(struct exception_frame *f)
{
    console_setforegroundcolor(COLOR_RED);

    console_write("\n*** CPU EXCEPTION: ");
    if (f->vector < 32) {
        console_write(exception_names[f->vector]);
    }
    console_write(" ***\n");

    print_reg("Vector:", f->vector);
    print_reg("Error: ", f->error_code);
    print_reg("RIP:   ", f->rip);
    print_reg("CS:    ", f->cs);
    print_reg("RFLAGS:", f->rflags);
    print_reg("RSP:   ", f->rsp);

    if (f->vector == 14) {                            // page fault: CR2 holds the address
        uint64_t cr2;
        __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
        print_reg("CR2:   ", cr2);
    }

    console_write("\nRAX ");  print_hex(f->rax);
    console_write("  RBX ");  print_hex(f->rbx);
    console_write("\nRCX ");  print_hex(f->rcx);
    console_write("  RDX ");  print_hex(f->rdx);
    console_write("\n");

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}