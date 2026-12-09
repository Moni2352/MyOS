#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <keyboard.h>

struct limine_framebuffer;

struct character_color {
    uint8_t Red;
    uint8_t Green;
    uint8_t Blue;
};

void console_init(struct limine_framebuffer *fb, int FontSize);
void console_set_cursor( int x, const int y);
void console_putc(char character);
void console_clear(void);
void console_write(const char *str);
void console_writeline(const char *str);
void console_setforegroundcolor(struct character_color color);
void console_setbackgroundcolor(struct character_color color);
void console_setinvisiblebackground(bool check);
size_t console_readline(char *buf, size_t max);
char console_readchar();
keyboard_event_t console_readkey(void);

void console_get_size(int *rows, int *columns);

void console_write_hex(uint64_t value);   // "0x1F4", no leading zeros
void console_write_dec(uint64_t value);

extern const struct character_color COLOR_WHITE;
extern const struct character_color COLOR_BLACK;
extern const struct character_color COLOR_GREY;
extern const struct character_color COLOR_RED;
extern const struct character_color COLOR_GREEN;
extern const struct character_color COLOR_BLUE;
extern const struct character_color COLOR_CYAN;