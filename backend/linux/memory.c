
#include "linux_memory.h"

#include <stdint.h>

#define PAGE_TABLE_ENTRY_COUNT (1u << BITS_PER_PAGE_TABLE)
/* PAGE_TABLES is the physical offset of the root; storage extends to PHYS_PAGED_MEM. */
#define PAGE_TABLES_BASE ((PhysicalAddress_t)PAGE_TABLES)
#define PAGE_TABLES_LIMIT ((PhysicalAddress_t)PHYS_PAGED_MEM)
#define PAGE_TABLE_STACK_BASE ((PhysicalAddress_t)PAGE_TABLES_STACK)
#define PAGE_TABLE_STORAGE_PAGE_COUNT \
    ((PAGE_TABLES_LIMIT - PAGE_TABLES_BASE) / PHYSICAL_MEMORY_FRAME_SIZE)
#define PAGE_TABLE_ENTRY_FLAGS_MASK UINT64_C(0xffff)

_Static_assert(sizeof(PageTableEntry_t) == 8, "Page-table entries must be 8 bytes");
_Static_assert(NUMBER_OF_PAGE_TABLES * BITS_PER_PAGE_TABLE + BITS_FOR_OFFSET ==
    TOTAL_BITS_VIRT_MEM, "Virtual-address fields must total 48 bits");
_Static_assert(PAGE_TABLE_ENTRY_COUNT * sizeof(PageTableEntry_t) ==
    PHYSICAL_MEMORY_FRAME_SIZE, "Each page table must fit in one page");
_Static_assert(PAGE_TABLES_BASE % PHYSICAL_MEMORY_FRAME_SIZE == 0,
    "Page-table memory must be page aligned");
_Static_assert(PAGE_TABLE_STACK_BASE < PAGE_TABLES_BASE &&
    PAGE_TABLES_BASE < PAGE_TABLES_LIMIT &&
    PHYS_PAGED_MEM <= PHYSICAL_MEMORY,
    "Physical-memory regions must be ordered and within the backing buffer");
_Static_assert(PAGE_TABLE_STORAGE_PAGE_COUNT > 0,
    "The physical layout must reserve page-table storage");
_Static_assert(PAGE_TABLE_STACK_CAPACITY >= PAGE_TABLE_STORAGE_PAGE_COUNT - 1,
    "The page-table stack must hold every non-root table page");

static void *physical_memory;

typedef struct LinuxPageTableStack {
    PhysicalAddress_t *entries;
    size_t count;
    size_t capacity;
} LinuxPageTableStack_t;

static LinuxPageTableStack_t page_table_stack;
static uint64_t mapping_generation;

static int expunge_mapping(VirtualAddress_t virtual_page);

static int page_table_stack_push(PhysicalAddress_t address)
{
    if(page_table_stack.count == page_table_stack.capacity)
    {
        return 0;
    }
    page_table_stack.entries[page_table_stack.count++] = address;
    return 1;
}

static int page_table_stack_pop(PhysicalAddress_t *address_out)
{
    if(address_out == NULL || page_table_stack.count == 0)
    {
        return 0;
    }
    *address_out = page_table_stack.entries[--page_table_stack.count];
    return 1;
}

static PageTableEntry_t *page_table_at(PhysicalAddress_t address)
{
    if(physical_memory == NULL || address < PAGE_TABLES_BASE ||
       address >= PAGE_TABLES_LIMIT ||
       address % PHYSICAL_MEMORY_FRAME_SIZE != 0 ||
       PAGE_TABLES_LIMIT - address < PHYSICAL_MEMORY_FRAME_SIZE)
    {
        return NULL;
    }

    return (PageTableEntry_t *)((unsigned char *)physical_memory + address);
}

static PhysicalAddress_t allocate_page_table(void)
{
    PhysicalAddress_t address;
    if(page_table_stack_pop(&address))
    {
        memset((unsigned char *)physical_memory + address, 0,
            PHYSICAL_MEMORY_FRAME_SIZE);
        return address;
    }

    return UINT64_MAX;
}

static int release_page_table(PhysicalAddress_t address)
{
    if(address <= PAGE_TABLES_BASE || address >= PAGE_TABLES_LIMIT ||
       address % PHYSICAL_MEMORY_FRAME_SIZE != 0)
    {
        return -EINVAL;
    }

    memset((unsigned char *)physical_memory + address, 0,
        PHYSICAL_MEMORY_FRAME_SIZE);
    if(!page_table_stack_push(address))
    {
        return -ENOMEM;
    }
    return 0;
}
static int valid_virtual_address(VirtualAddress_t virt)
{
    return (virt >> TOTAL_BITS_VIRT_MEM) == 0;
}

