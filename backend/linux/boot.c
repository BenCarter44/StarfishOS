
#include "backend/debugging.h"
#include "backend/hardware.h"
#include "core/start.h"
#include "helpers/helpers.h"
#include "linux_memory.h"
#include "backend/context_switch.h"
#include "linux_switch.h"

int main(void)
{
    int memory_status = create_memory();
    if(memory_status < 0)
    {
        printk("Boot failed: could not create physical memory (%d).\n",
            -memory_status);
        return 1;
    }

    void *disk_memory = NULL;
    int disk_status = create_disk(&disk_memory);
    if(disk_status < 0)
    {
        printk("Boot failed: could not create disk memory (%d).\n", -disk_status);
        munmap(physical_memory, PHYSICAL_MEMORY);
        return 1;
    }

    HardwareDescriptor_t *hardware_table = create_hardware_table(physical_memory, disk_memory);
    if(hardware_table == NULL)
    {
        printk("Boot failed: could not create hardware table.\n");
        munmap(physical_memory, PHYSICAL_MEMORY);
        munmap(disk_memory, DISK_MEMORY);
        return 1;
    }

    pretty_print_hardware(hardware_table);
    pretty_print_vm();

    // let's run a test!

    uint64_t page_size = get_page_size();

    for(int i = 0; i < 6; i++)
    {
        VirtualAddress_t virt = (uint64_t)i * page_size + PHYS_PAGED_MEM;

        PhysicalAddress_t phys;
        int err = walk(virt, &phys);
        printk("Got: %d for attempting to access virt: 0x%llx --> 0x%llx\n", err, virt, phys);
        // try alloc
        

        // physical allocator .... the memory.c only does paging, not
        // allocation. (Does allocate page tables, but that is it)

        phys = i * get_page_size() + PHYS_PAGED_MEM + get_page_size();

        err = fill_in_translation(virt, phys);
        printk("Got: %d for attempting to fill in: 0x%llx --> 0x%llx\n", err, virt, phys);

        err = walk(virt, &phys);
        printk("Got: %d for attempting to access virt: 0x%llx --> 0x%llx\n", err, virt, phys);
    }

    for(int i = 0; i < 2; i++)
    {
        VirtualAddress_t virt = (uint64_t)i * page_size + PHYS_PAGED_MEM;

        int err = expunge(virt);
        printk("Got: %d for attempting to expunge virt: 0x%llx\n", err, virt);

        PhysicalAddress_t phys;
        err = walk(virt, &phys);
        printk("Got: %d for attempting to access virt: 0x%llx --> 0x%llx\n", err, virt, phys);
    }

    pretty_print_vm();

    
    printk("Pages Kernel: %u\n", PHYS_PAGED_MEM / get_page_size());
    for(uint64_t i = 0; i < PHYS_PAGED_MEM / get_page_size(); i++)
    {
        VirtualAddress_t virt = i * get_page_size();

        PhysicalAddress_t phys;
        int err = walk(virt, &phys);
        if(err < 0 || virt != phys)
        {
            printk("Got: %d for attempting to access virt: 0x%llx --> 0x%llx\n", err, virt, phys);
        }
    }

    printk("Pages Kernel: %u\n", PHYS_PAGED_MEM / get_page_size());
    for(uint64_t i = PHYS_PAGED_MEM / get_page_size(); i < total_physical_memory() / get_page_size(); i++)
    {
        VirtualAddress_t virt = i * get_page_size();

        PhysicalAddress_t phys;
        // int err = walk(virt, &phys);
        phys = virt;
        int err = fill_in_translation(virt, phys);
        if(err < 0)
        {
            printk("Got: %d for attempting to fill virt: 0x%llx --> 0x%llx\n", err, virt, phys);
        }
    }

    pretty_print_free_physical_memory();
    pretty_print_page_table_usage(7000, 3);
    // pretty_print_vm();


    // test timer

    volatile int repeat = 0;
    volatile cpu_state_t state;
    
    capture_cpu_state((void*)&state);
    printk("Hello! %d\n", repeat);
    repeat++;
    if(repeat < 7)
    {
        resume_cpu_state((void*)&state);
    }


    return 0; // entrypoint(hardware_table);
}
