#ifndef STARFISH_BACKEND_HARDWARE_H
#define STARFISH_BACKEND_HARDWARE_H

#define MAX_NUMBER_OF_HARDWARE_DEVICES 32

typedef enum HardwareDeviceType {
    HARDWARE_DEVICE_PHYSICAL_MEMORY,
    HARDWARE_DEVICE_DISK
} HardwareDeviceType_t;

typedef struct HardwareDescriptor {
    char name[32];
    HardwareDeviceType_t device_type;
    void *descriptor;
} HardwareDescriptor_t;

HardwareDescriptor_t *create_hardware_table(void *physical_memory, void *disk_memory);

#endif
