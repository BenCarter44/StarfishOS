#include "backend/contract.h"
#include "backend/vm_emulator.h"
#include "core/start.h"
#include "helpers/memory_helpers.h"
#include "helpers/vmm_helpers.h"

#define CORE_MEMORY_REGION_CAPACITY 128

static backend_cpu_context_t *core_interrupt_handler(
    const backend_interrupt_event_t *event)
{
    if(event == NULL ||
       event->abi_version != BACKEND_CONTRACT_ABI_VERSION ||
       event->struct_size < sizeof(*event))
    {
        printk("Received an invalid interrupt or exception event.\n");
        return event == NULL ? NULL : event->interrupted_state;
    }

    const char *event_name = event->kind == BACKEND_EVENT_INTERRUPT
        ? "interrupt"
        : event->kind == BACKEND_EVENT_EXCEPTION
            ? "exception"
            : "unknown event";

    if((event->flags & BACKEND_EVENT_FLAG_HAS_FAULT_ADDRESS) != 0)
    {
        printk("CPU %u %s %llu at virtual address 0x%llx.\n",
            event->cpu_id, event_name,
            (unsigned long long)event->code,
            (unsigned long long)event->fault_address);
    }
    else
    {
        printk("CPU %u %s %llu.\n", event->cpu_id, event_name,
            (unsigned long long)event->code);
    }

    backend_poweroff();
    return event->interrupted_state;
}

int entrypoint(void)
{
    printk("Welcome to StarfishOS.\n");

    backend_memory_region_t regions[CORE_MEMORY_REGION_CAPACITY];
    backend_memory_map_t memory_map = {
        .abi_version = BACKEND_CONTRACT_ABI_VERSION,
        .struct_size = sizeof(memory_map),
        .regions = regions,
        .region_capacity = CORE_MEMORY_REGION_CAPACITY
    };
    backend_memory_statistics_t statistics = { 0 };

    backend_status_t startup_status = backend_get_memory_map(&memory_map);
    if(startup_status == BACKEND_STATUS_OK)
    {
        backend_status_t status =
            backend_memory_debug_dump_layout(&memory_map);
        if(startup_status == BACKEND_STATUS_OK && status < 0)
        {
            startup_status = status;
        }

        status = backend_memory_calculate_statistics(&memory_map, &statistics);
        if(status < 0)
        {
            if(startup_status == BACKEND_STATUS_OK)
            {
                startup_status = status;
            }
            printk("Unable to calculate memory statistics (%d).\n", status);
        }
        else
        {
            status = backend_memory_debug_dump_statistics(&statistics);
            if(startup_status == BACKEND_STATUS_OK && status < 0)
            {
                startup_status = status;
            }
        }
    }
    else
    {
        printk("Unable to read backend memory map (%d).\n", startup_status);
    }

    backend_status_t mapping_status = backend_memory_debug_dump_mapping(0);
    if(startup_status == BACKEND_STATUS_OK && mapping_status < 0)
    {
        startup_status = mapping_status;
    }

    vmm_virtual_memory_layout_t virtual_memory_layout;
    backend_status_t layout_status =
        setup_virtual_mem(&virtual_memory_layout);
    if(layout_status == BACKEND_STATUS_OK)
    {
        layout_status =
            vmm_debug_dump_virtual_layout(&virtual_memory_layout);
    }
    if(layout_status < 0)
    {
        printk("Unable to set up virtual memory layout (%d).\n",
            layout_status);
        if(startup_status == BACKEND_STATUS_OK)
        {
            startup_status = layout_status;
        }
    }

    backend_status_t handler_status =
        backend_set_interrupt_handler(core_interrupt_handler);
    if(handler_status < 0)
    {
        printk("Unable to register the core interrupt handler (%d).\n",
            handler_status);
        if(startup_status == BACKEND_STATUS_OK)
        {
            startup_status = handler_status;
        }
    }

    backend_status_t status = emulate_virtual_page_access((backend_virtual_address_t)0x21000000); // 64 MB

    printk("Got: %u\n",status);

    backend_status_t poweroff_status = backend_poweroff();
    return startup_status < 0 ? startup_status : poweroff_status;
}
