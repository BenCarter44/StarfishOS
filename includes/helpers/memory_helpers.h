#ifndef STARFISH_MEMORY_HELPERS_H
#define STARFISH_MEMORY_HELPERS_H

#include "backend/contract.h"

typedef struct backend_memory_statistics {
    /* Byte counts include whole regions. Page counts include full pages
     * entirely contained in usable, reserved, or backend-reserved regions. */
    uint64_t region_count;
    uint64_t total_bytes;
    uint64_t usable_bytes;
    uint64_t reserved_bytes;
    uint64_t backend_reserved_bytes;
    uint64_t directly_mapped_bytes;
    uint64_t usable_pages;
    uint64_t reserved_pages;
    uint64_t backend_reserved_pages;
} backend_memory_statistics_t;

/* Calculate aggregate memory figures from a backend memory-map package. */
backend_status_t backend_memory_calculate_statistics(
    const backend_memory_map_t *memory_map,
    backend_memory_statistics_t *statistics_out);

/* Print each physical range and its type and direct-map status. */
backend_status_t backend_memory_debug_dump_layout(
    const backend_memory_map_t *memory_map);

/* Print aggregate byte and page counts calculated from the memory map. */
backend_status_t backend_memory_debug_dump_statistics(
    const backend_memory_statistics_t *statistics);

/* Print a page's translation and bookkeeping flags. */
backend_status_t backend_memory_debug_dump_mapping(
    backend_virtual_address_t virtual_page);

#endif
