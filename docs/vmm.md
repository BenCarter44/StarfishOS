# Virtual Memory Manager

The VMM is implemented in `core/vmm.c` and declared in `includes/core/vmm.h`. It keeps a free list of virtual ranges and obtains one physical page from `new_page()` for every virtual page it allocates.

## Address Regions

`memory.h` defines a 1 GiB virtual address space. The general free list initially covers `[VM_TASK_START, VM_EVENT_Q)`—currently 32 MiB through 512 MiB. The low `[VM_PASSTHROUGH, VM_TASK_START)` region translates directly into the same offset of the physical-memory buffer. `VM_EVENT_Q` and `VM_JUMBO` regions are reserved and are not currently part of the general allocator.

## API

- `allocate_range(size)` rounds `size` up to page size, reserves a first-fit virtual range, and backs it with physical pages. It returns a signed `virtual_address_t`; failure is `-ENOMEM`. If backing allocation fails partway through, allocated pages are released and the virtual range remains free.
- `free_range(address)` expects the exact base returned by `allocate_range()`. It releases the backing pages and coalesces adjacent free ranges. It returns `-ENOMEM` for an unknown allocation.
- `remaining_mem()` reports free virtual bytes in the general range, not free physical bytes.
- `virtual_address_to_physical(address)` returns the Linux physical-buffer pointer for passthrough addresses or allocated pages; it returns `NULL` for an unmapped address.
- `physical_to_virtual_address(pointer)` performs the reverse lookup and returns `-ENOMEM` when the pointer is not mapped.

These translations are software mappings only; they do not program processor page tables. Mapping metadata uses fixed pools sized for the current 32,768-frame physical-memory configuration.
