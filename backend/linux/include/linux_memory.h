#ifndef STARFISH_BACKING_LINUX_MEMORY_H
#define STARFISH_BACKING_LINUX_MEMORY_H

#include "backend/contract.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define KB UINT64_C(1024)
#define MB (UINT64_C(1024) * KB)

#define PHYSICAL_MEMORY (UINT64_C(128) * MB)
#define PHYSICAL_MEMORY_FRAME_SIZE (UINT64_C(4) * KB)

/* Linux-hosted page-table format. */
typedef uint64_t PageTableEntry_t;
typedef backend_virtual_address_t VirtualAddress_t;
typedef backend_physical_address_t PhysicalAddress_t;

#define TOTAL_BITS_VIRT_MEM 48
#define NUMBER_OF_PAGE_TABLES 4
#define BITS_PER_PAGE_TABLE 9
#define BITS_FOR_OFFSET 12
#define PAGE_TABLE_ENTRY_ADDRESS_MASK \
    ((UINT64_C(1) << TOTAL_BITS_VIRT_MEM) - UINT64_C(1))

#define PAGE_TABLE_FLAG_READ    (UINT64_C(1) << 0)
#define PAGE_TABLE_FLAG_DIRTY   (UINT64_C(1) << 1)
#define PAGE_TABLE_FLAG_VALID   (UINT64_C(1) << 2)
#define PAGE_TABLE_FLAG_WRITE   (UINT64_C(1) << 3)
#define PAGE_TABLE_FLAG_EXECUTE (UINT64_C(1) << 4)
#define LINUX_PAGE_TABLE_FLAG_SWAP (UINT64_C(1) << 5)

/* Reserved Linux backend metadata and page-table storage. */
#define PAGE_TABLES_STACK (UINT64_C(36) * MB - UINT64_C(768) * KB)
#define PAGE_TABLES (UINT64_C(36) * MB - UINT64_C(512) * KB)
#define PHYS_PAGED_MEM (UINT64_C(36) * MB)
#define PAGE_TABLE_STACK_CAPACITY \
    (((PHYS_PAGED_MEM - PAGE_TABLES) / PHYSICAL_MEMORY_FRAME_SIZE) - 1)

/* Initialize the hosted physical-memory buffer and its software page tables. */
int linux_backend_initialize(void);

#endif
