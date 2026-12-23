#include "core/vmm.h"

#include <stdint.h>

#define VMM_BACKEND_MEMORY_REGION_CAPACITY 128

static const char *memory_region_type_name(backend_memory_region_type_t type)
{
    switch(type)
    {
        case BACKEND_MEMORY_REGION_USABLE:
            return "usable";
        case BACKEND_MEMORY_REGION_RESERVED:
            return "reserved";
        case BACKEND_MEMORY_REGION_BACKEND_RESERVED:
            return "backend-reserved";
        default:
            return NULL;
    }
}

static backend_status_t validate_memory_map(
    const backend_memory_map_t *memory_map)
{
    if(memory_map == NULL ||
       memory_map->abi_version != BACKEND_CONTRACT_ABI_VERSION ||
       memory_map->struct_size < sizeof(*memory_map) ||
       memory_map->page_size == 0 ||
       memory_map->region_count > memory_map->region_capacity ||
       (memory_map->region_count != 0 && memory_map->regions == NULL))
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    return BACKEND_STATUS_OK;
}

backend_status_t setup_virtual_mem(vmm_virtual_memory_layout_t *layout_out)
{
    if(layout_out == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    backend_memory_region_t memory_regions[
        VMM_BACKEND_MEMORY_REGION_CAPACITY];
    backend_memory_map_t memory_map = {
        .abi_version = BACKEND_CONTRACT_ABI_VERSION,
        .struct_size = sizeof(memory_map),
        .regions = memory_regions,
        .region_capacity = VMM_BACKEND_MEMORY_REGION_CAPACITY
    };
    backend_status_t status = backend_get_memory_map(&memory_map);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }
    status = validate_memory_map(&memory_map);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    uint32_t virtual_address_bits;
    status = backend_get_virtual_address_bits(&virtual_address_bits);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }
    if(virtual_address_bits == 0 || virtual_address_bits >= 64 ||
       memory_map.virtual_address_bits != virtual_address_bits)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    uint64_t physical_address_span = 0;
    uint64_t kernel_reserved_size = 0;
    for(size_t index = 0; index < memory_map.region_count; ++index)
    {
        const backend_memory_region_t *region = &memory_map.regions[index];
        if(memory_region_type_name(region->type) == NULL ||
           region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        uint64_t region_end = region->base + region->length;
        if(region_end > physical_address_span)
        {
            physical_address_span = region_end;
        }
        if(region->type == BACKEND_MEMORY_REGION_RESERVED)
        {
            if(kernel_reserved_size > UINT64_MAX - region->length)
            {
                return BACKEND_STATUS_BAD_ADDRESS;
            }
            kernel_reserved_size += region->length;
        }
    }

    uint64_t virtual_address_space_size = UINT64_C(1) <<
        virtual_address_bits;
    if(physical_address_span == 0 ||
       virtual_address_space_size <= VMM_TB_SIZE ||
       kernel_reserved_size > VMM_TB_SIZE ||
       memory_map.direct_map_base > UINT64_MAX - physical_address_span)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    uint64_t kernel_region_end = VMM_TB_SIZE;
    uint64_t kernel_region_base = kernel_region_end - kernel_reserved_size;
    uint64_t direct_map_end = memory_map.direct_map_base +
        physical_address_span;
    if(direct_map_end > kernel_region_base)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    uint64_t remainder_size = virtual_address_space_size - kernel_region_end;
    uint64_t half_remainder = remainder_size / 2;
    uint64_t task_region_end = kernel_region_end + half_remainder;
    uint64_t lower_tb_boundary = task_region_end -
        (task_region_end % VMM_TB_SIZE);
    uint64_t upper_tb_boundary = lower_tb_boundary + VMM_TB_SIZE;
    if(task_region_end - lower_tb_boundary >= VMM_TB_SIZE / 2 &&
       upper_tb_boundary <= virtual_address_space_size)
    {
        task_region_end = upper_tb_boundary;
    }
    else
    {
        task_region_end = lower_tb_boundary;
    }
    if(task_region_end <= kernel_region_end ||
       task_region_end >= virtual_address_space_size)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    vmm_virtual_memory_layout_t layout = {
        .virtual_address_bits = virtual_address_bits,
        .region_count = VMM_VIRTUAL_REGION_COUNT,
        .regions = {
            [0] = {
                .type = VMM_VIRTUAL_REGION_DIRECT_MAP,
                .base = memory_map.direct_map_base,
                .length = physical_address_span
            },
            [1] = {
                .type = VMM_VIRTUAL_REGION_HARDWARE_MMIO,
                .base = direct_map_end,
                .length = kernel_region_base - direct_map_end
            },
            [2] = {
                .type = VMM_VIRTUAL_REGION_KERNEL_RESERVED,
                .base = kernel_region_base,
                .length = kernel_reserved_size
            },
            [3] = {
                .type = VMM_VIRTUAL_REGION_TASKS,
                .base = kernel_region_end,
                .length = task_region_end - kernel_region_end
            },
            [4] = {
                .type = VMM_VIRTUAL_REGION_EVENT_QUEUES,
                .base = task_region_end,
                .length = virtual_address_space_size - task_region_end
            }
        }
    };

    *layout_out = layout;
    return BACKEND_STATUS_OK;
}

backend_status_t vmm_get_reserved_memory(
    const backend_memory_map_t *memory_map,
    backend_memory_region_t *reserved_regions,
    size_t reserved_region_capacity,
    size_t *reserved_region_count_out,
    uint64_t *reserved_bytes_out)
{
    backend_status_t status = validate_memory_map(memory_map);
    if(status != BACKEND_STATUS_OK || reserved_region_count_out == NULL ||
       reserved_bytes_out == NULL ||
       (reserved_region_capacity != 0 && reserved_regions == NULL))
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    size_t reserved_region_count = 0;
    uint64_t reserved_bytes = 0;
    for(size_t index = 0; index < memory_map->region_count; ++index)
    {
        const backend_memory_region_t *region = &memory_map->regions[index];
        if((region->type != BACKEND_MEMORY_REGION_USABLE &&
            region->type != BACKEND_MEMORY_REGION_RESERVED &&
            region->type != BACKEND_MEMORY_REGION_BACKEND_RESERVED) ||
           region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        if(region->type != BACKEND_MEMORY_REGION_USABLE)
        {
            if(reserved_bytes > UINT64_MAX - region->length)
            {
                return BACKEND_STATUS_BAD_ADDRESS;
            }
            reserved_bytes += region->length;
            ++reserved_region_count;
        }
    }

    *reserved_region_count_out = reserved_region_count;
    *reserved_bytes_out = reserved_bytes;
    if(reserved_region_capacity < reserved_region_count)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    size_t destination_index = 0;
    for(size_t index = 0; index < memory_map->region_count; ++index)
    {
        const backend_memory_region_t *region = &memory_map->regions[index];
        if(region->type != BACKEND_MEMORY_REGION_USABLE)
        {
            reserved_regions[destination_index++] = *region;
        }
    }

    return BACKEND_STATUS_OK;
}
