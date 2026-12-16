#include "helpers/helpers.h"

#include "backend/debugging.h"
#include "backend/memory.h"

typedef struct VMPrintState {
    uint64_t free_start;
    uint64_t free_end;
    int has_free_range;
} VMPrintState_t;

static uint64_t max_address(uint64_t left, uint64_t right)
{
    return left > right ? left : right;
}

static void flush_free_range(VMPrintState_t *state)
{
    if(!state->has_free_range)
    {
        return;
    }

    uint64_t first_page = state->free_start / VIRTUAL_PAGE_SIZE;
    uint64_t end_page = state->free_end / VIRTUAL_PAGE_SIZE;
    printk("  FREE pages [%llu, %llu), bytes [0x%llx, 0x%llx)\n",
        (unsigned long long)first_page,
        (unsigned long long)end_page,
        (unsigned long long)state->free_start,
        (unsigned long long)state->free_end);
    state->has_free_range = 0;
}

static void append_free_range(VMPrintState_t *state, uint64_t start, uint64_t end)
{
    if(end <= start)
    {
        return;
    }

    if(state->has_free_range && start <= state->free_end)
    {
        if(end > state->free_end)
        {
            state->free_end = end;
        }
        return;
    }

    flush_free_range(state);
    state->free_start = start;
    state->free_end = end;
    state->has_free_range = 1;
}

static PageTableEntry_t *physical_page_table(uint64_t physical_address)
{
    if(physical_memory == NULL || physical_address < PAGE_TABLES ||
       physical_address >= PHYS_PAGED_MEM ||
       physical_address % VIRTUAL_PAGE_SIZE != 0 ||
       PHYS_PAGED_MEM - physical_address < VIRTUAL_PAGE_SIZE)
    {
        return NULL;
    }

    return (PageTableEntry_t *)((unsigned char *)physical_memory + physical_address);
}

