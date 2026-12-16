# Physical Page Allocator

The physical page allocator is implemented in `core/swap.c` and declared in `includes/core/swap.h`.

## Setup and Layout

`setup_memory(physical_memory)` reads the `DiskDescriptor_t` at `MEM_INFO` to obtain the frame size and count. It places a `Page_t` entry for each physical frame at `physical_memory + PHYSICAL_MEM_MAP`. Each entry is exactly 16 bytes: one `used` byte and 15 reserved bytes.

Physical pages below `PHYS_PAGED_MEM` are marked used because they hold reserved areas such as kernel metadata and the page map. Pages from `PHYS_PAGED_MEM` to the end of memory start free. Setup prints free and used counts for this allocatable section.

## API

- `new_page()` marks the first free frame used and returns its physical buffer pointer. If setup has not completed or no page is available, it returns `(void *)(intptr_t)-ENOMEM`.
- `free_page(page)` marks an aligned page from the allocatable region free. Invalid pointers are ignored.
- `memory_page_size()` returns the configured frame size, or zero before setup.
- `physical_memory_buffer()` returns the backing buffer, or `NULL` before setup.

The current Linux backend uses 4 KiB pages. Page contents are not cleared on allocation or release. Disk swapping is not implemented yet.
