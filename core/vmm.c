#include "core/vmm.h"

#include <stdint.h>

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
            region->type != BACKEND_MEMORY_REGION_RESERVED) ||
           region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        if(region->type == BACKEND_MEMORY_REGION_RESERVED)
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
        if(region->type == BACKEND_MEMORY_REGION_RESERVED)
        {
            reserved_regions[destination_index++] = *region;
        }
    }

    return BACKEND_STATUS_OK;
}
