#include "core/errno.h"
#include "core/router.h"

#include <stddef.h>

int intake_event(DriverInfo_t driver)
{
    if(driver.tasks[0].entry == NULL)
    {
        return -EINVAL;
    }

    driver.tasks[0].entry();
    return 0;
}