static void print_mapping(VMPrintState_t *state,
    uint64_t virtual_address, PageTableEntry_t entry)
{
    flush_free_range(state);

    uint16_t flags = (uint16_t)(entry & UINT64_C(0xffff));
    uint64_t physical_address = (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
    uint64_t page_number = virtual_address / VIRTUAL_PAGE_SIZE;
    uint64_t physical_page_number = physical_address / VIRTUAL_PAGE_SIZE;

    printk("  PAGE %llu: VA 0x%llx -> PA 0x%llx (physical page %llu, ",
        (unsigned long long)page_number,
        (unsigned long long)virtual_address,
        (unsigned long long)physical_address,
        (unsigned long long)physical_page_number);

    int has_access = 0;
    if((flags & PAGE_TABLE_FLAG_READ) != 0)
    {
        printk("READ");
        has_access = 1;
    }
    if((flags & PAGE_TABLE_FLAG_WRITE) != 0)
    {
        printk(has_access ? "|WRITE" : "WRITE");
        has_access = 1;
    }
    if((flags & PAGE_TABLE_FLAG_EXECUTE) != 0)
    {
        printk(has_access ? "|EXECUTE" : "EXECUTE");
        has_access = 1;
    }
    if(!has_access)
    {
        printk("no access");
    }

    if((flags & PAGE_TABLE_FLAG_DIRTY) != 0)
    {
        printk(", dirty");
    }
    printk(")\n");
}

static void print_page_table(VMPrintState_t *state,
    uint64_t table_address, unsigned int level, uint64_t virtual_base,
    uint64_t reserved_end)
{
    unsigned int level_shift = BITS_FOR_OFFSET +
        BITS_PER_PAGE_TABLE * (NUMBER_OF_PAGE_TABLES - level - 1);
    uint64_t entry_span = UINT64_C(1) << level_shift;
    uint64_t table_span = entry_span * (UINT64_C(1) << BITS_PER_PAGE_TABLE);
    PageTableEntry_t *table = physical_page_table(table_address);

    if(table == NULL)
    {
        append_free_range(state, max_address(virtual_base, reserved_end),
            virtual_base + table_span);
        return;
    }

    for(uint64_t index = 0; index < (UINT64_C(1) << BITS_PER_PAGE_TABLE); ++index)
    {
        uint64_t entry_start = virtual_base + index * entry_span;
        uint64_t entry_end = entry_start + entry_span;
        if(entry_end <= reserved_end)
        {
            continue;
        }

        uint64_t printable_start = max_address(entry_start, reserved_end);
        PageTableEntry_t entry = table[index];
        if((entry & PAGE_TABLE_FLAG_VALID) == 0)
        {
            append_free_range(state, printable_start, entry_end);
            continue;
        }

        if(level + 1 == NUMBER_OF_PAGE_TABLES)
        {
            print_mapping(state, entry_start, entry);
            continue;
        }

        uint64_t child_table_address =
            (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
        if(physical_page_table(child_table_address) == NULL)
        {
            flush_free_range(state);
            printk("  INVALID PAGE TABLE at VA range [0x%llx, 0x%llx)\n",
                (unsigned long long)printable_start,
                (unsigned long long)entry_end);
            continue;
        }

        print_page_table(state, child_table_address, level + 1,
            entry_start, reserved_end);
    }
}

static void mark_mapped_physical_pages(uint64_t table_address,
    unsigned int level, uint8_t *mapped_pages, uint64_t page_count,
    uint64_t page_size)
{
    PageTableEntry_t *table = physical_page_table(table_address);
    if(table == NULL)
    {
        return;
    }

    for(uint64_t index = 0; index < (UINT64_C(1) << BITS_PER_PAGE_TABLE); ++index)
    {
        PageTableEntry_t entry = table[index];
        if((entry & PAGE_TABLE_FLAG_VALID) == 0)
        {
            continue;
        }

        if(level + 1 == NUMBER_OF_PAGE_TABLES)
        {
            uint64_t physical_address =
                (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
            uint64_t page_index = physical_address / page_size;
            if(page_index < page_count)
            {
                mapped_pages[page_index / 8] |= (uint8_t)(1u << (page_index % 8));
            }
            continue;
        }

        uint64_t child_table_address =
            (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
        if(physical_page_table(child_table_address) != NULL)
        {
            mark_mapped_physical_pages(child_table_address, level + 1,
                mapped_pages, page_count, page_size);
        }
    }
}

void pretty_print_vm(void)
{
    const uint64_t virtual_size = total_virtual_memory();
    const uint64_t page_count = total_virtual_pages();

    const uint64_t reserved_end = PHYS_PAGED_MEM < virtual_size
        ? PHYS_PAGED_MEM : virtual_size;

    printk("Virtual address space: %llu bytes, %llu pages\n",
        (unsigned long long)virtual_size,
        (unsigned long long)page_count);

    if(physical_memory == NULL)
    {
        printk("  Page tables are unavailable (physical memory not initialized).\n");
        return;
    }

    printk("  PAGES [0, %llu), bytes [0x0, 0x%llx): physical device memory\n",
        (unsigned long long)(reserved_end / VIRTUAL_PAGE_SIZE),
        (unsigned long long)reserved_end);

    VMPrintState_t state = { 0 };
    print_page_table(&state, PAGE_TABLES, 0, 0, reserved_end);
    flush_free_range(&state);
}

void pretty_print_free_physical_memory(void)
{
    if(physical_memory == NULL)
    {
        printk("Physical memory is not initialized.\n");
        return;
    }

    const uint64_t page_size = get_page_size();
    const uint64_t page_count = total_physical_pages();
    const uint64_t total_bytes = total_physical_memory();
    if(page_size == 0 || page_count == 0 || total_bytes == 0)
    {
        printk("Physical memory page information is unavailable.\n");
        return;
    }

    const uint64_t bitmap_size = (page_count + 7) / 8;
    uint8_t mapped_pages[bitmap_size];
    for(uint64_t index = 0; index < bitmap_size; ++index)
    {
        mapped_pages[index] = 0;
    }

    mark_mapped_physical_pages(PAGE_TABLES, 0, mapped_pages,
        page_count, page_size);

    uint64_t first_allocatable_page = (PHYS_PAGED_MEM + page_size - 1) / page_size;
    uint64_t free_pages = 0;
    for(uint64_t page = first_allocatable_page; page < page_count; ++page)
    {
        if((mapped_pages[page / 8] & (uint8_t)(1u << (page % 8))) == 0)
        {
            ++free_pages;
        }
    }

    uint64_t free_percent = (free_pages * 100) / page_count;
    uint64_t free_page_tables;
    printk("Physical memory free (not currently paged): %llu out of %llu bytes; "
        "%llu out of %llu pages (%llu%% free)\n",
        (unsigned long long)(free_pages * page_size),
        (unsigned long long)total_bytes,
        (unsigned long long)free_pages,
        (unsigned long long)page_count,
        (unsigned long long)free_percent);

    if(free_page_table_count(&free_page_tables) == 0)
    {
        uint64_t allocated_page_tables =
            PAGE_TABLE_STACK_CAPACITY - free_page_tables;
        printk("Page-table pages available: %llu out of %llu (%llu allocated; %llu total including root)\n",
            (unsigned long long)free_page_tables,
            (unsigned long long)PAGE_TABLE_STACK_CAPACITY,
            (unsigned long long)allocated_page_tables,
            (unsigned long long)(allocated_page_tables + 1));
    }
    else
    {
        printk("Page-table availability could not be queried.\n");
    }
}

void pretty_print_page_table_usage(VirtualAddress_t virtual_address,
    unsigned int level)
{
    if(level == 0 || level > NUMBER_OF_PAGE_TABLES)
    {
        printk("Page table usage for VA 0x%llx at level %u: (N/A)\n",
            (unsigned long long)virtual_address, level);
        return;
    }

    PhysicalAddress_t translated_address;
    if(walk(virtual_address, &translated_address) < 0)
    {
        printk("Page table usage for VA 0x%llx at level %u: (N/A)\n",
            (unsigned long long)virtual_address, level);
        return;
    }

    const uint64_t entry_count = UINT64_C(1) << BITS_PER_PAGE_TABLE;
    uint64_t table_address = PAGE_TABLES;
    for(unsigned int current_level = 1; current_level < level; ++current_level)
    {
        PageTableEntry_t *table = physical_page_table(table_address);
        if(table == NULL)
        {
            printk("Page table usage for VA 0x%llx at level %u: (N/A)\n",
                (unsigned long long)virtual_address, level);
            return;
        }

        unsigned int shift = BITS_FOR_OFFSET +
            BITS_PER_PAGE_TABLE * (NUMBER_OF_PAGE_TABLES - current_level - 1);
        uint64_t index = (virtual_address >> shift) & (entry_count - 1);
        PageTableEntry_t entry = table[index];
        if((entry & PAGE_TABLE_FLAG_VALID) == 0)
        {
            printk("Page table usage for VA 0x%llx at level %u: (N/A)\n",
                (unsigned long long)virtual_address, level);
            return;
        }

        table_address = (entry >> 16) & PAGE_TABLE_ENTRY_ADDRESS_MASK;
    }

    PageTableEntry_t *page_table = physical_page_table(table_address);
    if(page_table == NULL)
    {
        printk("Page table usage for VA 0x%llx at level %u: (N/A)\n",
            (unsigned long long)virtual_address, level);
        return;
    }

    uint64_t used_entries = 0;
    for(uint64_t index = 0; index < entry_count; ++index)
    {
        if((page_table[index] & PAGE_TABLE_FLAG_VALID) != 0)
        {
            ++used_entries;
        }
    }

    const uint64_t used_percent = (used_entries * 100) / entry_count;
    printk("Page table usage for VA 0x%llx at level %u: %llu out of %llu entries (%llu%% full)\n",
        (unsigned long long)virtual_address,
        level,
        (unsigned long long)used_entries,
        (unsigned long long)entry_count,
        (unsigned long long)used_percent);
}

void pretty_print_hardware(const HardwareDescriptor_t *hardware_table)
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
