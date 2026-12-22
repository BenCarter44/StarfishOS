#ifndef STARFISH_CORE_VMM_H
#define STARFISH_CORE_VMM_H

#include "backend/contract.h"

/*
 * Collect the regions the backend marks reserved and sum their byte lengths.
 * The caller supplies region storage. If it is too small, this returns
 * BACKEND_STATUS_NO_SPACE and reports the required region count and byte
 * total without copying any regions.
 */
backend_status_t vmm_get_reserved_memory(
    const backend_memory_map_t *memory_map,
    backend_memory_region_t *reserved_regions,
    size_t reserved_region_capacity,
    size_t *reserved_region_count_out,
    uint64_t *reserved_bytes_out);

#endif
