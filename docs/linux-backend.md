# Linux Backend

The Linux backend (`backend/linux/`) lets the OS prototype run as a hosted program. Linux-specific system headers are kept in `backend/linux/include/`; shared interfaces are under `includes/backend/`.

## Boot and Hardware Table

`boot.c` is the hosted program entry. It stores the physical-memory buffer in the global `physical_memory`, creates the disk mapping, constructs the hardware table, prints an inventory, and passes the table to the core `entrypoint()`.

`hardware.c` places up to `MAX_NUMBER_OF_HARDWARE_DEVICES` `HardwareDescriptor_t` entries at `physical_memory + PHYS_KERNEL_MEM + HW_TABLE`. Each entry has a name, device type, and pointer to its device descriptor. The current table contains physical memory and disk.

## Memory Devices

`memory.c` creates 128 MiB of physical memory with `calloc`. A `DiskDescriptor_t` is stored at `MEM_INFO`; it describes 4 KiB frames and the reserved/usable memory boundary.

The disk image path is `starfish-disk.img`. `create_disk()` opens or creates it, extends it to at least `DISK_MEMORY` (512 MiB), and maps the first 512 MiB with `MAP_SHARED`. Existing contents are preserved; the file is not shrunk if it is larger. The disk descriptor is written at `MEM_INFO` in the mapping.

## Debug Output

The shared `printk()` interface is implemented by `debugging.c` using hosted formatted output. It appends a newline when the formatted output does not already end in one. Linux/POSIX declarations and standard library dependencies stay in this backend.
