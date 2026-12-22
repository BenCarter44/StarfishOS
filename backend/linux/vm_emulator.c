#include "backend/vm_emulator.h"
#include "linux_memory.h"
#include "linux_switch.h"

backend_status_t emulate_virtual_page_access(
    backend_virtual_address_t virtual_address)
{
    backend_physical_address_t physical_page;
    
    backend_status_t status = backend_get_v2p(virtual_address,
        &physical_page);
    while(status == BACKEND_STATUS_NOT_FOUND)
    {
        status = linux_raise_page_fault(virtual_address);
        if(status == BACKEND_STATUS_OK)
        {
            printk("BACKEND ERROR: EMULATE VIRT PAGE FAULT ERROR\n");
            return status;
        }
        status = backend_get_v2p(virtual_address, &physical_page);
    }

    return status;
}
