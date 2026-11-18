#pragma once
#include <stddef.h>

size_t kstrlen(const char *s);
int kstrcmp(const char *a, const char *b);   // 0 if equal

// Splits line in place into words. Returns the word count (argc).
int split_args(char *line, char **argv, int max_args);