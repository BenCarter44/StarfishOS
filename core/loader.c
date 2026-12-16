
#include "core/loader.h"
#include "backend/memory.h"
#include "core/errno.h"

#include <stddef.h>
#include <stdint.h>

// int create_driver(DriverInfo_t *driver)
// {
//     if(driver == NULL)
//     {
//         return -EINVAL;
//     }

//     DriverMM_t *memory = &driver->memory_locations;
//     uint64_t original_text = memory->text;
//     uint64_t original_stack = memory->stack;

//     if(original_stack <= original_text ||
//        memory->init_data < original_text ||
//        memory->global_data < memory->init_data ||
//        memory->heap < memory->global_data ||
//        original_stack < memory->heap)
//     {
//         return -EINVAL;
//     }

//     size_t driver_map_size = (size_t)(PHYSICAL_MEM_MAP - DRIVER_MAP);
//     size_t driver_capacity = driver_map_size / sizeof(DriverInfo_t);
//     DriverInfo_t *driver_map = virtual_address_to_physical((virtual_address_t)DRIVER_MAP);
//     if(driver_map == NULL || driver_capacity == 0)
//     {
//         return -ENOMEM;
//     }

//     size_t free_slot = driver_capacity;
//     for(size_t i = 0; i < driver_capacity; ++i)
//     {
//         if(driver_map[i].memory_locations.stack == 0)
//         {
//             free_slot = i;
//             break;
//         }
//     }
//     if(free_slot == driver_capacity)
//     {
//         return -ENOMEM;
//     }

//     uint64_t driver_size = original_stack - original_text;
//     uint64_t init_data_offset = memory->init_data - original_text;
//     uint64_t global_data_offset = memory->global_data - original_text;
//     uint64_t heap_offset = memory->heap - original_text;
//     virtual_address_t allocated_base = allocate_range(driver_size);
//     if(allocated_base < 0)
//     {
//         return -ENOMEM;
//     }

//     uint64_t new_base = (uint64_t)allocated_base;
//     memory->text = new_base;
//     memory->init_data = new_base + init_data_offset;
//     memory->global_data = new_base + global_data_offset;
//     memory->heap = new_base + heap_offset;
//     memory->stack = new_base + (original_stack - original_text);

//     driver_map[free_slot] = *driver;
//     return 0;
// }

