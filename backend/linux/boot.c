
#include "backend/debugging.h"
#include "backend/hardware.h"
#include "core/start.h"
#include "linux_memory.h"

void *physical_memory; // global!

static void pretty_print_hardware(const HardwareDescriptor_t *hardware_table)
{
    if(hardware_table == NULL)
    {
        printk("Hardware table is unavailable.\n");
        return;
    }

    printk("\nStarfishOS hardware inventory\n");
    printk("=============================\n");

    unsigned int devices_printed = 0;
    for(unsigned int i = 0; i < MAX_NUMBER_OF_HARDWARE_DEVICES; ++i)
    {
        const HardwareDescriptor_t *device = &hardware_table[i];
        if(device->descriptor == NULL)
        {
            continue;
        }

        const DiskDescriptor_t *descriptor = device->descriptor;
        const char *type_name = "Unknown device";
        switch(device->device_type)
        {
            case HARDWARE_DEVICE_PHYSICAL_MEMORY:
                type_name = "Physical memory";
                break;
            case HARDWARE_DEVICE_DISK:
                type_name = "Disk";
                break;
        }

        uint64_t size_bytes = (uint64_t)descriptor->frame_size * descriptor->frames;
        unsigned long long size_mib = (unsigned long long)(size_bytes / MB);
        unsigned long long size_total = (unsigned long long)size_bytes;

        printk("\n%u. %s (%s)\n", ++devices_printed, device->name, type_name);
        printk("   Capacity: %llu MiB (%llu bytes)\n", size_mib, size_total);
        printk("   Frame/block size: %u bytes\n", descriptor->frame_size);
        printk("   Frame/block count: %u\n", descriptor->frames);
        printk("   Paged memory starts at: %llu bytes\n",
            (unsigned long long)descriptor->paged_start);
        printk("   Priority: %u; loss: %u\n", descriptor->priority, descriptor->loss);
    }

    if(devices_printed == 0)
    {
        printk("No devices are registered.\n");
    }

    printk("\n");
}

int main(void)
{
    physical_memory = create_memory();
    if(physical_memory == NULL)
    {
        printk("Boot failed: could not create physical memory.\n");
        return 1;
    }

    void* disk_memory = create_disk();
    if(disk_memory == NULL)
    {
        printk("Boot failed: could not create disk memory.\n");
        free(physical_memory);
        return 1;
    }

    HardwareDescriptor_t *hardware_table = create_hardware_table(physical_memory, disk_memory);
    if(hardware_table == NULL)
    {
        printk("Boot failed: could not create hardware table.\n");
        free(physical_memory);
        munmap(disk_memory, DISK_MEMORY);
        return 1;
    }

    pretty_print_hardware(hardware_table);

    return entrypoint(hardware_table);
}
