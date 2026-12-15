#ifndef STARFISH_CORE_SWAP_H
#define STARFISH_CORE_SWAP_H

#include "core/errno.h"

#include <stdint.h>

typedef struct Page {
    uint8_t used;
    uint8_t reserved[15];
} Page_t;

_Static_assert(sizeof(Page_t) == 16, "Page_t must be 16 bytes");

int setup_memory(void *physical_memory);
void *physical_memory_buffer(void);
uint32_t memory_page_size(void);

/* Returns a page pointer, or (void *)(intptr_t)-ENOMEM when none are free. */
void *new_page(void);
void free_page(void *page);

#endif
