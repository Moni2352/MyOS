#include <texteditor.h>
#include <console.h>
#include <fs.h>
#include <shell.h>
#include <kstring.h>
#include <heap.h>
#include <font.h>
#include <limine.h>

#include <stdbool.h>
#include <stdint.h>

static char *copy_line(const char *src, size_t len)
{
    char *p = kmalloc(len + 1);
    if (p == NULL) return NULL;

    for (size_t i = 0; i < len; i++) p[i] = src[i];
    p[len] = '\0';
    return p;
}

static void display_line(const char *linedata, int linenum, int cursorx, int cursory)
{
    console_set_cursor(0, linenum);
    console_write(">");
    console_write(linedata);
    console_set_cursor(cursorx, cursory);
}

bool font_has_char(char c) {
    if ((uint8_t)c >= 128)
        return false;

    if (c == ' ')
        return true;

    for (int i = 0; i < FONT_HEIGHT; i++) {
        if (font8x8[(uint8_t)c][i] != 0)
            return true;
    }

    return false;
}

void highlight_position(int cursor_x, int cursor_y, char **items, bool highlight)
{
    console_set_cursor(cursor_x + 1, cursor_y);
    if (highlight)
    {
        console_setbackgroundcolor(COLOR_GREY);
        console_putc(items[cursor_y][cursor_x]);
        console_set_cursor(cursor_x + 1, cursor_y);
        console_setbackgroundcolor(COLOR_BLACK);
    } else
    {
        console_setbackgroundcolor(COLOR_BLACK);
        console_putc(items[cursor_y][cursor_x]);
        console_set_cursor(cursor_x + 1, cursor_y);
    }
}

void special_control(
    char key,
    int *cursor_x,
    int *cursor_y,
    char **items,
    int *row_count,
    int *column_count
)
{
    highlight_position(*cursor_x, *cursor_y, items, false);
    switch (key)
    {
        case '\b': // Delete
            break;

        case '\n': // Newline
            if (*cursor_y < *row_count - 1)
            {
                (*cursor_y)++;
                *cursor_x = 0;
            }
            break;

        case '\r': // Carriage Return
            *cursor_x = 0;
            break;

        case 0x25: // Left Arrow
            if (*cursor_x > 0)
            {
                (*cursor_x)--;
            }
            else if (*cursor_y > 0)
            {
                (*cursor_y)--;
                *cursor_x = kstrlen(items[*cursor_y]);
            }
            break;

        case 0x27: // Right Arrow
            if (*cursor_x < kstrlen(items[*cursor_y]))
            {
                (*cursor_x)++;
            }
            else if (*cursor_y < *row_count - 1)
            {
                (*cursor_y)++;
                *cursor_x = 0;
            }
            break;

        case 0x26: // Up Arrow
            if (*cursor_y > 0)
            {
                (*cursor_y)--;

                if (*cursor_x > kstrlen(items[*cursor_y]))
                    *cursor_x = kstrlen(items[*cursor_y]);
            }
            break;

        case 0x28: // Down Arrow
            if (*cursor_y < *row_count - 1)
            {
                (*cursor_y)++;

                if (*cursor_x > kstrlen(items[*cursor_y]))
                    *cursor_x = kstrlen(items[*cursor_y]);
            }
            break;
    }
    highlight_position(*cursor_x, *cursor_y, items, true);
}


void cmd_launchtexteditor(int argc, char **argv)
{
    //Check for proper argument
    if (argc < 2) {console_writeline("usage: edit <path>"); return; }

    //Check to see if file exists
    struct node *n = fs_resolve(argv[1]);

    if (n == NULL)
    {
        struct node *dir;
        char name[FS_NAME_MAX + 1];

        int r = fs_split_path(argv[1], &dir, name);
        if (r == FS_OK) r = fs_create(dir, name, false, &n);
        if (r != FS_OK)
        {
            console_write("write");
            console_write(": ");
            console_writeline(fs_strerror(r));
            return;
        }
    }
    //Data

    int cursor_x = 0;
    int cursor_y = 0;

    char inputkey = '0';

    int console_rows = 0;
    int console_columns = 0;

    console_get_size(&console_rows, &console_columns);

    char *rawdata = n->data;

    if (rawdata == NULL) {
        rawdata = "\0";
    }

    char *items[128] = {0};

    for (int i = 0; i < 128; i++)
    {
        items[i] = kmalloc(128);
        items[i][0] = '\0';
    }

    char currentline[128];

    size_t max_lines = sizeof items / sizeof items[0];
    size_t testlen = kstrlen(rawdata);
    size_t count = 0;
    size_t line_len = 0;

    //Print initial file
    for (size_t i = 0; i < testlen && count < max_lines; i++) {
        if (rawdata[i] != '\n' && rawdata[i] != '>') {
            if (line_len < sizeof currentline - 1) {      // leave room for '\0'
                currentline[line_len++] = rawdata[i];
            }
        } else {
            items[count] = copy_line(currentline, line_len);
            if (items[count] == NULL) break;              // out of memory
            count++;
            line_len = 0;
        }
    }

    // Last line without a trailing '\n'.
    if (line_len > 0 && count < max_lines) {
        items[count] = copy_line(currentline, line_len);
        if (items[count] != NULL) count++;
    }

    
    console_clear();
    for (int i = 0; i < count; i++)
    {
        display_line(items[i], i, cursor_x, cursor_y);
    }

    // every exit path of the editor:
    for (size_t i = 0; i < count; i++) kfree(items[i]); 

    //File Editor

    //Loop

    bool exit = false;
    while (!exit)
    {
        // Get key

        keyboard_event_t inputkey = console_readkey();
        
        // if keys are arrows or control switch to relevant functions
        if (inputkey.type != KEY_CHAR)
        {
            switch (inputkey.type)
            {
                case KEY_DOWN:
                inputkey.character = 0x28;
                break;
                case KEY_UP:
                inputkey.character = 0x26;
                break;
                case KEY_LEFT:
                inputkey.character = 0x25;
                break;
                case KEY_RIGHT:
                inputkey.character = 0x27;
                break;
                default:
                break;
            }
            //console_set_cursor(cursor_x + 1, cursor_y);
            //console_putc('c');
            //console_set_cursor(cursor_x + 1, cursor_y);
            special_control(inputkey.character, &cursor_x, &cursor_y, items, &console_rows, &console_columns);
            
            // delete key
            
            // enter key
            
            // Arrow keys and control keys
            //console_write_hex(inputkey.character);
            continue;
        }
        //console_write_hex(inputkey.character);
    
        // if keys are regular, insert key, move cursor x forwards by one, if cursor x is at max, move cursor y and reset cursor x to zero

        // Split line into two strings being before and after cursor_x

        // Insert Key

        // Fuse strings

        // Set Line to the fused string

        // Check if cursor_x is at its maximum

        // if yes prevent else continue.
    }




}