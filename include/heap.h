#pragma once
#include <stddef.h>
#include <stdbool.h>

// Reserves `pages` contiguous 4 KB pages for the heap. Returns false on failure.
bool heap_init(size_t pages);

void *kmalloc(size_t size);   // returns NULL on failure, 16-byte aligned
void *kzalloc(size_t size);   // same, but zeroed
void  kfree(void *ptr);       // kfree(NULL) is fine

size_t heap_total_bytes(void);
size_t heap_used_bytes(void);