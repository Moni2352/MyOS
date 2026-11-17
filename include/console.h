#pragma once

struct limine_framebuffer;

void console_init(struct limine_framebuffer *fb);
void console_set_cursor( int x, const int y);
void console_putc(char character);
void console_clear(void);
void console_write(const char *str);
void console_writeline(const char *str);