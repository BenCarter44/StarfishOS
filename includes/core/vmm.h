#ifndef STARFISH_CORE_VMM_H
#define STARFISH_CORE_VMM_H

#include "backend/contract.h"

#define VMM_TB_SIZE (UINT64_C(1) << 40)

typedef enum vmm_virtual_region_type {
    VMM_VIRTUAL_REGION_DIRECT_MAP = 0,
    VMM_VIRTUAL_REGION_HARDWARE_MMIO,
    VMM_VIRTUAL_REGION_KERNEL_RESERVED,
    VMM_VIRTUAL_REGION_TASKS,
    VMM_VIRTUAL_REGION_EVENT_QUEUES
} vmm_virtual_region_type_t;

#define VMM_VIRTUAL_REGION_COUNT 5

typedef struct vmm_virtual_region {
    vmm_virtual_region_type_t type;
    backend_virtual_address_t base;
    uint64_t length;
} vmm_virtual_region_t;

/*
 * Region entries are ordered by increasing virtual address. The layout uses
 * the address width reported by backend_get_virtual_address_bits(). The
 * direct map spans all physical addresses reported by the backend. Hardware
 * MMIO fills the range after the direct map up to the kernel region. Kernel
 * Reserved ends at 1 TiB and has the combined size of backend-reported
 * RESERVED regions, excluding BACKEND_RESERVED. Task and event-queue regions
 * split the remaining address span at the nearest TiB boundary (ties round
 * upward) and use USABLE memory as paging backing. Their sizes can differ by
 * one TiB when the remainder is odd. VMM_TB_SIZE defines one TiB as 2^40
 * bytes. This describes the layout; it does not allocate or map it.
 */
typedef struct vmm_virtual_memory_layout {
    uint32_t virtual_address_bits;
    size_t region_count;
    vmm_virtual_region_t regions[VMM_VIRTUAL_REGION_COUNT];
} vmm_virtual_memory_layout_t;

/* Calculate the ordered virtual regions from the backend's address-space map. */
backend_status_t setup_virtual_mem(
    vmm_virtual_memory_layout_t *layout_out);

/*
 * Collect the regions unavailable to the core allocator (reserved and
 * backend-reserved) and sum their byte lengths. The caller supplies region
 * storage. If it is too small, this returns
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