static int valid_physical_page(PhysicalAddress_t phys)
{
    return (phys & (PHYSICAL_MEMORY_FRAME_SIZE - 1)) == 0 &&
        phys < PHYSICAL_MEMORY &&
        (phys & ~PAGE_TABLE_ENTRY_ADDRESS_MASK) == 0;
}

static int protect_physical_page(PhysicalAddress_t phys, int readable,
    int writable, int executable)
{
    int protection = 0;
    if(readable)
    {
        protection |= PROT_READ;
    }
    if(writable)
    {
        protection |= PROT_WRITE;
    }
    if(executable)
    {
        protection |= PROT_EXEC;
    }

    void *page = (unsigned char *)physical_memory + phys;
    return mprotect(page, PHYSICAL_MEMORY_FRAME_SIZE, protection) == 0;
}

static uint16_t page_table_index(VirtualAddress_t virt, unsigned int level)
{
    unsigned int shift = BITS_FOR_OFFSET +
        BITS_PER_PAGE_TABLE * (NUMBER_OF_PAGE_TABLES - level - 1);
    return (uint16_t)((virt >> shift) & (PAGE_TABLE_ENTRY_COUNT - 1));
}

static PageTableEntry_t *entry_for(PhysicalAddress_t address, uint16_t index)
{
    PageTableEntry_t *table = page_table_at(address);
    return table == NULL ? NULL : &table[index];
}

static void rollback_created_tables(PageTableEntry_t **parents,
    PhysicalAddress_t *child_tables, const uint8_t *created, int last_level)
{
    for(int level = last_level; level >= 0; --level)
    {
        if(created[level])
        {
            *parents[level] = 0;
            (void)release_page_table(child_tables[level]);
        }
    }
}

