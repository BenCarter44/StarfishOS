#include "backend/contract.h"
#include "linux_debugging.h"
#include "linux_memory.h"

extern int entrypoint(void);

int main(void)
{
    printk("Booting...\n");
    int status = linux_backend_initialize();
    if(status < 0)
    {
        printk("Boot failed: could not create physical memory (%d).\n", -status);
        return 1;
    }

    printk("Switching to StarfishOS on the hosted Linux backend.\n");
    int core_status = entrypoint();
    return core_status == 0 ? 0 : 1;
}
