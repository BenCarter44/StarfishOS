#include "backend/hardware.h"
#include "backend/memory.h"
#include "linux_memory.h"

HardwareDescriptor_t *create_hardware_table(void *physical_memory, void *disk_memory)
{
    if(physical_memory == NULL || disk_memory == NULL)
    {
        return NULL;
    }

    HardwareDescriptor_t *table = (HardwareDescriptor_t *)
        ((unsigned char *)physical_memory + PHYS_KERNEL_MEM + HW_TABLE);

        
    memset(table, 0, sizeof(*table) * MAX_NUMBER_OF_HARDWARE_DEVICES);

    DiskDescriptor_t *physical_descriptor = (DiskDescriptor_t *)
        ((unsigned char *)physical_memory + MEM_INFO);
    DiskDescriptor_t *disk_descriptor = (DiskDescriptor_t *)
        ((unsigned char *)disk_memory + MEM_INFO);

    strcpy(table[0].name, physical_descriptor->name);
    table[0].device_type = HARDWARE_DEVICE_PHYSICAL_MEMORY;
    table[0].descriptor = physical_descriptor;

    strcpy(table[1].name, disk_descriptor->name);
    table[1].device_type = HARDWARE_DEVICE_DISK;
    table[1].descriptor = disk_descriptor;

    return table;
}
