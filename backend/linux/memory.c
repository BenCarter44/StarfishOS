
#include "linux_memory.h"
#include "linux_debugging.h"
#include "backend/debugging.h"
#include "helpers/helpers.h"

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
_Static_assert(DRIVER_MAP < PHYSICAL_MEM_MAP &&
    PHYSICAL_MEM_MAP < PAGE_TABLES_BASE &&
    PHYSICAL_MEM_MAP < PAGE_TABLE_STACK_BASE &&
    PAGE_TABLE_STACK_BASE < PAGE_TABLES_BASE &&
    PAGE_TABLES_BASE < PAGE_TABLES_LIMIT &&
    PHYS_PAGED_MEM <= PHYSICAL_MEMORY,
    "Physical-memory regions must be ordered and within the backing buffer");
_Static_assert(PAGE_TABLE_STORAGE_PAGE_COUNT > 0,
    "The physical layout must reserve page-table storage");
_Static_assert(PAGE_TABLE_STACK_CAPACITY >= PAGE_TABLE_STORAGE_PAGE_COUNT - 1,
    "The page-table stack must hold every non-root table page");

void *physical_memory;

static array_stack_t page_table_stack_descriptor;
static array_stack_t *page_table_stack = &page_table_stack_descriptor;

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
    if(stack_pop(page_table_stack, &address))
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
    if(!stack_push(page_table_stack, &address))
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

