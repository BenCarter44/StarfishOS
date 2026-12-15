
#include "backend/debugging.h"

extern void run_program1();

int entrypoint() 
{
    printk("Hello World!\n");
    run_program1();
    return 0;
}
