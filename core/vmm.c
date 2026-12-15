#include "backend/memory.h"
#include "core/errno.h"
#include "core/swap.h"
#include "core/vmm.h"

#include <stddef.h>
#include <stdint.h>

/* Current Linux backing: 128 MiB physical memory divided into 4 KiB pages. */
#define VMM_MAX_TRACKED_PAGES 32768
#define VMM_MAX_FREE_RANGES (VMM_MAX_TRACKED_PAGES + 1)

#define MAP_SLOT_FREE 0
#define MAP_SLOT_PENDING 1
#define MAP_SLOT_ACTIVE 2

typedef struct FreeRange {
    uint64_t start;
    uint64_t size;
    int32_t next;
    int32_t next_free;
    uint8_t in_use;
} FreeRange_t;

typedef struct PageMapping {
    virtual_address_t virtual_page;
    virtual_address_t allocation_base;
    void *physical_page;
    uint32_t allocation_page_count;
    int32_t next_free;
    uint8_t state;
} PageMapping_t;

static FreeRange_t free_range_nodes[VMM_MAX_FREE_RANGES];
static PageMapping_t page_mappings[VMM_MAX_TRACKED_PAGES];
static int32_t free_range_head = -1;
static int32_t free_range_node_pool = -1;
static int32_t mapping_node_pool = -1;
static uint64_t vmm_page_size;
static int vmm_initialized;

static int initialize_vmm(void)
{
    if(vmm_initialized)
    {
        return 0;
    }

    uint32_t page_size = memory_page_size();
    if(page_size == 0)
    {
        return -ENOMEM;
    }

    uint64_t range_start = VM_TASK_START;
    uint64_t range_end = VM_EVENT_Q;
    range_start = ((range_start + page_size - 1) / page_size) * page_size;
    range_end = (range_end / page_size) * page_size;
    if(range_end <= range_start)
    {
        return -ENOMEM;
    }

    for(int32_t i = 0; i < VMM_MAX_FREE_RANGES; ++i)
    {
        free_range_nodes[i].next_free =
            (i + 1 < VMM_MAX_FREE_RANGES) ? i + 1 : -1;
    }
    free_range_node_pool = 1;
    free_range_nodes[0].start = range_start;
    free_range_nodes[0].size = range_end - range_start;
    free_range_nodes[0].next = -1;
    free_range_nodes[0].in_use = 1;
    free_range_head = 0;

    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        page_mappings[i].state = MAP_SLOT_FREE;
        page_mappings[i].next_free =
            (i + 1 < VMM_MAX_TRACKED_PAGES) ? i + 1 : -1;
    }
    mapping_node_pool = 0;
    vmm_page_size = page_size;
    vmm_initialized = 1;
    return 0;
}

static int32_t acquire_range_node(void)
{
    if(free_range_node_pool < 0)
    {
        return -1;
    }

    int32_t node = free_range_node_pool;
    free_range_node_pool = free_range_nodes[node].next_free;
    free_range_nodes[node].next = -1;
    free_range_nodes[node].in_use = 1;
    return node;
}

static void release_range_node(int32_t node)
{
    free_range_nodes[node].in_use = 0;
    free_range_nodes[node].next = -1;
    free_range_nodes[node].next_free = free_range_node_pool;
    free_range_node_pool = node;
}

static int32_t acquire_mapping_node(void)
{
    if(mapping_node_pool < 0)
    {
        return -1;
    }

    int32_t node = mapping_node_pool;
    mapping_node_pool = page_mappings[node].next_free;
    page_mappings[node].state = MAP_SLOT_PENDING;
    return node;
}

static void release_mapping_node(int32_t node)
{
    page_mappings[node].state = MAP_SLOT_FREE;
    page_mappings[node].physical_page = NULL;
    page_mappings[node].next_free = mapping_node_pool;
    mapping_node_pool = node;
}

