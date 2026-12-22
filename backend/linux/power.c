#include "backend/contract.h"

#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

backend_status_t backend_halt(void)
{
    /* A caught signal, including the emulated timer interrupt, ends the wait. */
    
    if(pause() == -1 && errno != EINTR)
    {
        return -errno;
    }
    printk("===Halt===\n");
    return BACKEND_STATUS_OK;
}

backend_status_t backend_poweroff(void)
{
    printk("===Poweroff===\n");
    exit(EXIT_SUCCESS);
}
