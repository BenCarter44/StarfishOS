# Driver Loader

Driver metadata and creation are defined by `includes/core/loader.h` and `core/loader.c`. A `DriverInfo_t` records the driver type, an app/hardware ID union, virtual memory boundaries, trigger method, task endpoints, and a `driver_main` function pointer.

## Memory Layout

`DriverMM_t` contains ordered boundaries: `text`, `init_data`, `global_data`, `heap`, and `stack`. The input values describe offsets from the image's original text base. `create_driver()` uses `stack - text` as the requested size, validates the boundary order, and asks the VMM to allocate that range. It relocates every boundary by preserving its offset from `text`.

## Driver Map

The updated `DriverInfo_t` is copied into the first unused slot at physical `DRIVER_MAP` (24 MiB). The available map space ends at `PHYSICAL_MEM_MAP` (28 MiB), and capacity is calculated from that span and `sizeof(DriverInfo_t)`. A slot with `memory_locations.stack == 0` is treated as unused.

`create_driver()` returns zero on success, `-EINVAL` for a null or invalid layout, and `-ENOMEM` when the map or VMM cannot supply space. It reserves backing pages and records metadata, but it does not copy executable image bytes. Driver destruction and map-slot reclamation are not implemented.

## Dispatch

`run_driver(driver)` invokes `driver_main` and returns its result. `intake_event(driver)` currently invokes only `tasks[0].entry`; a missing entry returns `-EINVAL`. Trigger methods (`POLL`, `ASYNC`, and `SEQ`) are represented in metadata but do not yet change dispatch behavior.