static int add_free_range(uint64_t start, uint64_t size)
{
    int32_t previous = -1;
    int32_t current = free_range_head;
    while(current >= 0 && free_range_nodes[current].start < start)
    {
        previous = current;
        current = free_range_nodes[current].next;
    }

    uint64_t end = start + size;
    if((previous >= 0 &&
        free_range_nodes[previous].start + free_range_nodes[previous].size > start) ||
       (current >= 0 && end > free_range_nodes[current].start))
    {
        return -ENOMEM;
    }

    int joins_previous = previous >= 0 &&
        free_range_nodes[previous].start + free_range_nodes[previous].size == start;
    int joins_current = current >= 0 && end == free_range_nodes[current].start;

    if(joins_previous)
    {
        free_range_nodes[previous].size += size;
        if(joins_current)
        {
            free_range_nodes[previous].size += free_range_nodes[current].size;
            free_range_nodes[previous].next = free_range_nodes[current].next;
            release_range_node(current);
        }
        return 0;
    }

    if(joins_current)
    {
        free_range_nodes[current].start = start;
        free_range_nodes[current].size += size;
        return 0;
    }

    int32_t node = acquire_range_node();
    if(node < 0)
    {
        return -ENOMEM;
    }

    free_range_nodes[node].start = start;
    free_range_nodes[node].size = size;
    free_range_nodes[node].next = current;
    if(previous >= 0)
    {
        free_range_nodes[previous].next = node;
    }
    else
    {
        free_range_head = node;
    }
    return 0;
}

static void rollback_pending_mappings(virtual_address_t allocation_base)
{
    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        PageMapping_t *mapping = &page_mappings[i];
        if(mapping->state == MAP_SLOT_PENDING &&
           mapping->allocation_base == allocation_base)
        {
            free_page(mapping->physical_page);
            release_mapping_node(i);
        }
    }
}

virtual_address_t allocate_range(uint64_t size)
{
    if(size == 0 || initialize_vmm() < 0 ||
       size > UINT64_MAX - (vmm_page_size - 1))
    {
        return -ENOMEM;
    }

    uint64_t page_count = (size + vmm_page_size - 1) / vmm_page_size;
    if(page_count == 0 || page_count > VMM_MAX_TRACKED_PAGES)
    {
        return -ENOMEM;
    }
    uint64_t allocated_size = page_count * vmm_page_size;

    int32_t range_node = free_range_head;
    while(range_node >= 0 && free_range_nodes[range_node].size < allocated_size)
    {
        range_node = free_range_nodes[range_node].next;
    }
    if(range_node < 0)
    {
        return -ENOMEM;
    }

    uint64_t range_start = free_range_nodes[range_node].start;
    virtual_address_t allocation_base = (virtual_address_t)range_start;

    for(uint64_t i = 0; i < page_count; ++i)
    {
        void *physical_page = new_page();
        if(physical_page == NULL || (intptr_t)physical_page == -ENOMEM)
        {
            rollback_pending_mappings(allocation_base);
            return -ENOMEM;
        }

        int32_t mapping_node = acquire_mapping_node();
        if(mapping_node < 0)
        {
            free_page(physical_page);
            rollback_pending_mappings(allocation_base);
            return -ENOMEM;
        }

        PageMapping_t *mapping = &page_mappings[mapping_node];
        mapping->virtual_page = allocation_base + (virtual_address_t)(i * vmm_page_size);
        mapping->allocation_base = allocation_base;
        mapping->physical_page = physical_page;
        mapping->allocation_page_count = (uint32_t)page_count;
    }

    if(free_range_nodes[range_node].size == allocated_size)
    {
        int32_t previous = -1;
        int32_t current = free_range_head;
        while(current != range_node)
        {
            previous = current;
            current = free_range_nodes[current].next;
        }

        if(previous >= 0)
        {
            free_range_nodes[previous].next = free_range_nodes[range_node].next;
        }
        else
        {
            free_range_head = free_range_nodes[range_node].next;
        }
        release_range_node(range_node);
    }
    else
    {
        free_range_nodes[range_node].start += allocated_size;
        free_range_nodes[range_node].size -= allocated_size;
    }

    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        if(page_mappings[i].state == MAP_SLOT_PENDING &&
           page_mappings[i].allocation_base == allocation_base)
        {
            page_mappings[i].state = MAP_SLOT_ACTIVE;
        }
    }

    return allocation_base;
}

