#pragma once
#include <stdint.h>
#include <limine.h>

void mem_init(struct limine_memmap_response *map, uint64_t hhdm_offset);

// Physical <-> virtual through Limine's higher half direct map.
void    *phys_to_virt(uint64_t phys);
uint64_t virt_to_phys(void *virt);

// Access to the memory map.
uint64_t                    mem_region_count(void);
struct limine_memmap_entry *mem_region(uint64_t index);

// Prints the HHDM offset and every region (debug).
void mem_print_map(void);