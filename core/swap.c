#include "backend/memory.h"
#include "backend/debugging.h"
#include "core/errno.h"
#include "core/swap.h"

#include <stddef.h>
#include <stdint.h>

static unsigned char *physical_memory_base;
static Page_t *physical_page_map;
static size_t physical_page_count;
static size_t physical_page_size_bytes;
static size_t first_allocatable_page;
static int allocator_ready;

static void pretty_print_page_map(void)
{
    size_t free_pages = 0;
    size_t used_pages = 0;

    for(size_t i = first_allocatable_page; i < physical_page_count; ++i)
    {
        if(physical_page_map[i].used == 0)
        {
            ++free_pages;
        }
        else
        {
            ++used_pages;
        }
    }

    printk("Physical memory page map (%u-byte pages):\n",
        (unsigned int)physical_page_size_bytes);
    printk("  Paged section: %llu pages\n",
        (unsigned long long)(free_pages + used_pages));
    printk("  Free: %llu pages\n", (unsigned long long)free_pages);
    printk("  Used: %llu pages\n", (unsigned long long)used_pages);
}

int setup_memory(void *physical_memory)
{
    if(physical_memory == NULL)
    {
        return -ENOMEM;
    }

    unsigned char *memory_base = physical_memory;
    DiskDescriptor_t *memory_descriptor = (DiskDescriptor_t *)(memory_base + MEM_INFO);
    size_t page_size = memory_descriptor->frame_size;
    size_t page_count = memory_descriptor->frames;

    if(page_size == 0 || page_count == 0)
    {
        return -ENOMEM;
    }

    uint64_t memory_size = (uint64_t)page_size * page_count;
    uint64_t page_map_size = (uint64_t)page_count * sizeof(Page_t);
    if(memory_size < PHYSICAL_MEM_MAP ||
       page_map_size > memory_size - PHYSICAL_MEM_MAP)
    {
        return -ENOMEM;
    }

    size_t first_free = ((size_t)PHYS_PAGED_MEM + page_size - 1) / page_size;
    if(first_free >= page_count)
    {
        return -ENOMEM;
    }

    Page_t *page_map = (Page_t *)(memory_base + PHYSICAL_MEM_MAP);
    for(size_t i = 0; i < page_count; ++i)
    {
        page_map[i].used = i < first_free;
        for(size_t byte = 0; byte < sizeof(page_map[i].reserved); ++byte)
        {
            page_map[i].reserved[byte] = 0;
        }
    }

    physical_memory_base = memory_base;
    physical_page_map = page_map;
    physical_page_count = page_count;
    physical_page_size_bytes = page_size;
    first_allocatable_page = first_free;
    allocator_ready = 1;
    pretty_print_page_map();
    return 0;
}

uint32_t memory_page_size(void)
{
    return allocator_ready ? (uint32_t)physical_page_size_bytes : 0;
}

void *physical_memory_buffer(void)
{
    return allocator_ready ? physical_memory_base : NULL;
}

void *new_page(void)
{
    if(!allocator_ready)
    {
        return (void *)(intptr_t)-ENOMEM;
    }

    for(size_t i = first_allocatable_page; i < physical_page_count; ++i)
    {
        if(physical_page_map[i].used == 0)
        {
            physical_page_map[i].used = 1;
            return physical_memory_base + i * physical_page_size_bytes;
        }
    }

    return (void *)(intptr_t)-ENOMEM;
}

void free_page(void *page)
{
    if(!allocator_ready || page == NULL)
    {
        return;
    }

    uintptr_t base = (uintptr_t)physical_memory_base;
    uintptr_t address = (uintptr_t)page;
    uintptr_t first_page_address = base + first_allocatable_page * physical_page_size_bytes;
    uintptr_t memory_end = base + physical_page_count * physical_page_size_bytes;
    if(address < first_page_address || address >= memory_end)
    {
        return;
    }

    uintptr_t offset = address - base;
    if(offset % physical_page_size_bytes != 0)
    {
        return;
    }

    size_t page_index = offset / physical_page_size_bytes;
    physical_page_map[page_index].used = 0;
}
