#include "helpers/vmm_helpers.h"

#include <stdint.h>

static const char *virtual_region_name(vmm_virtual_region_type_t type)
{
    switch(type)
    {
        case VMM_VIRTUAL_REGION_DIRECT_MAP:
            return "Direct Map";
        case VMM_VIRTUAL_REGION_HARDWARE_MMIO:
            return "Hardware Memory Mapped IO";
        case VMM_VIRTUAL_REGION_KERNEL_RESERVED:
            return "Kernel Reserved";
        case VMM_VIRTUAL_REGION_TASKS:
            return "Task Region";
        case VMM_VIRTUAL_REGION_EVENT_QUEUES:
            return "Event Queue Region";
        default:
            return NULL;
    }
}

backend_status_t vmm_debug_dump_virtual_layout(
    const vmm_virtual_memory_layout_t *layout)
{
    if(layout == NULL ||
       layout->virtual_address_bits == 0 ||
       layout->virtual_address_bits >= 64 ||
       layout->region_count > VMM_VIRTUAL_REGION_COUNT)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    if(printk("Virtual memory layout (%u-bit addresses):\n",
        layout->virtual_address_bits) < 0)
    {
        return BACKEND_STATUS_IO_ERROR;
    }

    for(size_t index = 0; index < layout->region_count; ++index)
    {
        const vmm_virtual_region_t *region = &layout->regions[index];
        const char *name = virtual_region_name(region->type);
        if(name == NULL || region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        if(printk("  %s: [0x%llx, 0x%llx), %llu bytes\n",
            name, (unsigned long long)region->base,
            (unsigned long long)(region->base + region->length),
            (unsigned long long)region->length) < 0)
        {
            return BACKEND_STATUS_IO_ERROR;
        }
    }

    return BACKEND_STATUS_OK;
}
