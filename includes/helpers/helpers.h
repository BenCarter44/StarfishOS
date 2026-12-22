#ifndef STARFISH_HELPERS_H
#define STARFISH_HELPERS_H

#include "backend/hardware.h"
#include "backend/memory.h"

void test_helper(void);
void pretty_print_vm(void);
void pretty_print_free_physical_memory(void);
void pretty_print_page_table_usage(VirtualAddress_t virtual_address,
    unsigned int level);
void pretty_print_hardware(const HardwareDescriptor_t *hardware_table);

#endif
