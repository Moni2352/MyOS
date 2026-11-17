
#include <stdint.h>
#include <stddef.h>
#include <limine.h>
#include <stdbool.h>

// Tell Limine where our requests begin.
__attribute__((used, section(".limine_requests_start"), aligned(8)))
static volatile uint64_t limine_requests_start_marker[4] =
    LIMINE_REQUESTS_START_MARKER;

// Request a supported Limine base revision.
__attribute__((used, section(".limine_requests"), aligned(8)))
static volatile uint64_t limine_base_revision[3] =
    LIMINE_BASE_REVISION(0);

// Request a framebuffer.
__attribute__((used, section(".limine_requests"), aligned(8)))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

// Tell Limine where our requests end.
__attribute__((used, section(".limine_requests_end"), aligned(8)))
static volatile uint64_t limine_requests_end_marker[2] =
    LIMINE_REQUESTS_END_MARKER;

static void hcf(void)
{
    for (;;)
    {
        __asm__ ("hlt");;
    }
}

static uint32_t fb_channel(uint8_t value, uint8_t mask_size, uint8_t mask_shift)
{
    uint64_t max = ((uint64_t)1 << mask_size) - 1;
    return (uint32_t)((value * max / 255) << mask_shift);
}

static uint32_t fb_pixel(struct limine_framebuffer *fb, uint8_t red, uint8_t green, uint8_t blue)
{
    return fb_channel(red, fb->red_mask_size, fb->red_mask_shift)
        | fb_channel(green, fb->blue_mask_size, fb->blue_mask_shift)
        | fb_channel(blue, fb->blue_mask_size, fb->blue_mask_shift);
}

// Print a nice pattern to a framebuffer as an example.
static void fb_pattern(struct limine_framebuffer *fb) {
    volatile uint32_t *fb_ptr = fb->address;
    for (size_t y = 0; y < fb->height; y++) {
        for (size_t x = 0; x < fb->width; x++) {
            uint8_t nX = x * 255 / fb->width;
            uint8_t nY = y * 255 / fb->height;
            fb_ptr[y * (fb->pitch / 4) + x] = fb_pixel(fb, 0, nY, nX);
        }
    }
}

static void set_pixel(uint64_t x, uint64_t y)
{
    struct limine_framebuffer_response *response =
        framebuffer_request.response;

    if (response == NULL || response->framebuffer_count == 0)
        return;

    struct limine_framebuffer *fb = response->framebuffers[0];

    if (fb == NULL || fb->address == NULL)
        return;

    if (fb->bpp != 32)
        return;

    if (x >= fb->width || y >= fb->height)
        return;

    volatile uint32_t *fb_ptr = fb->address;

    fb_ptr[y * (fb->pitch / sizeof(uint32_t)) + x] =
        0x00FFFFFF;
}



// COM1 serial port
#define SERIAL_PORT 0x3F8

// Write one byte to an I/O port.
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

// Read one byte from an I/O port.
static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

// Initialize the serial port.
void serial_init(void)
{
    outb(SERIAL_PORT + 1, 0x00); // Disable interrupts
    outb(SERIAL_PORT + 3, 0x80); // Enable divisor latch

    outb(SERIAL_PORT + 0, 0x01); // Divisor low byte
    outb(SERIAL_PORT + 1, 0x00); // Divisor high byte

    outb(SERIAL_PORT + 3, 0x03); // 8 bits, no parity, 1 stop bit
    outb(SERIAL_PORT + 2, 0xC7); // Enable FIFO
    outb(SERIAL_PORT + 4, 0x0B); // Enable modem control
}

// Write one character.
void serial_write_char(char c)
{
    // Wait until the transmitter is ready.
    while ((inb(SERIAL_PORT + 5) & 0x20) == 0)
    {
    }

    // Send carriage return before line feed.
    if (c == '\n')
    {
        outb(SERIAL_PORT, '\r');

        while ((inb(SERIAL_PORT + 5) & 0x20) == 0)
        {
        }
    }

    outb(SERIAL_PORT, (uint8_t)c);
}

// Write a string.
void serial_write(const char *str)
{
    while (*str)
    {
        serial_write_char(*str);
        str++;
    }
}

// Write an unsigned integer in decimal.
void serial_write_u64(uint64_t value)
{
    char buffer[20];
    int i = 0;

    if (value == 0)
    {
        serial_write_char('0');
        return;
    }

    while (value > 0)
    {
        buffer[i++] = '0' + (value % 10);
        value /= 10;
    }

    while (i > 0)
    {
        serial_write_char(buffer[--i]);
    }
}

void serialtest(void){
    serial_init();

    serial_write("\n");
    serial_write("MyOS Kernel Started!\n");
    serial_write("--------------------\n");

    // Check whether Limine provided a framebuffer.
    struct limine_framebuffer_response *response =
        framebuffer_request.response;

    if (response == NULL || response->framebuffer_count == 0)
    {
        serial_write("No framebuffer available!\n");
    }
    else
    {
        struct limine_framebuffer *fb =
            response->framebuffers[0];

        serial_write("Framebuffer Information:\n");

        serial_write("Width:  ");
        serial_write_u64(fb->width);
        serial_write("\n");

        serial_write("Height: ");
        serial_write_u64(fb->height);
        serial_write("\n");

        serial_write("BPP:    ");
        serial_write_u64(fb->bpp);
        serial_write("\n");

        serial_write("Pitch:  ");
        serial_write_u64(fb->pitch);
        serial_write("\n");
    }

    serial_write("--------------------\n");
}

// Kernel entry point.
__attribute__((noreturn))
void _start(void)
{
    if (LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision) == false)
    {
        hcf();
    }

    if (framebuffer_request.response == NULL || framebuffer_request.response->framebuffer_count < 1)
    {
        hcf();
    }

    // for (uint64_t i = 0; i < framebuffer_request.response->framebuffer_count; i++)
    // {
    //     struct limine_framebuffer *framebuffer = framebuffer_request.response->framebuffers[i];

    //     if (framebuffer->memory_model != LIMINE_FRAMEBUFFER_RGB || framebuffer->bpp != 32)
    //     {
    //         hcf();
    //     }

    //     fb_pattern(framebuffer);
    // }

    set_pixel(1,1);

    // struct limine_framebuffer *fb =
    //     framebuffer_request.response->framebuffers[0];

    // volatile uint32_t *pixels =
    //     (volatile uint32_t *)fb->address;

    // // Fill the first 100 x 100 pixels with red.
    // for (uint64_t y = 0; y < 100; y++)
    // {
    //     for (uint64_t x = 0; x < 100; x++)
    //     {
    //         volatile uint32_t *pixel =
    //             (volatile uint32_t *)
    //             ((uintptr_t)fb->address + y * fb->pitch + x * 4);

    //         *pixel = 0x00FFFFFF;
    //     }
    // }

    serialtest();

    hcf();
}