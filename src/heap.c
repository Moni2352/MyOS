#include <heap.h>
#include <pmm.h>
#include <mem.h>
#include <stdint.h>

struct block {
    size_t size;            // payload size in bytes (multiple of 16)
    struct block *next;     // next block in address order
    bool free;
} __attribute__((aligned(16)));

#define HDR        sizeof(struct block)   // 32, so payloads stay 16-byte aligned
#define MIN_SPLIT  16

static uint8_t *heap_start = NULL;
static uint8_t *heap_end = NULL;
static struct block *first = NULL;
static size_t used = 0;

bool heap_init(size_t pages)
{
    uint64_t phys = pmm_alloc_contiguous(pages);
    if (phys == 0) return false;

    heap_start = phys_to_virt(phys);
    heap_end = heap_start + pages * PAGE_SIZE;

    first = (struct block *)heap_start;
    first->size = pages * PAGE_SIZE - HDR;
    first->next = NULL;
    first->free = true;

    used = 0;
    return true;
}

void *kmalloc(size_t size)
{
    if (first == NULL || size == 0) return NULL;
    if (size > (size_t)(heap_end - heap_start)) return NULL;

    size = (size + 15) & ~(size_t)15;

    for (struct block *b = first; b != NULL; b = b->next) {
        if (!b->free || b->size < size) continue;

        // Split if the leftover can hold a header plus a useful payload.
        if (b->size >= size + HDR + MIN_SPLIT) {
            struct block *rest = (struct block *)((uint8_t *)b + HDR + size);
            rest->size = b->size - size - HDR;
            rest->next = b->next;
            rest->free = true;

            b->size = size;
            b->next = rest;
        }

        b->free = false;
        used += b->size;
        return (uint8_t *)b + HDR;
    }

    return NULL;
}

void *kzalloc(size_t size)
{
    uint8_t *p = kmalloc(size);
    if (p == NULL) return NULL;

    struct block *b = (struct block *)(p - HDR);
    for (size_t i = 0; i < b->size; i++) p[i] = 0;
    return p;
}

void kfree(void *ptr)
{
    if (ptr == NULL) return;

    uint8_t *p = ptr;
    if (p < heap_start + HDR || p >= heap_end) return;   // not from this heap

    struct block *b = (struct block *)(p - HDR);
    if (b->free) return;                                  // double free

    b->free = true;
    used -= b->size;

    // Merge runs of adjacent free blocks.
    struct block *c = first;
    while (c != NULL && c->next != NULL) {
        if (c->free && c->next->free) {
            c->size += HDR + c->next->size;
            c->next = c->next->next;
        } else {
            c = c->next;
        }
    }
}

size_t heap_total_bytes(void)
{
    return (size_t)(heap_end - heap_start);
}

size_t heap_used_bytes(void)
{
    return used;
}