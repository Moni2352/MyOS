#include <console.h>
#include <font.h>
#include <limine.h>
#include <stdbool.h>
#include <stddef.h>
#include <keyboard.h>

static struct limine_framebuffer *g_fb = NULL;
static int Cursor_X = 0;
static int Cursor_Y = 0;
static int Console_Rows = 0;
static int Console_Columns = 0;
static int Console_FontSize = 1;

const struct character_color COLOR_WHITE = {255, 255, 255};
const struct character_color COLOR_BLACK = {0, 0, 0};
const struct character_color COLOR_GREY  = {128, 128, 128};
const struct character_color COLOR_RED   = {255, 0, 0};
const struct character_color COLOR_GREEN = {0, 255, 0};
const struct character_color COLOR_BLUE  = {0, 0, 255};
const struct character_color COLOR_CYAN  = {0, 255, 255};

static uint32_t foreground_color = 0x00FFFFFF;
static uint32_t background_color = 0x00000000;
static bool isclearbackground = false;

// Scale an 8-bit channel to the framebuffer's channel size and position.
static uint32_t pack_channel(uint8_t value, uint8_t mask_size, uint8_t mask_shift) {
    uint64_t max = ((uint64_t)1 << mask_size) - 1;
    return (uint32_t)((value * max / 255) << mask_shift);
}

static uint32_t pack_color(struct character_color c) {
    if (g_fb == NULL) {   // before init: assume plain 0x00RRGGBB
        return ((uint32_t)c.Red << 16) | ((uint32_t)c.Green << 8) | c.Blue;
    }
    return pack_channel(c.Red,   g_fb->red_mask_size,   g_fb->red_mask_shift)
         | pack_channel(c.Green, g_fb->green_mask_size, g_fb->green_mask_shift)
         | pack_channel(c.Blue,  g_fb->blue_mask_size,  g_fb->blue_mask_shift);
}

void console_init(struct limine_framebuffer *fb, int FontSize) {
    if (fb == NULL || fb->bpp != 32) return;   // draw nothing rather than corrupt memory
    if (FontSize < 1) FontSize = 1;

    g_fb = fb;
    Console_FontSize = FontSize;
    Console_Columns = (int)(fb->width  / (FONT_WIDTH  * FontSize));
    Console_Rows    = (int)(fb->height / (FONT_HEIGHT * FontSize));

    Cursor_X = 0;
    Cursor_Y = 0;

    foreground_color = pack_color(COLOR_WHITE);
    background_color = pack_color(COLOR_BLACK);
    isclearbackground = false;
}

void console_get_size(int *rows, int *columns) {
    *rows = Console_Rows;
    *columns = Console_Columns;
    return;
}

// Cursor position is in character cells, not pixels.
void console_set_cursor(int x, int y) {
    if (x < 0 || y < 0) return;
    if (x >= Console_Columns || y >= Console_Rows) return;

    Cursor_X = x;
    Cursor_Y = y;
}

// Draw one row of a glyph. 'opaque' forces the background to be drawn.
static void print_fontrow(int x, int y, uint8_t bits, bool opaque) {
    volatile uint32_t *fb_ptr = g_fb->address;
    uint64_t stride = g_fb->pitch / sizeof(uint32_t);

    for (int col = 0; col < FONT_WIDTH * Console_FontSize; col++) {
        if ((bits >> (FONT_WIDTH - 1 - col / Console_FontSize)) & 1U) {
            fb_ptr[y * stride + x + col] = foreground_color;
        } else if (opaque || !isclearbackground) {
            fb_ptr[y * stride + x + col] = background_color;
        }
    }
}

static void draw_glyph(char character, bool opaque) {
    int x = Cursor_X * FONT_WIDTH * Console_FontSize;
    int y = Cursor_Y * FONT_HEIGHT * Console_FontSize;

    const uint8_t *glyph = font8x8[(uint8_t)character & 0x7F];

    for (int row = 0; row < FONT_HEIGHT * Console_FontSize; row++) {
        print_fontrow(x, y + row, glyph[row / Console_FontSize], opaque);
    }
}

