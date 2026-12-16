
#include "backend/debugging.h"
#include "core/errno.h"
#include "core/start.h"
#include "core/swap.h"
#include "core/loader.h"
#include "core/router.h"
#include "core/scheduler.h"

extern void *physical_memory;
extern DriverInfo_t program1;


int entrypoint()
{
    printk("Welcome to Starfish OS!!\n");
    printk("\n");
    
    // if(hardware_table == NULL)
    // {
    //     printk("Core received no hardware table.");
    //     return -ENOMEM;
    // }

    // int memory_status = setup_memory(physical_memory);
    // if(memory_status < 0)
    // {
    //     printk("Core could not initialize the physical page map.");
    //     return memory_status;
    // }

    // for(unsigned int i = 0; i < MAX_NUMBER_OF_HARDWARE_DEVICES; ++i)
    // {
    //     if(hardware_table[i].descriptor != NULL)
    //     {
    //         printk("%s", hardware_table[i].name);
    //     }
    // }

    // int driver_status = create_driver(&program1);
    // if(driver_status < 0)
    // {
    //     printk("Core could not register driver program1.");
    //     return driver_status;
    // }

    // int run_status = run_driver(&program1);
    // if(run_status < 0)
    // {
    //     printk("Core could not run driver program1.");
    //     return run_status;
    // }

    // int event_status = intake_event(program1);
    // if(event_status < 0)
    // {
    //     printk("Core could not dispatch program1's first task.");
    //     return event_status;
    // }

    return 0;
}
