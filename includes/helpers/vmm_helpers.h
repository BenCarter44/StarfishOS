#ifndef STARFISH_HELPERS_VMM_HELPERS_H
#define STARFISH_HELPERS_VMM_HELPERS_H

#include "core/vmm.h"

/* Print the ordered virtual-memory ranges calculated by the core VMM. */
backend_status_t vmm_debug_dump_virtual_layout(
    const vmm_virtual_memory_layout_t *layout);

#endif
