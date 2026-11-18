#include <mem.h>
#include <console.h>
#include <stddef.h>

static uint64_t hhdm = 0;
static struct limine_memmap_response *memmap = NULL;

static const char *type_names[] = {
    "usable",
    "reserved",
    "acpi reclaimable",
    "acpi nvs",
    "bad memory",
    "bootloader reclaimable",
    "kernel/modules",
    "framebuffer",
};

static const char *type_name(uint64_t type)
{
    if (type < sizeof(type_names) / sizeof(type_names[0])) {
        return type_names[type];
    }
    return "unknown";
}

void mem_init(struct limine_memmap_response *map, uint64_t hhdm_offset)
{
    memmap = map;
    hhdm = hhdm_offset;
}

void *phys_to_virt(uint64_t phys)
{
    return (void *)(phys + hhdm);
}

uint64_t virt_to_phys(void *virt)
{
    return (uint64_t)virt - hhdm;
}

uint64_t mem_region_count(void)
{
    return memmap ? memmap->entry_count : 0;
}

struct limine_memmap_entry *mem_region(uint64_t index)
{
    if (memmap == NULL || index >= memmap->entry_count) return NULL;
    return memmap->entries[index];
}

void mem_print_map(void)
{
    console_write("HHDM offset: ");
    console_write_hex(hhdm);
    console_putc('\n');

    for (uint64_t i = 0; i < mem_region_count(); i++) {
        struct limine_memmap_entry *e = mem_region(i);

        console_write_hex(e->base);
        console_write(" ");
        console_write_hex(e->length);
        console_write(" ");
        console_writeline(type_name(e->type));
    }
}