# StarfishOS architecture

StarfishOS has three layers. Applications and drivers run in userland, the kernel manages OS policy, and the architecture-specific layer supplies the memory and CPU operations the kernel needs.

```mermaid
flowchart TB
    subgraph Userland
        apps[Applications]
        drivers[Userland drivers]
    end
    subgraph Kernel
        syscalls[System call interface]
        subgraph core[StarfishOS core]
            hal[HAL backend]
        end
        subgraph builtins[Kernel-level drivers compiled with the kernel]
            driverhal[HAL frontend]
        end
        syscalls --> core
        hal <--> driverhal
    end
    apps --> syscalls
    drivers --> syscalls
    core --> platform[Architecture-specific memory and CPU management]
```

## How the layers map to the repository

| Layer | Responsibility | Location |
| --- | --- | --- |
| Userland | Applications and drivers request services through system calls. The repository includes an example driver and its support library. | `usermode/` |
| Kernel | The system call interface accepts requests. The core owns allocation, scheduling, driver management, and task routing. | `frontend/` for system calls, `core/` for kernel logic |
| Architecture-specific layer | The backend supplies physical memory, changes page mappings, delivers CPU events, and saves or restores the context selected by the core. | `backend/<platform>/` with shared declarations in `includes/backend/` |

The diagram places kernel-level drivers alongside the core. These quasi-usermode drivers are compiled with the kernel and communicate through the hardware abstraction layer (HAL). “HAL frontend” names the driver side of that interface, and “HAL backend” names the core side. The repository directories `frontend/` and `backend/` refer to the syscall and architecture-specific layers respectively.

## Current prototype

StarfishOS runs as a Linux process. The Linux backend initializes its hosted physical-memory model, then calls the core's `entrypoint()`. The current core entrypoint is minimal. System calls are stubs, and the example userland driver builds into a library for the hosted executable. The userland privilege boundary and the driver HAL shown above remain design goals.

Keeping platform operations behind a shared interface lets future ports reuse kernel policy. Each port must still provide the mapping and CPU guarantees the core relies on. See the [backend contract and Linux implementation](backend.md).
