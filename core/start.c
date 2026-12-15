
#include "backend/debugging.h"
#include "backend/memory.h"
#include "core/errno.h"
#include "core/start.h"
#include "core/swap.h"



int entrypoint(const HardwareDescriptor_t *hardware_table)
{
    printk("Welcome to Starfish OS!!\n");
    printk("\n");
    
    if(hardware_table == NULL)
    {
        printk("Core received no hardware table.");
        return -ENOMEM;
    }

    int memory_status = -ENOMEM;
    for(unsigned int i = 0; i < MAX_NUMBER_OF_HARDWARE_DEVICES; ++i)
    {
        const HardwareDescriptor_t *device = &hardware_table[i];
        if(device->device_type == HARDWARE_DEVICE_PHYSICAL_MEMORY &&
           device->descriptor != NULL)
        {
            void *physical_memory = (unsigned char *)device->descriptor - MEM_INFO;
            memory_status = setup_memory(physical_memory);
            break;
        }
    }

    if(memory_status < 0)
    {
        printk("Core could not initialize the physical page map.");
        return memory_status;
    }

    for(unsigned int i = 0; i < MAX_NUMBER_OF_HARDWARE_DEVICES; ++i)
    {
        if(hardware_table[i].descriptor != NULL)
        {
            printk("%s", hardware_table[i].name);
        }
    }

    return 0;
}
