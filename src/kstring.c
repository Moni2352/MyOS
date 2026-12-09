#include <kstring.h>

size_t kstrlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int kstrcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int split_args(char *line, char **argv, int max_args)
{
    int argc = 0;

    while (*line) {
        while (*line == ' ') {
            *line++ = '\0';              // end the previous word
        }
        if (*line == '\0') break;

        if (argc < max_args) argv[argc++] = line;   // start of a word

        while (*line && *line != ' ') line++;       // skip to its end
    }
    return argc;
}
