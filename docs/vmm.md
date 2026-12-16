# Virtual Memory Translation

The current four-level page-table implementation is in `backend/linux/memory.c`; its address definitions and API are in `backend/linux/include/linux_memory.h`.

## Address and Table Layout

Virtual addresses are 64 bits wide. The upper 16 bits must be zero; the lower 48 bits contain four 9-bit table indices followed by a 12-bit page offset. Each page-table entry is 8 bytes. Its upper 48 bits hold a physical address, while the low 16 bits hold flags. The Linux backend uses read, write, execute, dirty, and valid flags. Mappings start non-executable.

The root table starts at physical offset `PAGE_TABLES` (32 MiB). Free table-page addresses are held in the helpers array stack, whose backing array is in the `PAGE_TABLES_STACK` region immediately before the root. Allocation pops the next address; expunging an empty table pushes its page back. The remaining table pages are reserved up to `PHYS_PAGED_MEM` (36 MiB). Physical addresses are offsets into the Linux backend's 128 MiB `physical_memory` buffer, which `create_memory()` allocates and owns.

## Operations

- `fill_in_translation(virt, phys)` creates intermediate tables as needed and maps an aligned physical page at `virt` with read and write permissions enabled and execution disabled.
- `configure(virt, readable, writable, executable)` sets the permission bits on an existing mapping and applies them to the corresponding page in the Linux physical-memory mapping.
- `walk(virt, phys_out)` translates a virtual address, including its page offset, into the physical address output parameter.
- `expunge(virt)` removes a mapping and reclaims empty lower-level tables.
- `clear_tlb()` and `clear_tlb_entry()` are no-ops in the hosted Linux backend because it has no hardware TLB.

Page-table operations return `0` on success and a negative errno value on failure. Memory-size and page-count queries return their values directly.

`total_virtual_memory()` and `total_physical_memory()` report address-space and backing-memory sizes. `total_virtual_pages()` and `total_physical_pages()` report the corresponding capacities using the backend's 4 KiB page size.

The Linux backend applies permissions to the physical-memory buffer page with `mprotect()`. Virtual aliases of the same physical frame therefore share the host protection; separate host mappings per virtual address are not implemented.

`pretty_print_vm()` in `helpers/helpers.c` prints the reserved physical-device prefix, then walks valid table branches and reports mapped pages individually while coalescing free adjacent ranges.

`pretty_print_free_physical_memory()` counts unique physical frames referenced by valid leaf entries and reports unreferenced frames above `PHYS_PAGED_MEM`, excluding the reserved physical-memory region. It also reports free page-table stack entries out of `PAGE_TABLE_STACK_CAPACITY`.

The page tables are currently software data structures in the Linux memory buffer. The backend does not install them into a processor's MMU. The operations return `void`, so invalid addresses or missing mappings are ignored; page-table allocation failures are reported with `printk()`.
