
#include <keyboard.h>
#include <io.h>
#include <stdint.h>
#include <stdbool.h>

#define PS2_DATA      0x60
#define PS2_STATUS    0x64
#define PIC1_CMD      0x20
#define KBD_BUF_SIZE  256


// --------------------------------------------------
// Modifier state
// --------------------------------------------------

volatile keyboard_modifiers_t keyboard_modifiers = {0};


// --------------------------------------------------
// Scancode translation tables (US QWERTY)
// --------------------------------------------------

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


// --------------------------------------------------
// Keyboard event buffer
// --------------------------------------------------

static volatile keyboard_event_t kbd_buf[KBD_BUF_SIZE];

static volatile uint32_t kbd_head = 0;
static volatile uint32_t kbd_tail = 0;


// --------------------------------------------------
// Scancode decoder
// --------------------------------------------------

static keyboard_event_t decode(uint8_t sc)
{
    static bool extended = false;
    static uint8_t pause_remaining = 0;

    keyboard_event_t event = { KEY_NONE, 0 };

    // ----------------------------------------------
    // Pause/Break sequence
    // ----------------------------------------------

    if (pause_remaining > 0) {
        pause_remaining--;
        return event;
    }

    if (sc == 0xE1) {
        extended = false;
        pause_remaining = 5;
        return event;
    }

    // ----------------------------------------------
    // Extended key prefix
    // ----------------------------------------------

    if (sc == 0xE0) {
        extended = true;
        return event;
    }

    bool is_extended = extended;
    extended = false;

    bool released = (sc & 0x80) != 0;
    sc &= 0x7F;


    // ----------------------------------------------
    // Extended keys
    // ----------------------------------------------

    if (is_extended)
    {
        // Right Ctrl
        if (sc == 0x1D) {
            keyboard_modifiers.right_ctrl = !released;
            return event;
        }

        // Right Alt
        if (sc == 0x38) {
            keyboard_modifiers.right_alt = !released;
            return event;
        }

        // Ignore key releases
        if (released)
            return event;

        switch (sc)
        {
            case 0x48:
                event.type = KEY_UP;
                break;

            case 0x50:
                event.type = KEY_DOWN;
                break;

            case 0x4B:
                event.type = KEY_LEFT;
                break;

            case 0x4D:
                event.type = KEY_RIGHT;
                break;

            case 0x53:
                event.type = KEY_DELETE;
                break;

            case 0x52:
                event.type = KEY_INSERT;
                break;

            case 0x47:
                event.type = KEY_HOME;
                break;

            case 0x4F:
                event.type = KEY_END;
                break;

            case 0x49:
                event.type = KEY_PAGE_UP;
                break;

            case 0x51:
                event.type = KEY_PAGE_DOWN;
                break;
        }

        return event;
    }


    // ----------------------------------------------
    // Shift
    // ----------------------------------------------

    if (sc == 0x2A) {
        keyboard_modifiers.left_shift = !released;
        return event;
    }

    if (sc == 0x36) {
        keyboard_modifiers.right_shift = !released;
        return event;
    }


    // ----------------------------------------------
    // Ctrl
    // ----------------------------------------------

    if (sc == 0x1D) {
        keyboard_modifiers.left_ctrl = !released;
        return event;
    }


    // ----------------------------------------------
    // Alt
    // ----------------------------------------------

    if (sc == 0x38) {
        keyboard_modifiers.left_alt = !released;
        return event;
    }


    // ----------------------------------------------
    // Caps Lock
    // ----------------------------------------------

    if (sc == 0x3A) {
        if (!released) {
            keyboard_modifiers.caps_lock =
                !keyboard_modifiers.caps_lock;
        }

        return event;
    }


    // ----------------------------------------------
    // Ignore releases and invalid scancodes
    // ----------------------------------------------

    if (released || sc >= sizeof(normal))
        return event;


    // ----------------------------------------------
    // Character translation
    // ----------------------------------------------

    char c = normal[sc];

    if (!c)
        return event;


    bool shift =
        keyboard_modifiers.left_shift ||
        keyboard_modifiers.right_shift;

    bool ctrl =
        keyboard_modifiers.left_ctrl ||
        keyboard_modifiers.right_ctrl;


    // Ctrl + letter
    if (ctrl && c >= 'a' && c <= 'z') {
        c = c - 'a' + 1;
    }

    // Shift + Caps Lock
    else if (c >= 'a' && c <= 'z') {
        if (shift != keyboard_modifiers.caps_lock)
            c = shifted[sc];
    }

    // Shift + other characters
    else if (shift) {
        c = shifted[sc];
    }


    event.type = KEY_CHAR;
    event.character = c;

    return event;
}


// --------------------------------------------------
// Initialization
// --------------------------------------------------

void keyboard_init(void)
{
    while (inb(PS2_STATUS) & 1) {
        (void)inb(PS2_DATA);
    }

    kbd_head = 0;
    kbd_tail = 0;

    keyboard_modifiers = (keyboard_modifiers_t){0};
}


// --------------------------------------------------
// Interrupt handler
// --------------------------------------------------

void keyboard_irq_handler(void)
{
    uint8_t sc = inb(PS2_DATA);

    keyboard_event_t event = decode(sc);

    if (event.type != KEY_NONE)
    {
        uint32_t next = (kbd_head + 1) % KBD_BUF_SIZE;

        if (next != kbd_tail)
        {
            kbd_buf[kbd_head] = event;
            kbd_head = next;
        }
    }

    // End of interrupt
    outb(PIC1_CMD, 0x20);
}


// --------------------------------------------------
// Non-blocking event input
// --------------------------------------------------

keyboard_event_t keyboard_poll_event(void)
{
    keyboard_event_t event = { KEY_NONE, 0 };

    if (kbd_tail == kbd_head)
        return event;

    event = kbd_buf[kbd_tail];

    kbd_tail = (kbd_tail + 1) % KBD_BUF_SIZE;

    return event;
}


// --------------------------------------------------
// Blocking event input
// --------------------------------------------------

keyboard_event_t keyboard_waitforevent(void)
{
    for (;;)
    {
        __asm__ volatile ("cli");

        keyboard_event_t event = keyboard_poll_event();

        if (event.type != KEY_NONE)
        {
            __asm__ volatile ("sti");
            return event;
        }

        __asm__ volatile ("sti; hlt");
    }
}


// --------------------------------------------------
// Non-blocking character input
// --------------------------------------------------

char keyboard_poll(void)
{
    keyboard_event_t event = keyboard_poll_event();

    if (event.type == KEY_CHAR)
        return event.character;

    return 0;
}


// --------------------------------------------------
// Blocking character input
// --------------------------------------------------

char keyboard_waitforkeypress(void)
{
    for (;;)
    {
        keyboard_event_t event = keyboard_waitforevent();

        if (event.type == KEY_CHAR)
            return event.character;
    }
}


// --------------------------------------------------
// Modifier access
// --------------------------------------------------

const volatile keyboard_modifiers_t*
keyboard_get_modifiers(void)
{
    return &keyboard_modifiers;
}