int create_memory(void)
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

    // Keep the physical-memory descriptor in the reserved metadata area.
    DiskDescriptor_t* dd = (DiskDescriptor_t *)
        ((unsigned char *)physical_memory + MEM_INFO);

    strcpy(dd->name, "PhysicalMemory");
    dd->paged_start = PHYS_PAGED_MEM;
    dd->priority = 0;
    dd->frame_size = PHYSICAL_MEMORY_FRAME_SIZE;
    dd->frames = PHYSICAL_MEMORY_FRAMES;
    dd->loss = 0;

    void *stack_storage = (unsigned char *)physical_memory + PAGE_TABLE_STACK_BASE;
    if(!stack_init(&page_table_stack, stack_storage, sizeof(PhysicalAddress_t),
        PAGE_TABLE_STACK_CAPACITY))
    {
        printk("Error creating physical memory: cannot initialize page-table stack.\n");
        munmap(physical_memory, PHYSICAL_MEMORY);
        physical_memory = NULL;
        return -ENOMEM;
    }

    /* Push high addresses first so the first pop returns the lowest free page. */
    for(PhysicalAddress_t address = PAGE_TABLES_LIMIT - PHYSICAL_MEMORY_FRAME_SIZE;
        address > PAGE_TABLES_BASE; address -= PHYSICAL_MEMORY_FRAME_SIZE)
    {
        if(!stack_push(page_table_stack, &address))
        {
            printk("Error creating physical memory: page-table stack is too small.\n");
            munmap(physical_memory, PHYSICAL_MEMORY);
            physical_memory = NULL;
            return -ENOMEM;
        }
    }

    memset((unsigned char *)physical_memory + PAGE_TABLES_BASE, 0,
        PHYSICAL_MEMORY_FRAME_SIZE);

    for(VirtualAddress_t address = 0; address < PHYS_PAGED_MEM;
        address += PHYSICAL_MEMORY_FRAME_SIZE)
    {
        int status = fill_in_translation(address, address);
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

int create_disk(void **disk_memory_out)
{
    if(disk_memory_out == NULL)
    {
        return -EINVAL;
    }
    *disk_memory_out = NULL;

    int disk_fd = open(DISK_IMAGE_PATH, O_RDWR | O_CREAT, 0600);
    if(disk_fd == -1)
    {
        int error = errno;
        printk("Error opening disk image %s: %d\n", DISK_IMAGE_PATH, error);
        return -error;
    }

    struct stat disk_stat;
    if(fstat(disk_fd, &disk_stat) == -1)
    {
        int error = errno;
        close(disk_fd);
        printk("Error checking disk image %s: %d\n", DISK_IMAGE_PATH, error);
        return -error;
    }

    if(disk_stat.st_size < (off_t)DISK_MEMORY &&
       ftruncate(disk_fd, (off_t)DISK_MEMORY) == -1)
    {
        int error = errno;
        close(disk_fd);
        printk("Error sizing disk image %s: %d\n", DISK_IMAGE_PATH, error);
        return -error;
    }

    void* disk = mmap(NULL, DISK_MEMORY, PROT_READ | PROT_WRITE, MAP_SHARED, disk_fd, 0);
    if(disk == MAP_FAILED)
    {
        int error = errno;
        close(disk_fd);
        printk("Error mapping disk image %s: %d\n", DISK_IMAGE_PATH, error);
        return -error;
    }

    close(disk_fd);

    DiskDescriptor_t* dd = (DiskDescriptor_t*)((unsigned char*)disk + MEM_INFO);
    strcpy(dd->name, "DiskMemory");
    dd->paged_start = DISK_PAGED_MEM;
    dd->priority = 1;
    dd->frame_size = DISK_MEMORY_BLOCK_SIZE;
    dd->frames = DISK_MEMORY_BLOCK;
    dd->loss = 0;

    *disk_memory_out = disk;
    return 0;
}

uint64_t total_virtual_memory(void)
{
    return VIRTUAL_MEMORY_SIZE;
}

uint64_t total_physical_memory(void)
{
    return PHYSICAL_MEMORY;
}

uint64_t get_page_size(void)
{
    return PHYSICAL_MEMORY_FRAME_SIZE;
}

uint64_t total_virtual_pages(void)
{
    return VIRTUAL_MEMORY_SIZE / PHYSICAL_MEMORY_FRAME_SIZE;
}

uint64_t total_physical_pages(void)
{
    return PHYSICAL_MEMORY / PHYSICAL_MEMORY_FRAME_SIZE;
}


int clear_tlb(void)
{
    /* The Linux backend has no hardware TLB to invalidate. */
    return 0;
}

int free_page_table_count(uint64_t *count_out)
{
    if(count_out == NULL)
    {
        return -EINVAL;
    }
    if(physical_memory == NULL || page_table_stack->array == NULL)
    {
        return -ENOMEM;
    }

    *count_out = page_table_stack->count;
    return 0;
}

int clear_tlb_entry(VirtualAddress_t virt)
{
    if(!valid_virtual_address(virt))
    {
        return -EINVAL;
    }
    /* The Linux backend has no hardware TLB to invalidate. */
    return 0;
}

int fill_in_translation(VirtualAddress_t virt, PhysicalAddress_t phys)
{
    if(!valid_virtual_address(virt) || !valid_physical_page(phys))
    {
        return -EINVAL;
    }

    PageTableEntry_t *leaf = locate_leaf(virt, 1, NULL, NULL);
    if(leaf == NULL)
    {
        printk("Unable to create page-table translation for 0x%llx.\n",
            (unsigned long long)virt);
        return -ENOMEM;
    }

    if((*leaf & PAGE_TABLE_FLAG_VALID) != 0)
    {
        PhysicalAddress_t previous_phys = entry_physical_address(*leaf);
        if(previous_phys != phys &&
           !protect_physical_page(previous_phys, 1, 1, 0))
        {
            int error = errno;
            printk("Unable to restore previous page permissions: %d\n", error);
            return -error;
        }
    }

    if(!protect_physical_page(phys, 1, 1, 0))
    {
        int error = errno;
        printk("Unable to set default page permissions: %d\n", error);
        return -error;
    }

    *leaf = encode_entry(phys, PAGE_TABLE_FLAG_VALID |
        PAGE_TABLE_FLAG_READ | PAGE_TABLE_FLAG_WRITE);
    return clear_tlb_entry(virt);
}

int configure(VirtualAddress_t virt, int readable, int writable, int executable)
{
    if(!valid_virtual_address(virt))
    {
        return -EINVAL;
    }

    PageTableEntry_t *leaf = locate_leaf(virt, 0, NULL, NULL);
    if(leaf == NULL || (*leaf & PAGE_TABLE_FLAG_VALID) == 0)
    {
        return -ENOENT;
    }

    PhysicalAddress_t phys = entry_physical_address(*leaf);
    if(!protect_physical_page(phys, readable != 0, writable != 0,
        executable != 0))
    {
        int error = errno;
        printk("Unable to configure page permissions: %d\n", error);
        return -error;
    }

    uint16_t flags = (uint16_t)(*leaf & PAGE_TABLE_ENTRY_FLAGS_MASK);
    flags &= (uint16_t)~(PAGE_TABLE_FLAG_READ | PAGE_TABLE_FLAG_WRITE |
        PAGE_TABLE_FLAG_EXECUTE);
    if(readable)
    {
        flags |= PAGE_TABLE_FLAG_READ;
    }
    if(writable)
    {
        flags |= PAGE_TABLE_FLAG_WRITE;
    }
    if(executable)
    {
        flags |= PAGE_TABLE_FLAG_EXECUTE;
    }
    flags |= PAGE_TABLE_FLAG_VALID;
    *leaf = encode_entry(phys, flags);
    return clear_tlb_entry(virt);
}

int expunge(VirtualAddress_t virt)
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
    int status = clear_tlb_entry(virt);
    if(status < 0)
    {
        return status;
    }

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

// This walk is normally performed by hardware.
int walk(VirtualAddress_t virt, PhysicalAddress_t* phys)
{
    if(phys == NULL)
    {
        return -EINVAL;
    }

    *phys = 0;
    if(!valid_virtual_address(virt))
    {
        return -EINVAL;
    }

    PageTableEntry_t *leaf = locate_leaf(virt, 0, NULL, NULL);
    if(leaf == NULL || (*leaf & PAGE_TABLE_FLAG_VALID) == 0)
    {
        return -ENOENT;
    }

    PhysicalAddress_t translated = entry_physical_address(*leaf) +
        (virt & (PHYSICAL_MEMORY_FRAME_SIZE - 1));
    *phys = translated;
    return 0;
}
