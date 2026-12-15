
#ifndef STARFISH_BACKEND_MEMORY_H
#define STARFISH_BACKEND_MEMORY_H
#include <stdint.h>

#define KB 1024
#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)

// 1 GB virt mem.
#define VIRTUAL_MEMORY_SIZE 1024 * 1024 * 1024


typedef struct DiskDescriptor {
    char name[32];
    uint64_t paged_start;
    uint32_t priority;
    uint32_t frame_size;
    uint32_t frames;
    uint32_t loss;
} DiskDescriptor_t;


// PHYSICAL MEMORY LAYOUT - SIZE IN BYTES
#define PHYS_NULL_PAGE                   0
#define MEM_INFO                        32
#define PHYS_KERNEL_MEM             4 * KB
#define PHYS_PAGED_MEM             32 * MB

// VIRTUAL MEMORY LAYOUT -  SIZE IN BYTES
#define VM_PASSTHROUGH                                  0
#define VM_TASK_START                             32 * MB
#define VM_EVENT_Q        (VIRTUAL_MEMORY_SIZE - 512 * MB)
#define VM_JUMBO          (VIRTUAL_MEMORY_SIZE - 384 * MB)

// DISK MEMORY LAYOUT - SIZE IN BYTES
#define DISK_SUPERBLOCK             0
#define DISK_PAGED_MEM         4 * KB


// Kernel Physical Memory
#define HW_TABLE 0
#define PHYSICAL_MEM_MAP (28 * MB) // stores 4 MB of data for physical memory map
#define DRIVER_MAP       (24 * MB) // stores 4 MB of driver map

#endif
