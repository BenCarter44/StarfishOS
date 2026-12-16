#include "core/errno.h"
#include "core/scheduler.h"

#include <stddef.h>

int run_driver(const DriverInfo_t *driver)
{
    if(driver == NULL || driver->driver_main == NULL)
    {
        return -EINVAL;
    }

    return driver->driver_main();
}
