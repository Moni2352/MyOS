#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PAGE_SIZE 4096ULL

// Builds the allocator from the memory map. Returns false on failure.
bool pmm_init(void);

// Return a page's physical address, or 0 on failure.
uint64_t pmm_alloc_page(void);
uint64_t pmm_alloc_contiguous(uint64_t count);
void     pmm_free_page(uint64_t phys);

// Stats (in pages).
uint64_t pmm_total_pages(void);   // pages the allocator manages
uint64_t pmm_free_pages(void);