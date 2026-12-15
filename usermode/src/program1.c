
#include "starlib.h"
#include "backend/debugging.h"

int run_program1()
{
    call_system();
    printk("Hello from program 1!\n");
    return 0;
}