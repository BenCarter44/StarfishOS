#ifndef STARFISH_CORE_VMM_H
#define STARFISH_CORE_VMM_H

#include "core/errno.h"

#include <stdint.h>

typedef int64_t virtual_address_t;

virtual_address_t allocate_range(uint64_t size);
int free_range(virtual_address_t address);
uint64_t remaining_mem(void);
void *virtual_address_to_physical(virtual_address_t address);
virtual_address_t physical_to_virtual_address(const void *physical_address);

#endif
