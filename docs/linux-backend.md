# Linux Backend

The Linux backend (`backend/linux/`) lets the OS prototype run as a hosted program. Linux-specific system headers are kept in `backend/linux/include/`; shared interfaces are under `includes/backend/`.

## Boot and Hardware Table

`boot.c` is the hosted program entry. `memory.c` owns the global `physical_memory` buffer and `create_memory()` allocates it. Memory creation and disk creation return `0` on success or a negative errno value; `create_disk()` writes its mapping through an output pointer. Boot then constructs the hardware table and prints an inventory.

`hardware.c` places up to `MAX_NUMBER_OF_HARDWARE_DEVICES` `HardwareDescriptor_t` entries at `physical_memory + HARDWARE_TABLE`. Each entry has a name, device type, and pointer to its device descriptor. The current table contains physical memory and disk.

## Memory Devices

`memory.c` creates a 128 MiB read/write physical-memory mapping with `mmap`. A `DiskDescriptor_t` is stored at `MEM_INFO`; it describes 4 KiB frames and the reserved/usable memory boundary. New page mappings are read/write and non-executable. `configure()` applies per-frame read/write/execute protections with `mprotect()`.

After initializing the page-table stack and root, `create_memory()` identity-maps every 4 KiB page from physical offset zero up to (but not including) `PHYS_PAGED_MEM`, covering the kernel and reserved metadata region.

The same buffer reserves `PAGE_TABLES` through `PHYS_PAGED_MEM` for the four-level page-table hierarchy. The root table begins at `PAGE_TABLES`; a stack backed by the `PAGE_TABLES_STACK` region supplies and reclaims intermediate table pages.

The backend memory queries report 256 TiB of addressable virtual memory, 128 MiB of physical memory, 68,719,476,736 virtual 4 KiB pages, and 32,768 physical 4 KiB pages as direct return values.

The disk image path is `starfish-disk.img`. `create_disk()` opens or creates it, extends it to at least `DISK_MEMORY` (512 MiB), and maps the first 512 MiB with `MAP_SHARED`. Existing contents are preserved; the file is not shrunk if it is larger. The disk descriptor is written at `MEM_INFO` in the mapping.

## Debug Output

The shared `printk()` interface is implemented by `debugging.c` using hosted formatted output. It appends a newline when the formatted output does not already end in one. The shared helpers provide `pretty_print_hardware()` for device inventory output and `pretty_print_vm()` for the sparse address-space view. Linux/POSIX declarations and standard library dependencies stay in this backend.