// Move everything up one text row and clear the bottom row.
static void scroll(void) {
    volatile uint32_t *fb = g_fb->address;
    uint64_t stride = g_fb->pitch / sizeof(uint32_t);
    uint64_t row_h  = (uint64_t)FONT_HEIGHT * Console_FontSize;
    uint64_t text_h = row_h * Console_Rows;

    for (uint64_t y = 0; y < text_h - row_h; y++) {
        for (uint64_t x = 0; x < g_fb->width; x++) {
            fb[y * stride + x] = fb[(y + row_h) * stride + x];
        }
    }
    for (uint64_t y = text_h - row_h; y < text_h; y++) {
        for (uint64_t x = 0; x < g_fb->width; x++) {
            fb[y * stride + x] = background_color;
        }
    }
}

static void newline(void) {
    Cursor_X = 0;
    Cursor_Y++;
    if (Cursor_Y >= Console_Rows) {
        scroll();
        Cursor_Y = Console_Rows - 1;
    }
}

void console_putc(char character) {
    if (g_fb == NULL) return;   // not initialized yet

    switch (character) {
    case '\n':
        newline();
        return;
    case '\r':
        Cursor_X = 0;
        return;
    case '\b':
        if (Cursor_X > 0) {
            Cursor_X--;
        } else if (Cursor_Y > 0) {
            Cursor_Y--;
            Cursor_X = Console_Columns - 1;
        } else {
            return;
        }
        draw_glyph(' ', true);   // erase the cell
        return;
    case '\t': {
        int spaces = 4 - (Cursor_X % 4);
        for (int i = 0; i < spaces; i++) console_putc(' ');
        return;
    }
    default:
        break;
    }

    if (Cursor_X >= Console_Columns) newline();   // wrap before drawing
    draw_glyph(character, false);
    Cursor_X++;
}

void console_write(const char *str) {
    if (str == NULL) return;
    while (*str) {
        console_putc(*str);
        str++;
    }
}

void console_writeline(const char *str) {
    console_write(str);
    console_putc('\n');
}

void console_clear(void) {
    if (g_fb == NULL) return;

    volatile uint32_t *fb = g_fb->address;
    uint64_t stride = g_fb->pitch / sizeof(uint32_t);

    for (uint64_t y = 0; y < g_fb->height; y++) {
        for (uint64_t x = 0; x < g_fb->width; x++) {
            fb[y * stride + x] = background_color;
        }
    }
    Cursor_X = 0;
    Cursor_Y = 0;
}

void console_setforegroundcolor(struct character_color color) {
    foreground_color = pack_color(color);
}

void console_setbackgroundcolor(struct character_color color) {
    background_color = pack_color(color);
}

void console_setinvisiblebackground(bool check) {
    isclearbackground = check;
}

size_t console_readline(char *buf, size_t max) {
    size_t len = 0;

    if (max == 0) return 0;

    for (;;) {
        char c = keyboard_waitforkeypress();

        if (c == '\n') {
            console_putc('\n');
            break;
        }

        if (c == '\b') {
            if (len > 0) {
                len--;
                console_putc('\b');
            }
            continue;
        }

        if (c >= 32 && c <= 126) {
            if (len < max - 1) {
                buf[len++] = c;
                console_putc(c);
            }
        }
    }
    buf[len] = '\0';
    return len;
}

char console_readchar() //interupt bool prevents printing key to screen
{
    char key = keyboard_waitforkeypress();
    return key;
}

keyboard_event_t console_readkey(void)
{
    return keyboard_waitforevent();
}

void console_write_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    char buf[19];
    int i = 18;

    buf[i] = '\0';
    do {
        buf[--i] = digits[value & 0xF];
        value >>= 4;
    } while (value);
    buf[--i] = 'x';
    buf[--i] = '0';

    console_write(&buf[i]);
}

void console_write_dec(uint64_t value) {
    char buf[21];
    int i = 20;

    buf[i] = '\0';
    do {
        buf[--i] = (char)('0' + value % 10);
        value /= 10;
    } while (value);

    console_write(&buf[i]);
}

