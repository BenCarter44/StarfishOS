# StarfishOS Architecture

StarfishOS is a hobby operating system organized around a frontend, core, and backend. It uses a driver model rather than conventional POSIX processes. `helpers/` contains shared support code, and `usermode/` contains driver code built into the current image.

## Layers

- **Frontend (`front/`)**: syscall-facing interfaces. The current implementation is a stub; shared declarations belong in `includes/front/`.
- **Core (`core/`)**: startup coordination, physical page allocation (`swap.c`), virtual range management (`vmm.c`), driver registration (`loader.c`), scheduling (`scheduler.c`), and task dispatch (`router.c`). Public headers live in `includes/core/`.
- **Backend (`backend/`)**: platform-specific memory, boot, hardware discovery, and debug output. The implemented backend is `backend/linux/`; additional backends can use their own subdirectories. Shared backend interfaces are in `includes/backend/`, and platform-only headers are in `backend/<platform>/include/`.
- **Usermode (`usermode/`)**: driver implementations and their support library. `program1.c` is the current example.

## Boot Flow

The Linux backend creates a 128 MiB physical-memory buffer and maps `starfish-disk.img` as a 512 MiB disk. It records both devices in the hardware table, prints their properties, and calls the core `entrypoint()`. The core initializes the page map, prints device names, registers `program1`, calls its `driver_main`, and dispatches its first task (`/hello`).

## Build

Run `make` to build `./starfishOS`. Backend, frontend, helpers, and usermode objects are archived in their module `build/` directories; core objects link directly with those archives. Core, frontend, helpers, usermode, and non-Linux backend objects use `-ffreestanding -fno-builtin`. Linux backend objects use hosted C flags because that backend uses Linux/POSIX and libc services. `make clean` removes build directories and the executable.

The frontend and helper implementations are minimal stubs. No other backend is implemented yet. VMM translations are software bookkeeping; hardware page tables are not yet installed.
