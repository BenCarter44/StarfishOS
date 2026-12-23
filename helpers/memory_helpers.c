#include "helpers/memory_helpers.h"

#include <stdint.h>

static int add_without_overflow(uint64_t *total, uint64_t amount)
{
    if(*total > UINT64_MAX - amount)
    {
        return 0;
    }
    *total += amount;
    return 1;
}

static backend_status_t validate_memory_map(const backend_memory_map_t *memory_map)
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

static uint64_t count_full_pages(backend_physical_address_t base,
    uint64_t length, uint64_t page_size)
{
    uint64_t end = base + length;
    uint64_t first_full_page = base / page_size;
    if(base % page_size != 0)
    {
        ++first_full_page;
    }
    uint64_t end_full_page = end / page_size;
    return end_full_page > first_full_page
        ? end_full_page - first_full_page
        : 0;
}

backend_status_t backend_memory_calculate_statistics(
    const backend_memory_map_t *memory_map,
    backend_memory_statistics_t *statistics_out)
{
    backend_status_t status = validate_memory_map(memory_map);
    if(status != BACKEND_STATUS_OK || statistics_out == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    backend_memory_statistics_t statistics = {
        .region_count = memory_map->region_count
    };

    for(size_t index = 0; index < memory_map->region_count; ++index)
    {
        const backend_memory_region_t *region = &memory_map->regions[index];
        if(memory_region_type_name(region->type) == NULL ||
           region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        if(!add_without_overflow(&statistics.total_bytes, region->length))
        {
            return BACKEND_STATUS_BAD_ADDRESS;
        }
        if((region->flags & BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED) != 0 &&
           !add_without_overflow(&statistics.directly_mapped_bytes,
               region->length))
        {
            return BACKEND_STATUS_BAD_ADDRESS;
        }

        uint64_t pages = count_full_pages(region->base, region->length,
            memory_map->page_size);
        if(region->type == BACKEND_MEMORY_REGION_USABLE)
        {
            if(!add_without_overflow(&statistics.usable_bytes, region->length) ||
               !add_without_overflow(&statistics.usable_pages, pages))
            {
                return BACKEND_STATUS_BAD_ADDRESS;
            }
        }
        else if(region->type == BACKEND_MEMORY_REGION_RESERVED)
        {
            if(!add_without_overflow(&statistics.reserved_bytes, region->length) ||
               !add_without_overflow(&statistics.reserved_pages, pages))
            {
                return BACKEND_STATUS_BAD_ADDRESS;
            }
        }
        else if(!add_without_overflow(&statistics.backend_reserved_bytes,
                    region->length) ||
                !add_without_overflow(&statistics.backend_reserved_pages, pages))
        {
            return BACKEND_STATUS_BAD_ADDRESS;
        }
    }

    *statistics_out = statistics;
    return BACKEND_STATUS_OK;
}

backend_status_t backend_memory_debug_dump_layout(
    const backend_memory_map_t *memory_map)
{
    backend_status_t status = validate_memory_map(memory_map);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    if(printk("Memory layout: page size %llu, physical address bits %u, "
        "virtual address bits %u, direct-map base 0x%llx\n",
        (unsigned long long)memory_map->page_size,
        memory_map->physical_address_bits,
        memory_map->virtual_address_bits,
        (unsigned long long)memory_map->direct_map_base) < 0)
    {
        return BACKEND_STATUS_IO_ERROR;
    }

    for(size_t index = 0; index < memory_map->region_count; ++index)
    {
        const backend_memory_region_t *region = &memory_map->regions[index];
        const char *type = memory_region_type_name(region->type);
        if(type == NULL || region->length > UINT64_MAX - region->base)
        {
            return BACKEND_STATUS_INVALID_ARGUMENT;
        }

        const char *mapping =
            (region->flags & BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED) != 0
                ? "direct-mapped"
                : "not-direct-mapped";
        if(printk("  [%llu] %s: [0x%llx, 0x%llx), %s\n",
            (unsigned long long)index, type,
            (unsigned long long)region->base,
            (unsigned long long)(region->base + region->length), mapping) < 0)
        {
            return BACKEND_STATUS_IO_ERROR;
        }
    }

    return BACKEND_STATUS_OK;
}

backend_status_t backend_memory_debug_dump_statistics(
    const backend_memory_statistics_t *statistics)
{
    if(statistics == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    if(printk("Memory statistics: %llu regions, %llu bytes total, "
        "%llu usable bytes (%llu pages), %llu reserved bytes (%llu pages), "
        "%llu backend-reserved bytes (%llu pages), "
        "%llu directly mapped bytes\n",
        (unsigned long long)statistics->region_count,
        (unsigned long long)statistics->total_bytes,
        (unsigned long long)statistics->usable_bytes,
        (unsigned long long)statistics->usable_pages,
        (unsigned long long)statistics->reserved_bytes,
        (unsigned long long)statistics->reserved_pages,
        (unsigned long long)statistics->backend_reserved_bytes,
        (unsigned long long)statistics->backend_reserved_pages,
        (unsigned long long)statistics->directly_mapped_bytes) < 0)
    {
        return BACKEND_STATUS_IO_ERROR;
    }

    return BACKEND_STATUS_OK;
}

backend_status_t backend_memory_debug_dump_mapping(
    backend_virtual_address_t virtual_page)
{
    backend_physical_address_t physical_page;
    backend_status_t status = backend_get_v2p(virtual_page, &physical_page);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    uint32_t record_flags;
    status = backend_get_v2p_record_flags(virtual_page, &record_flags);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    const char *dirty = (record_flags & BACKEND_RECORD_FLAG_DIRTY) != 0
        ? "set"
        : "clear";
    const char *swap = (record_flags & BACKEND_RECORD_FLAG_SWAP) != 0
        ? "set"
        : "clear";
    if(printk("Mapping: VA page 0x%llx -> PA page 0x%llx, dirty %s, swap %s\n",
        (unsigned long long)virtual_page,
        (unsigned long long)physical_page, dirty, swap) < 0)
    {
        return BACKEND_STATUS_IO_ERROR;
    }

    return BACKEND_STATUS_OK;
}
