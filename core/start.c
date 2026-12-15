
#include "backend/debugging.h"
#include "core/errno.h"
#include "core/start.h"
#include "core/swap.h"
#include "core/loader.h"

extern void *physical_memory;


int entrypoint(const HardwareDescriptor_t *hardware_table)
{
    printk("Welcome to Starfish OS!!\n");
    printk("\n");
    
    if(hardware_table == NULL)
    {
        printk("Core received no hardware table.");
        return -ENOMEM;
    }

    int memory_status = setup_memory(physical_memory);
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

    DriverInfo_t di;
    printk("Sizeof: %u", sizeof(di));

    return 0;
}
