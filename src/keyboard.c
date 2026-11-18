#include <keyboard.h>
#include <io.h>
#include <stdint.h>
#include <stdbool.h>

#define PS2_DATA      0x60
#define PS2_STATUS    0x64
#define PIC1_CMD      0x20
#define KBD_BUF_SIZE  256

static const char normal[58] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n', 0,
    'a','s','d','f','g','h','j','k','l',';','\'','`', 0,'\\',
    'z','x','c','v','b','n','m',',','.','/', 0,'*', 0,' '
};

static const char shifted[58] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+','\b','\t',
    'Q','W','E','R','T','Y','U','I','O','P','{','}','\n', 0,
    'A','S','D','F','G','H','J','K','L',':','"','~', 0,'|',
    'Z','X','C','V','B','N','M','<','>','?', 0,'*', 0,' '
};

// Ring buffer: the interrupt handler writes head, keyboard_poll writes tail.
static volatile char     kbd_buf[KBD_BUF_SIZE];
static volatile uint32_t kbd_head = 0;
static volatile uint32_t kbd_tail = 0;

// Your old decoding logic, now fed one scancode at a time.
static char decode(uint8_t sc) {
    static bool shift = false;
    static bool extended = false;

    if (sc == 0xE0) {
        extended = true;
        return 0;
    }

    if (extended) {
        extended = false;
        return 0;
    }

    bool released = sc & 0x80;
    sc &= 0x7F;

    if (sc == 0x2A || sc == 0x36) {
        shift = !released;
        return 0;
    }

    if (released || sc >= sizeof(normal)) {
        return 0;
    }

    return shift ? shifted[sc] : normal[sc];
}

void keyboard_init(void) {
    // Throw away anything already waiting in the controller.
    while (inb(PS2_STATUS) & 1) {
        (void)inb(PS2_DATA);
    }
}

// Called from isr.S, so it must NOT be static.
// Keep it short: no printing, no waiting.
void keyboard_irq_handler(void) {
    uint8_t sc = inb(PS2_DATA);
    char c = decode(sc);

    if (c) {
        uint32_t next = (kbd_head + 1) % KBD_BUF_SIZE;
        if (next != kbd_tail) {          // drop the key if the buffer is full
            kbd_buf[kbd_head] = c;
            kbd_head = next;
        }
    }

    outb(PIC1_CMD, 0x20);                // EOI: without this, no more IRQs arrive
}

// Same signature as before, but reads from the buffer instead of the hardware.
char keyboard_poll(void) {
    if (kbd_tail == kbd_head) {
        return 0;
    }

    char c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1) % KBD_BUF_SIZE;
    return c;
}

char keyboard_waitforkeypress(void) {
    for (;;) {
        __asm__ volatile ("cli");
        char c = keyboard_poll();
        if (c) {
            __asm__ volatile ("sti");
            return c;
        }
        __asm__ volatile ("sti; hlt");   // sleep until the next interrupt
    }
}