int free_range(virtual_address_t address)
{
    if(address < 0 || initialize_vmm() < 0)
    {
        return -ENOMEM;
    }

    uint32_t page_count = 0;
    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        if(page_mappings[i].state == MAP_SLOT_ACTIVE &&
           page_mappings[i].allocation_base == address)
        {
            page_count = page_mappings[i].allocation_page_count;
            break;
        }
    }
    if(page_count == 0)
    {
        return -ENOMEM;
    }

    uint64_t range_size = (uint64_t)page_count * vmm_page_size;
    if(add_free_range((uint64_t)address, range_size) < 0)
    {
        return -ENOMEM;
    }

    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        PageMapping_t *mapping = &page_mappings[i];
        if(mapping->state == MAP_SLOT_ACTIVE && mapping->allocation_base == address)
        {
            free_page(mapping->physical_page);
            release_mapping_node(i);
        }
    }

    return 0;
}

uint64_t remaining_mem(void)
{
    if(initialize_vmm() < 0)
    {
        return 0;
    }

    uint64_t free_bytes = 0;
    for(int32_t range = free_range_head; range >= 0;
        range = free_range_nodes[range].next)
    {
        free_bytes += free_range_nodes[range].size;
    }
    return free_bytes;
}

void *virtual_address_to_physical(virtual_address_t address)
{
    if(address < 0 || initialize_vmm() < 0)
    {
        return NULL;
    }

    uint64_t virtual_address = (uint64_t)address;
    // virtual_address >= VM_PASSTHROUGH &&
    if(virtual_address < VM_TASK_START)
    {
        unsigned char *physical_memory = physical_memory_buffer();
        if(physical_memory == NULL)
        {
            return NULL;
        }
        return physical_memory + (virtual_address - VM_PASSTHROUGH);
    }

    uint64_t virtual_page = virtual_address - virtual_address % vmm_page_size;
    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        PageMapping_t *mapping = &page_mappings[i];
        if(mapping->state == MAP_SLOT_ACTIVE &&
           (uint64_t)mapping->virtual_page == virtual_page)
        {
            uint64_t page_offset = virtual_address - virtual_page;
            return (unsigned char *)mapping->physical_page + page_offset;
        }
    }
    return NULL;
}

virtual_address_t physical_to_virtual_address(const void *physical_address)
{
    if(physical_address == NULL || initialize_vmm() < 0)
    {
        return -ENOMEM;
    }

    uintptr_t address = (uintptr_t)physical_address;
    uintptr_t physical_memory = (uintptr_t)physical_memory_buffer();
    uint64_t passthrough_size = VM_TASK_START - VM_PASSTHROUGH;
    if(address >= physical_memory && address - physical_memory < passthrough_size)
    {
        return (virtual_address_t)(VM_PASSTHROUGH + (address - physical_memory));
    }

    for(int32_t i = 0; i < VMM_MAX_TRACKED_PAGES; ++i)
    {
        PageMapping_t *mapping = &page_mappings[i];
        if(mapping->state != MAP_SLOT_ACTIVE)
        {
            continue;
        }

        uintptr_t physical_page = (uintptr_t)mapping->physical_page;
        if(address >= physical_page && address - physical_page < vmm_page_size)
        {
            return mapping->virtual_page + (virtual_address_t)(address - physical_page);
        }
    }
    return -ENOMEM;
}
