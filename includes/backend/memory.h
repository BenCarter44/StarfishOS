
#ifndef STARFISH_BACKEND_MEMORY_H
#define STARFISH_BACKEND_MEMORY_H
#include <stdint.h>

#define KB (1024)
#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)
#define TB (1024 * 1024 * 1024 * 1024)

typedef uint64_t VirtualAddress_t;
typedef uint64_t PhysicalAddress_t;
typedef uint64_t PageTableEntry_t;

#define TOTAL_BITS_VIRT_MEM 48
#define NUMBER_OF_PAGE_TABLES 4
#define BITS_PER_PAGE_TABLE 9
#define BITS_FOR_OFFSET 12
#define VIRTUAL_PAGE_SIZE (UINT64_C(1) << BITS_FOR_OFFSET)
#define PAGE_TABLE_ENTRY_ADDRESS_MASK ((UINT64_C(1) << TOTAL_BITS_VIRT_MEM) - 1)

#define PAGE_TABLE_FLAG_READ  (1u << 0)
#define PAGE_TABLE_FLAG_DIRTY (1u << 1)
#define PAGE_TABLE_FLAG_VALID (1u << 2)
#define PAGE_TABLE_FLAG_WRITE (1u << 3)
#define PAGE_TABLE_FLAG_EXECUTE (1u << 4)

extern void *physical_memory;

typedef struct DiskDescriptor {
    char name[32];
    uint64_t paged_start;
    uint32_t priority;
    uint32_t frame_size;
    uint32_t frames;
    uint32_t loss;
} DiskDescriptor_t;

uint64_t total_virtual_memory(void);
uint64_t total_physical_memory(void);
uint64_t total_virtual_pages(void);
uint64_t total_physical_pages(void);
uint64_t get_page_size(void);

/* Status-returning memory operations use 0 for success and negative errno on failure. */
int clear_tlb(void);
int free_page_table_count(uint64_t *count_out);
int clear_tlb_entry(VirtualAddress_t virt);
int fill_in_translation(VirtualAddress_t virt, PhysicalAddress_t phys);
int configure(VirtualAddress_t virt, int readable, int writable, int executable);
int expunge(VirtualAddress_t virt);
int walk(VirtualAddress_t virt, PhysicalAddress_t* phys);

// PHYSICAL MEMORY LAYOUT - SIZE IN BYTES
#define PHYS_NULL                        0
#define MEM_INFO                        32
#define PHYS_KERNEL                 4 * KB
#define HARDWARE_TABLE              4 * KB
#define DRIVER_MAP                 24 * MB
#define PHYSICAL_MEM_MAP           28 * MB

// stores 8 bytes per page table
#define PAGE_TABLES_STACK          (36 * MB - 512 * KB - 256 * KB)
// num page tables * page size
#define PAGE_TABLES                (36 * MB - 512 * KB)
// remaining mem
#define PHYS_PAGED_MEM             36 * MB



#define PAGE_TABLE_STACK_CAPACITY \
    (((PHYS_PAGED_MEM - PAGE_TABLES) / VIRTUAL_PAGE_SIZE) - 1)


// DISK MEMORY LAYOUT - SIZE IN BYTES
#define DISK_SUPERBLOCK             0
#define DISK_PAGED_MEM         4 * KB



// VIRTUAL MEMORY LAYOUT -  SIZE IN BYTES
#define VIRTUAL_MEMORY_SIZE (UINT64_C(1) << 48)

#define VM_KERNEL                  0
#define VM_TASK_DEF          32 * MB
#define VM_EVENT_Q           64 * TB
#define VM_JUMBO            128 * TB


#endif
