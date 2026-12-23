# StarfishOS backend

The backend owns physical memory and implements address translation and CPU operations. The core decides which frames to allocate, which virtual ranges belong to processes, and which context to run next. Platform code lives in `backend/<platform>/`, with private headers in its `include/` directory. See the [architecture overview](architecture.md) for the backend's place in the OS.

## Portable contract

The version 1 header defines the shared C types and function signatures. Calls return a `backend_status_t` with zero for success and a negative error code for failure. Callers initialize `abi_version` and `struct_size` on versioned packages they supply. [C declarations](../includes/backend/contract.h)

### Boot and core handoff

The selected backend owns the initial boot sequence. It initializes the platform resources required by the core, then calls the core's `entrypoint()`. This keeps platform startup in the backend while handing OS policy and initialization to the core. The core completes OS shutdown and calls `backend_poweroff()` when it is ready to stop the system.

### Physical memory and page mappings

StarfishOS uses one virtual address span divided among processes. At startup, `backend_get_memory_map` reports usable regions, reserved regions, and backend-reserved regions. Only usable regions may be assigned by the core allocator. Reserved regions are unavailable to the allocator; backend-reserved regions are set aside for backend-owned structures such as page tables. The core decides which pages each device needs and tracks those assignments. It accesses the pages through the direct map, where the virtual address equals the direct-map base plus the physical address. The startup model places that base at zero.

The memory map also reports the page size, physical and virtual address widths, and which regions are directly mapped. If the caller's region array is too small, the backend returns `BACKEND_STATUS_NO_SPACE` and the required count.

| Operation | Effect on one page |
| --- | --- |
| `backend_set_v2p` | Installs or replaces a mapping between aligned virtual and physical page bases with read, write, or execute flags. Returns the new generation. |
| `backend_get_v2p` | Looks up an aligned virtual page and writes its physical page base to the output parameter. Physical address zero is a valid result. An unmapped page produces an error status. |
| `backend_clear_v2p` | Removes the mapping for an aligned virtual page and returns the new generation. The core retains responsibility for the old frame. |

Every successful set or clear advances one global generation and requires invalidation of the affected translation across CPU cores. `backend_get_tlb_pending_count(N, ...)` reports how many targeted CPUs still owe an acknowledgement for generation N. Each acknowledgement covers every invalidation through N. Once the count reaches zero, the core may reuse a replaced or removed frame if its other mappings and outstanding uses have ended.

### Mapping bookkeeping

The core can mark an individual mapping dirty (`BACKEND_RECORD_FLAG_DIRTY`) or record that it has swap backing (`BACKEND_RECORD_FLAG_SWAP`). These are portable logical bits. Each backend translates them to its own bookkeeping representation. The Linux backend stores them in software bits in the leaf page-table entry. The core controls when to mark writes and when to perform swap I/O.

`backend_get_v2p_record_flags(page, &flags)` reads the flags for one aligned, mapped virtual page. To change a flag, pass it as the mask to `backend_set_v2p_record_flags(page, mask, values)`. Passing the same flag as `values` sets it, and passing zero clears it. Bits outside the mask retain their state. Record updates preserve access permissions and the TLB generation. Replacing or removing the mapping discards its flags.

### CPU state and event delivery

The core calls `backend_get_num_cpus` for the available CPU count and `backend_get_cpu_context_requirements` for the size and alignment of context storage. It allocates that storage and passes it in a `backend_cpu_context_t`. The backend owns the layout of the saved registers, instruction and stack pointers, flags, floating-point state, and vector state.

For cooperative switching, the core uses `backend_save_cpu_context` and `backend_restore_cpu_context`. For interrupt-driven switching, it registers one global callback with `backend_set_interrupt_handler`. The backend delivers interrupts and CPU exceptions, including page faults, in a `backend_interrupt_event_t`. The core receives the CPU number, saved context, event kind, flags, and backend-specific code. Flags indicate when the fault address and error code are valid. The core interprets the event and returns the context the backend should resume.

### Halt and poweroff

`backend_halt()` idles the calling CPU until an interrupt wakes it. The Linux backend sleeps until a signal handler returns, including the handler for the emulated timer interrupt. After wakeup, the call returns `BACKEND_STATUS_OK` and the core can check for runnable work.

`backend_poweroff()` shuts down the entire StarfishOS instance. The core calls it after completing its shutdown work. Success ends execution, and a backend that cannot power off returns a negative status. On Linux, poweroff exits the hosted process with status zero. [Linux implementation](../backend/linux/power.c)

### Diagnostics and open details

`backend_debug_write` accepts a buffer and byte count for diagnostic output. Formatting can happen before the call.

Open details include direct-map coverage of reserved memory, devices, and page zero, ordering of concurrent mapping updates, CPU participation during online/offline transitions, and the interpretation of platform-specific event codes.

## Linux implementation today

The Linux prototype uses its existing platform APIs. The portable header declares the interface that backends are intended to implement. Build the hosted executable with `make` and run `./starfishOS` on Linux/x86-64.

- **Boot.** The hosted entry point creates a 128 MiB physical-memory buffer and its software page tables. It then calls the core's `entrypoint()`. The core prints memory diagnostics and calls `backend_poweroff()`, which exits the hosted process. [Boot path](../backend/linux/boot.c), [core startup](../core/start.c)
- **Memory.** Four levels of software page tables translate 48-bit virtual addresses with 4 KiB pages. Startup identity-maps the full 128 MiB physical-memory buffer. Linux applies permissions to backing frames with `mprotect()`, so aliases of one frame share host protection. The hosted TLB operations are no-ops, and mapping generations complete immediately. [Memory implementation](../backend/linux/memory.c)
- **CPU and diagnostics.** x86-64 assembly saves and restores execution state. The Linux timer path uses signals to capture an interrupted context. The existing `printk` sends formatted output through the host C library. [Context switch assembly](../backend/linux/context_switch_x86_64.S), [timer handling](../backend/linux/context_switch.c), [debug output](../backend/linux/debugging.c)

During memory initialization, the backend maps the full physical-memory buffer from virtual address zero. The first range, from zero to `PAGE_TABLES_STACK`, is reserved. The `PAGE_TABLES_STACK` range through `PHYS_PAGED_MEM` is backend-reserved for the page-table free-page stack and page tables. Remaining memory is reported as usable to the core allocator. New mappings start readable and writable with execution disabled. [Linux memory definitions](../backend/linux/include/linux_memory.h)
