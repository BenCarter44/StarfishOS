
#include "linux_memory.h"
#include "linux_debugging.h"
#include "backend/debugging.h"

void* create_memory()
{
    void* phys = calloc(PHYSICAL_MEMORY_FRAMES, PHYSICAL_MEMORY_FRAME_SIZE);
    if(phys == NULL)
    {
        printk("Error creating physical memory: %d\n", errno);
        return NULL;
    }

    // now, put the disk descriptor at the start of PHYSICAL_MEM_INFO
    DiskDescriptor_t* dd = (DiskDescriptor_t*)((unsigned char*)phys + MEM_INFO);

    strcpy(dd->name,"PhysicalMemory");
    dd->paged_start = PHYS_PAGED_MEM;
    dd->priority = 0;
    dd->frame_size = PHYSICAL_MEMORY_FRAME_SIZE;
    dd->frames = PHYSICAL_MEMORY_FRAMES;
    dd->loss = 0;
    return phys;
}

void* create_disk()
{
    int disk_fd = open(DISK_IMAGE_PATH, O_RDWR | O_CREAT, 0600);
    if(disk_fd == -1)
    {
        printk("Error opening disk image %s: %d\n", DISK_IMAGE_PATH, errno);
        return NULL;
    }

    struct stat disk_stat;
    if(fstat(disk_fd, &disk_stat) == -1)
    {
        int error = errno;
        close(disk_fd);
        printk("Error checking disk image %s: %d\n", DISK_IMAGE_PATH, error);
        errno = error;
        return NULL;
    }

    if(disk_stat.st_size < (off_t)DISK_MEMORY &&
       ftruncate(disk_fd, (off_t)DISK_MEMORY) == -1)
    {
        int error = errno;
        close(disk_fd);
        printk("Error sizing disk image %s: %d\n", DISK_IMAGE_PATH, error);
        errno = error;
        return NULL;
    }

    void* disk = mmap(NULL, DISK_MEMORY, PROT_READ | PROT_WRITE, MAP_SHARED, disk_fd, 0);
    if(disk == MAP_FAILED)
    {
        int error = errno;
        close(disk_fd);
        printk("Error mapping disk image %s: %d\n", DISK_IMAGE_PATH, error);
        errno = error;
        return NULL;
    }

    close(disk_fd);

    DiskDescriptor_t* dd = (DiskDescriptor_t*)((unsigned char*)disk + MEM_INFO);
    strcpy(dd->name, "DiskMemory");
    dd->paged_start = DISK_PAGED_MEM;
    dd->priority = 1;
    dd->frame_size = DISK_MEMORY_BLOCK_SIZE;
    dd->frames = DISK_MEMORY_BLOCK;
    dd->loss = 0;

    return disk;
}
