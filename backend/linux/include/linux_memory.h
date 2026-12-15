#ifndef STARFISH_BACKING_LINUX_MEMORY_H
#define STARFISH_BACKING_LINUX_MEMORY_H

#include "backend/memory.h"

// 128 MB Physical Ram
#define PHYSICAL_MEMORY (128 * MB)
#define PHYSICAL_MEMORY_FRAME_SIZE (4 * KB)
#define PHYSICAL_MEMORY_FRAMES (PHYSICAL_MEMORY / PHYSICAL_MEMORY_FRAME_SIZE)

// 512 MB Disk
#define DISK_MEMORY (512 * MB)
#define DISK_MEMORY_BLOCK_SIZE (4 * KB)
#define DISK_MEMORY_BLOCK (DISK_MEMORY / DISK_MEMORY_BLOCK_SIZE)
#define DISK_IMAGE_PATH "starfish-disk.img"


#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

void* create_memory();
void* create_disk();

#endif
