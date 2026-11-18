#include <pmm.h>
#include <mem.h>
#include <limine.h>
#include <stddef.h>

// Never hand out anything below 1 MiB (legacy hardware uses it).
#define LOW_LIMIT      0x100000ULL
#define LOW_LIMIT_PAGE (LOW_LIMIT / PAGE_SIZE)

static uint8_t *bitmap = NULL;      // 1 bit per page: 1 = used, 0 = free
static uint64_t bitmap_pages = 0;   // pages covered by the bitmap
static uint64_t managed_pages = 0;  // usable pages above 1 MiB
static uint64_t free_count = 0;
static uint64_t search_hint = LOW_LIMIT_PAGE;

static inline void set_bit(uint64_t page)
{
    bitmap[page / 8] |= (uint8_t)(1u << (page % 8));
}

static inline void clear_bit(uint64_t page)
{
    bitmap[page / 8] &= (uint8_t)~(1u << (page % 8));
}

static inline bool test_bit(uint64_t page)
{
    return (bitmap[page / 8] >> (page % 8)) & 1;
}

bool pmm_init(void)
{
    uint64_t regions = mem_region_count();

    // 1. Highest usable address decides how many pages the bitmap covers.
    uint64_t highest = 0;
    for (uint64_t i = 0; i < regions; i++) {
        struct limine_memmap_entry *e = mem_region(i);
        if (e->type != LIMINE_MEMMAP_USABLE) continue;
        if (e->base + e->length > highest) highest = e->base + e->length;
    }
    if (highest <= LOW_LIMIT) return false;

    bitmap_pages = highest / PAGE_SIZE;
    uint64_t bitmap_bytes = (bitmap_pages + 7) / 8;
    uint64_t bitmap_phys_pages = (bitmap_bytes + PAGE_SIZE - 1) / PAGE_SIZE;

    // 2. Find a usable region (above 1 MiB) big enough to hold the bitmap.
    uint64_t bitmap_phys = 0;
    for (uint64_t i = 0; i < regions; i++) {
        struct limine_memmap_entry *e = mem_region(i);
        if (e->type != LIMINE_MEMMAP_USABLE) continue;
        if (e->base < LOW_LIMIT) continue;
        if (e->length >= bitmap_phys_pages * PAGE_SIZE) {
            bitmap_phys = e->base;
            break;
        }
    }
    if (bitmap_phys == 0) return false;

    bitmap = phys_to_virt(bitmap_phys);

    // 3. Start with every page marked used.
    for (uint64_t i = 0; i < bitmap_bytes; i++) bitmap[i] = 0xFF;

    // 4. Free every usable page above 1 MiB.
    managed_pages = 0;
    free_count = 0;
    for (uint64_t i = 0; i < regions; i++) {
        struct limine_memmap_entry *e = mem_region(i);
        if (e->type != LIMINE_MEMMAP_USABLE) continue;

        uint64_t start = e->base < LOW_LIMIT ? LOW_LIMIT : e->base;
        uint64_t end = e->base + e->length;

        for (uint64_t addr = start; addr + PAGE_SIZE <= end; addr += PAGE_SIZE) {
            clear_bit(addr / PAGE_SIZE);
            managed_pages++;
            free_count++;
        }
    }

    // 5. The bitmap's own pages are in use.
    for (uint64_t p = 0; p < bitmap_phys_pages; p++) {
        set_bit(bitmap_phys / PAGE_SIZE + p);
        free_count--;
    }

    search_hint = LOW_LIMIT_PAGE;
    return true;
}

uint64_t pmm_alloc_page(void)
{
    if (free_count == 0) return 0;

    // Scan from the last allocation, wrapping around once.
    for (uint64_t n = 0; n < bitmap_pages; n++) {
        uint64_t p = search_hint + n;
        if (p >= bitmap_pages) p -= bitmap_pages;

        if (!test_bit(p)) {
            set_bit(p);
            free_count--;
            search_hint = p + 1;
            return p * PAGE_SIZE;
        }
    }
    return 0;
}

uint64_t pmm_alloc_contiguous(uint64_t count)
{
    if (count == 0 || count > free_count) return 0;

    uint64_t run = 0;
    for (uint64_t p = LOW_LIMIT_PAGE; p < bitmap_pages; p++) {
        if (test_bit(p)) {
            run = 0;
            continue;
        }

        run++;
        if (run == count) {
            uint64_t start = p - count + 1;
            for (uint64_t i = start; i <= p; i++) set_bit(i);
            free_count -= count;
            return start * PAGE_SIZE;
        }
    }
    return 0;
}

void pmm_free_page(uint64_t phys)
{
    if (phys % PAGE_SIZE != 0) return;

    uint64_t p = phys / PAGE_SIZE;
    if (p < LOW_LIMIT_PAGE || p >= bitmap_pages) return;
    if (!test_bit(p)) return;               // already free (double free)

    clear_bit(p);
    free_count++;
    if (p < search_hint) search_hint = p;
}

uint64_t pmm_total_pages(void)
{
    return managed_pages;
}

uint64_t pmm_free_pages(void)
{
    return free_count;
}