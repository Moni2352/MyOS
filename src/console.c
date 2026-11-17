#include <console.h>
#include <font.h>
#include <limine.h>


static struct limine_framebuffer *g_fb;
static int Cursor_X = 0;
static int Cursor_Y = 0;
static int Console_Rows = 0;
static int Console_Columns = 0;

void console_init(struct limine_framebuffer *fb) {
    g_fb = fb;
    Console_Columns = (int)(fb->width / FONT_WIDTH);
    Console_Rows = (int)(fb->height / FONT_HEIGHT);

    Cursor_X = 0;
    Cursor_Y = 0;
}

// Cursor position is in character cells not pixels
void console_set_cursor(int x, int y) {
    if (x < 0 || y < 0) return;
    if (x >= Console_Columns || y >= Console_Rows) return;

    Cursor_X = x;
    Cursor_Y = y;
}

void console_putc(char character) {

}

void console_write(const char *str) {
    while (*str) {
        console_putc(str);
        str++;
    }
}

void console_writeline(const char *str) {
    console_write(*str);
    console_putc('\n');
}