static PhysicalAddress_t entry_physical_address(PageTableEntry_t entry)
{
    return (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
}

static PageTableEntry_t encode_entry(PhysicalAddress_t address, uint16_t flags)
{
    return ((address & PAGE_TABLE_ENTRY_ADDRESS_MASK) << 16) |
        (flags & PAGE_TABLE_ENTRY_FLAGS_MASK);
}

/* Locate a leaf entry, creating intermediate tables when requested. */
static PageTableEntry_t *locate_leaf(VirtualAddress_t virt, int create,
    PageTableEntry_t **parents, PhysicalAddress_t *child_tables)
{
    if(physical_memory == NULL || !valid_virtual_address(virt))
    {
        return NULL;
    }

    PageTableEntry_t *walk_parents[NUMBER_OF_PAGE_TABLES - 1] = { 0 };
    PhysicalAddress_t walk_children[NUMBER_OF_PAGE_TABLES - 1] = { 0 };
    uint8_t created_tables[NUMBER_OF_PAGE_TABLES - 1] = { 0 };

    PhysicalAddress_t table_address = PAGE_TABLES_BASE;
    for(unsigned int level = 0; level < NUMBER_OF_PAGE_TABLES - 1; ++level)
    {
        PageTableEntry_t *parent = entry_for(table_address,
            page_table_index(virt, level));
        if(parent == NULL)
        {
            return NULL;
        }

        PhysicalAddress_t child_address;
        if((*parent & PAGE_TABLE_FLAG_VALID) == 0)
        {
            if(!create)
            {
                return NULL;
            }

            child_address = allocate_page_table();
            if(child_address == UINT64_MAX)
            {
                rollback_created_tables(walk_parents, walk_children,
                    created_tables, (int)level - 1);
                return NULL;
            }

            *parent = encode_entry(child_address, PAGE_TABLE_FLAG_VALID);
            created_tables[level] = 1;
        }
        else
        {
            child_address = entry_physical_address(*parent);
            if(page_table_at(child_address) == NULL)
            {
                rollback_created_tables(walk_parents, walk_children,
                    created_tables, (int)level - 1);
                return NULL;
            }
        }

        walk_parents[level] = parent;
        walk_children[level] = child_address;
        table_address = child_address;
    }

    if(parents != NULL)
    {
        memcpy(parents, walk_parents, sizeof(walk_parents));
    }
    if(child_tables != NULL)
    {
        memcpy(child_tables, walk_children, sizeof(walk_children));
    }

    return entry_for(table_address, page_table_index(virt,
        NUMBER_OF_PAGE_TABLES - 1));
}

static int page_table_is_empty(PhysicalAddress_t address)
{
    PageTableEntry_t *table = page_table_at(address);
    if(table == NULL)
    {
        return 0;
    }

    for(size_t i = 0; i < PAGE_TABLE_ENTRY_COUNT; ++i)
    {
        if(table[i] != 0)
        {
            return 0;
        }
    }
    return 1;
}

int linux_backend_initialize(void)
{
    if(physical_memory != NULL)
    {
        return 0;
    }

    if(PAGE_TABLES_LIMIT > PHYSICAL_MEMORY ||
       PAGE_TABLES_BASE + PHYSICAL_MEMORY_FRAME_SIZE > PAGE_TABLES_LIMIT)
    {
        printk("Error creating physical memory: invalid page-table layout.\n");
        return -EINVAL;
    }

    int zero_fd = open("/dev/zero", O_RDWR);
    if(zero_fd == -1)
    {
        int error = errno;
        printk("Error creating physical memory: %d\n", error);
        return -error;
    }

    void *memory_mapping = mmap(NULL, PHYSICAL_MEMORY,
        PROT_READ | PROT_WRITE, MAP_PRIVATE, zero_fd, 0);
    int mapping_error = errno;
    close(zero_fd);
    if(memory_mapping == MAP_FAILED)
    {
        errno = mapping_error;
        printk("Error mapping physical memory: %d\n", errno);
        return -mapping_error;
    }
    physical_memory = memory_mapping;

    page_table_stack.entries = (PhysicalAddress_t *)
        ((unsigned char *)physical_memory + PAGE_TABLE_STACK_BASE);
    page_table_stack.count = 0;
    page_table_stack.capacity = PAGE_TABLE_STACK_CAPACITY;

    /* Push high addresses first so the first pop returns the lowest free page. */
    for(PhysicalAddress_t address = PAGE_TABLES_LIMIT - PHYSICAL_MEMORY_FRAME_SIZE;
        address > PAGE_TABLES_BASE; address -= PHYSICAL_MEMORY_FRAME_SIZE)
    {
        if(!page_table_stack_push(address))
        {
            printk("Error creating physical memory: page-table stack is too small.\n");
            munmap(physical_memory, PHYSICAL_MEMORY);
            physical_memory = NULL;
            return -ENOMEM;
        }
    }

    memset((unsigned char *)physical_memory + PAGE_TABLES_BASE, 0,
        PHYSICAL_MEMORY_FRAME_SIZE);

    for(VirtualAddress_t address = 0; address < PHYSICAL_MEMORY;
        address += PHYSICAL_MEMORY_FRAME_SIZE)
    {
        uint64_t generation;
        int status = backend_set_v2p(address, address,
            BACKEND_MAPPING_READ | BACKEND_MAPPING_WRITE, &generation);
        if(status < 0)
        {
            printk("Error paging in kernel memory at 0x%llx: %d\n",
                (unsigned long long)address, -status);
            munmap(physical_memory, PHYSICAL_MEMORY);
            physical_memory = NULL;
            return status;
        }
    }

    return 0;
}

backend_status_t backend_set_v2p(backend_virtual_address_t virtual_page,
    backend_physical_address_t physical_page, uint32_t mapping_flags,
    uint64_t *generation_out)
{
    const uint32_t allowed_flags = BACKEND_MAPPING_READ |
        BACKEND_MAPPING_WRITE | BACKEND_MAPPING_EXECUTE;
    if(generation_out == NULL ||
       (virtual_page & (PHYSICAL_MEMORY_FRAME_SIZE - 1)) != 0 ||
       !valid_virtual_address(virtual_page) ||
       !valid_physical_page(physical_page) ||
       (mapping_flags & ~allowed_flags) != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    if(mapping_generation == UINT64_MAX)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    PageTableEntry_t *leaf = locate_leaf(virtual_page, 1, NULL, NULL);
    if(leaf == NULL)
    {
        return BACKEND_STATUS_OUT_OF_MEMORY;
    }

    if((*leaf & PAGE_TABLE_FLAG_VALID) != 0)
    {
        PhysicalAddress_t previous_page = entry_physical_address(*leaf);
        if(previous_page != physical_page &&
           !protect_physical_page(previous_page, 1, 1, 0))
        {
            return -errno;
        }
    }

    if(!protect_physical_page(physical_page,
        (mapping_flags & BACKEND_MAPPING_READ) != 0,
        (mapping_flags & BACKEND_MAPPING_WRITE) != 0,
        (mapping_flags & BACKEND_MAPPING_EXECUTE) != 0))
    {
        return -errno;
    }

    uint16_t entry_flags = PAGE_TABLE_FLAG_VALID;
    if((mapping_flags & BACKEND_MAPPING_READ) != 0)
    {
        entry_flags |= PAGE_TABLE_FLAG_READ;
    }
    if((mapping_flags & BACKEND_MAPPING_WRITE) != 0)
    {
        entry_flags |= PAGE_TABLE_FLAG_WRITE;
    }
    if((mapping_flags & BACKEND_MAPPING_EXECUTE) != 0)
    {
        entry_flags |= PAGE_TABLE_FLAG_EXECUTE;
    }
    *leaf = encode_entry(physical_page, entry_flags);

    *generation_out = ++mapping_generation;
    return BACKEND_STATUS_OK;
}

backend_status_t backend_get_v2p(backend_virtual_address_t virtual_address,
    backend_physical_address_t *physical_page_out)
{
    if(physical_page_out == NULL || !valid_virtual_address(virtual_address))
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    PageTableEntry_t *leaf = locate_leaf(virtual_address, 0, NULL, NULL);
    if(leaf == NULL || (*leaf & PAGE_TABLE_FLAG_VALID) == 0)
    {
        return BACKEND_STATUS_NOT_FOUND;
    }

    *physical_page_out = entry_physical_address(*leaf);
    return BACKEND_STATUS_OK;
}

backend_status_t backend_clear_v2p(backend_virtual_address_t virtual_page,
    uint64_t *generation_out)
{
    if(generation_out == NULL || !valid_virtual_address(virtual_page) ||
       (virtual_page & (PHYSICAL_MEMORY_FRAME_SIZE - 1)) != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    if(mapping_generation == UINT64_MAX)
    {
        return BACKEND_STATUS_NO_SPACE;
    }

    int status = expunge_mapping(virtual_page);
    if(status < 0)
    {
        return status == -ENOENT ? BACKEND_STATUS_NOT_FOUND : status;
    }

    *generation_out = ++mapping_generation;
    return BACKEND_STATUS_OK;
}

backend_status_t backend_get_tlb_pending_count(uint64_t generation,
    uint32_t *pending_cpu_count_out)
{
    if(pending_cpu_count_out == NULL || generation > mapping_generation)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    /* This hosted backend has no hardware TLB or remote CPUs. */
    *pending_cpu_count_out = 0;
    return BACKEND_STATUS_OK;
}

backend_status_t backend_get_memory_map(backend_memory_map_t *memory_map)
{
    if(memory_map == NULL ||
       memory_map->abi_version != BACKEND_CONTRACT_ABI_VERSION ||
       memory_map->struct_size < sizeof(*memory_map))
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    memory_map->page_size = PHYSICAL_MEMORY_FRAME_SIZE;
    memory_map->physical_address_bits = 27;
    memory_map->virtual_address_bits = TOTAL_BITS_VIRT_MEM;
    memory_map->direct_map_base = 0;
    memory_map->region_count = 3;
    if(memory_map->region_capacity < 3)
    {
        return BACKEND_STATUS_NO_SPACE;
    }
    if(memory_map->regions == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    memory_map->regions[0] = (backend_memory_region_t) {
        .base = 0,
        .length = PAGE_TABLE_STACK_BASE,
        .type = BACKEND_MEMORY_REGION_RESERVED,
        .flags = BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED
    };
    memory_map->regions[1] = (backend_memory_region_t) {
        .base = PAGE_TABLE_STACK_BASE,
        .length = PHYS_PAGED_MEM - PAGE_TABLE_STACK_BASE,
        .type = BACKEND_MEMORY_REGION_BACKEND_RESERVED,
        .flags = BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED
    };
    memory_map->regions[2] = (backend_memory_region_t) {
        .base = PHYS_PAGED_MEM,
        .length = PHYSICAL_MEMORY - PHYS_PAGED_MEM,
        .type = BACKEND_MEMORY_REGION_USABLE,
        .flags = BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED
    };
    return BACKEND_STATUS_OK;
}

backend_status_t backend_get_virtual_address_bits(
    uint32_t *virtual_address_bits_out)
{
    if(virtual_address_bits_out == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    *virtual_address_bits_out = TOTAL_BITS_VIRT_MEM;
    return BACKEND_STATUS_OK;
}

static backend_status_t find_record_leaf(backend_virtual_address_t virtual_page,
    PageTableEntry_t **leaf_out)
{
    if(!valid_virtual_address(virtual_page) ||
       virtual_page % PHYSICAL_MEMORY_FRAME_SIZE != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    PageTableEntry_t *leaf = locate_leaf(virtual_page, 0, NULL, NULL);
    if(leaf == NULL || (*leaf & PAGE_TABLE_FLAG_VALID) == 0)
    {
        return BACKEND_STATUS_NOT_FOUND;
    }
    *leaf_out = leaf;
    return BACKEND_STATUS_OK;
}

static uint32_t record_flags_from_entry(PageTableEntry_t entry)
{
    uint32_t flags = 0;
    if((entry & PAGE_TABLE_FLAG_DIRTY) != 0)
    {
        flags |= BACKEND_RECORD_FLAG_DIRTY;
    }
    if((entry & LINUX_PAGE_TABLE_FLAG_SWAP) != 0)
    {
        flags |= BACKEND_RECORD_FLAG_SWAP;
    }
    return flags;
}

static PageTableEntry_t record_flags_to_entry(uint32_t flags)
{
    PageTableEntry_t entry_flags = 0;
    if((flags & BACKEND_RECORD_FLAG_DIRTY) != 0)
    {
        entry_flags |= PAGE_TABLE_FLAG_DIRTY;
    }
    if((flags & BACKEND_RECORD_FLAG_SWAP) != 0)
    {
        entry_flags |= LINUX_PAGE_TABLE_FLAG_SWAP;
    }
    return entry_flags;
}

backend_status_t backend_get_v2p_record_flags(backend_virtual_address_t virtual_page,
    uint32_t *flags_out)
{
    if(flags_out == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    PageTableEntry_t *leaf;
    backend_status_t status = find_record_leaf(virtual_page, &leaf);
    if(status == BACKEND_STATUS_OK)
    {
        *flags_out = record_flags_from_entry(*leaf);
    }
    return status;
}

backend_status_t backend_set_v2p_record_flags(backend_virtual_address_t virtual_page,
    uint32_t mask, uint32_t values)
{
    if((mask & ~BACKEND_RECORD_FLAGS_ALL) != 0 || (values & ~mask) != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    PageTableEntry_t *leaf;
    backend_status_t status = find_record_leaf(virtual_page, &leaf);
    if(status == BACKEND_STATUS_OK)
    {
        PageTableEntry_t entry_mask = record_flags_to_entry(mask);
        PageTableEntry_t entry_values = record_flags_to_entry(values);
        *leaf = (*leaf & ~entry_mask) | entry_values;
    }
    return status;
}

static int expunge_mapping(VirtualAddress_t virt)
{
    if(!valid_virtual_address(virt))
    {
        return -EINVAL;
    }

    PageTableEntry_t *parents[NUMBER_OF_PAGE_TABLES] = { 0 };
    PhysicalAddress_t child_tables[NUMBER_OF_PAGE_TABLES - 1] = { 0 };
    PageTableEntry_t *leaf = locate_leaf(virt, 0, parents, child_tables);
    if(leaf == NULL || (*leaf & PAGE_TABLE_FLAG_VALID) == 0)
    {
        return -ENOENT;
    }

    PhysicalAddress_t phys = entry_physical_address(*leaf);
    if(!protect_physical_page(phys, 1, 1, 0))
    {
        int error = errno;
        printk("Unable to restore default page permissions: %d\n", error);
        return -error;
    }
    *leaf = 0;
    int status = 0;

    /* Reclaim empty lower-level tables, retaining the root table. */
    for(int level = NUMBER_OF_PAGE_TABLES - 2; level >= 0; --level)
    {
        if(parents[level] == NULL || !page_table_is_empty(child_tables[level]))
        {
            break;
        }

        *parents[level] = 0;
        status = release_page_table(child_tables[level]);
        if(status < 0)
        {
            return status;
        }
    }
    return 0;
}
