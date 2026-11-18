#include <pic.h>
#include <io.h>

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

void pic_init(void)
{
    outb(PIC1_CMD, 0x11); io_wait();   // start initialization
    outb(PIC2_CMD, 0x11); io_wait();
    outb(PIC1_DATA, 0x20); io_wait();  // master vectors start at 32
    outb(PIC2_DATA, 0x28); io_wait();  // slave vectors start at 40
    outb(PIC1_DATA, 0x04); io_wait();  // slave is on IRQ2
    outb(PIC2_DATA, 0x02); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();  // 8086 mode
    outb(PIC2_DATA, 0x01); io_wait();

    outb(PIC1_DATA, 0xFD);             // mask everything except IRQ1 (bit 1 = 0)
    outb(PIC2_DATA, 0xFF);             // mask all slave IRQs
}