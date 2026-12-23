#ifndef STARFISH_BACKEND_CONTRACT_H
#define STARFISH_BACKEND_CONTRACT_H

#include <stddef.h>
#include <stdint.h>

#define BACKEND_CONTRACT_ABI_VERSION UINT32_C(1)

/* Caller-provided versioned packages set abi_version and struct_size first. */

typedef uint64_t backend_virtual_address_t;
typedef uint64_t backend_physical_address_t;
typedef int32_t backend_status_t;

/* Status values use zero for success and negative errno-style values on error. */
#define BACKEND_STATUS_OK                  ((backend_status_t)0)
#define BACKEND_STATUS_NOT_FOUND            ((backend_status_t)-2)
#define BACKEND_STATUS_IO_ERROR             ((backend_status_t)-5)
#define BACKEND_STATUS_OUT_OF_MEMORY        ((backend_status_t)-12)
#define BACKEND_STATUS_BAD_ADDRESS          ((backend_status_t)-14)
#define BACKEND_STATUS_INVALID_ARGUMENT     ((backend_status_t)-22)
#define BACKEND_STATUS_NO_SPACE             ((backend_status_t)-28)
#define BACKEND_STATUS_NOT_SUPPORTED        ((backend_status_t)-38)

/* Only USABLE regions may be assigned by the core's physical allocator. */
typedef uint32_t backend_memory_region_type_t;
#define BACKEND_MEMORY_REGION_USABLE           UINT32_C(1)
#define BACKEND_MEMORY_REGION_RESERVED         UINT32_C(2)
#define BACKEND_MEMORY_REGION_BACKEND_RESERVED UINT32_C(3)

#define BACKEND_MEMORY_REGION_FLAG_DIRECT_MAPPED (UINT32_C(1) << 0)

typedef struct backend_memory_region {
    backend_physical_address_t base;
    uint64_t length;
    backend_memory_region_type_t type;
    uint32_t flags;
} backend_memory_region_t;

/*
 * The caller supplies regions and region_capacity. On success, region_count
 * contains the number of entries written. If the buffer is too small, the
 * function returns BACKEND_STATUS_NO_SPACE and reports the required count.
 * For DIRECT_MAPPED regions, virtual_address = direct_map_base + physical_address.
 */
typedef struct backend_memory_map {
    uint32_t abi_version;
    uint32_t struct_size;
    backend_memory_region_t *regions;
    size_t region_capacity;
    size_t region_count;
    uint64_t page_size;
    uint32_t physical_address_bits;
    uint32_t virtual_address_bits;
    backend_virtual_address_t direct_map_base;
} backend_memory_map_t;

typedef struct backend_cpu_context_requirements {
    uint32_t abi_version;
    uint32_t struct_size;
    size_t storage_size;
    size_t storage_alignment;
} backend_cpu_context_requirements_t;

/*
 * CPU state is opaque to the core. It contains the architecture's required
 * register, instruction-pointer, stack-pointer, flag, floating-point, and
 * vector state. The core allocates storage with the size and alignment
 * returned by backend_get_cpu_context_requirements().
 */
typedef struct backend_cpu_context {
    void *storage;
    size_t storage_size;
} backend_cpu_context_t;

typedef enum backend_event_kind {
    BACKEND_EVENT_INTERRUPT = 1,
    BACKEND_EVENT_EXCEPTION = 2
} backend_event_kind_t;

#define BACKEND_EVENT_FLAG_HAS_ERROR_CODE   (UINT64_C(1) << 0)
#define BACKEND_EVENT_FLAG_HAS_FAULT_ADDRESS (UINT64_C(1) << 1)
#define BACKEND_EVENT_FLAG_FROM_USER        (UINT64_C(1) << 2)
#define BACKEND_EVENT_FLAG_PAGE_FAULT       (UINT64_C(1) << 3)

/*
 * `code` contains the backend's interrupt vector or exception code.
 * error_code and fault_address are valid only when their corresponding flags
 * are set. The interrupted_state is the saved state that can be resumed.
 */
typedef struct backend_interrupt_event {
    uint32_t abi_version;
    uint32_t struct_size;
    uint32_t cpu_id;
    uint32_t kind;
    uint64_t flags;
    uint64_t code;
    uint64_t error_code;
    backend_virtual_address_t fault_address;
    backend_cpu_context_t *interrupted_state;
} backend_interrupt_event_t;

/* The handler returns the context the backend should restore next. */
typedef backend_cpu_context_t *(*backend_interrupt_handler_t)(
    const backend_interrupt_event_t *event);

#define BACKEND_MAPPING_READ      (UINT32_C(1) << 0)
#define BACKEND_MAPPING_WRITE     (UINT32_C(1) << 1)
#define BACKEND_MAPPING_EXECUTE   (UINT32_C(1) << 2)

/*
 * Mapping calls operate on one page. Addresses must be page-aligned. A
 * successful set replaces the prior mapping and returns its TLB generation.
 * A successful clear removes the mapping and returns its TLB generation.
 * Every set and clear receives a monotonically increasing global generation.
 * A CPU acknowledgement for generation N guarantees invalidations through N
 * are complete on that CPU. get returns the physical page base without the
 * virtual page offset. The core may reclaim a replaced or unmapped page after
 * its generation completes and no other users reference that page.
 */
backend_status_t backend_set_v2p(backend_virtual_address_t virtual_page,
    backend_physical_address_t physical_page, uint32_t mapping_flags,
    uint64_t *generation_out);
backend_status_t backend_get_v2p(backend_virtual_address_t virtual_address,
    backend_physical_address_t *physical_page_out);
backend_status_t backend_clear_v2p(backend_virtual_address_t virtual_page,
    uint64_t *generation_out);

/* Core-managed records on a mapping. SWAP indicates associated swap backing. */
#define BACKEND_RECORD_FLAG_DIRTY (UINT32_C(1) << 0)
#define BACKEND_RECORD_FLAG_SWAP  (UINT32_C(1) << 1)
#define BACKEND_RECORD_FLAGS_ALL  (BACKEND_RECORD_FLAG_DIRTY | BACKEND_RECORD_FLAG_SWAP)

/*
 * Read all record bits or update the bits selected by mask on one aligned
 * mapped page. A selected bit is set if present in values and cleared
 * otherwise. Unknown mask bits and values outside mask are invalid.
 * New and replacement mappings start with zero record bits. Updating them
 * preserves the translation, permissions and TLB generation.
 */
backend_status_t backend_get_v2p_record_flags(backend_virtual_address_t virtual_page,
    uint32_t *flags_out);
backend_status_t backend_set_v2p_record_flags(backend_virtual_address_t virtual_page,
    uint32_t mask, uint32_t values);

/* Count targeted CPUs whose acknowledged generation is less than generation. */
backend_status_t backend_get_tlb_pending_count(uint64_t generation,
    uint32_t *pending_cpu_count_out);

/* Return physical-memory regions and memory/address-space capabilities. */
backend_status_t backend_get_memory_map(backend_memory_map_t *memory_map);

/* Return the number of implemented virtual-address bits. */
backend_status_t backend_get_virtual_address_bits(
    uint32_t *virtual_address_bits_out);

/* Return the storage requirements for opaque CPU contexts. */
backend_status_t backend_get_cpu_context_requirements(
    backend_cpu_context_requirements_t *requirements_out);

/* Save the running CPU state and later restore a saved CPU context. */
backend_status_t backend_save_cpu_context(backend_cpu_context_t *context_out);
backend_status_t backend_restore_cpu_context(
    const backend_cpu_context_t *context);

/* Register the single core callback for all CPU interrupts and exceptions. */
backend_status_t backend_set_interrupt_handler(
    backend_interrupt_handler_t handler);

/* Return the number of CPUs available to the operating system. */
backend_status_t backend_get_num_cpus(uint32_t *cpu_count_out);

/* Idle the calling CPU until an interrupt wakes it. Returns after wakeup. */
backend_status_t backend_halt(void);

/* Shut down the StarfishOS instance. Success does not return. */
backend_status_t backend_poweroff(void);

/* Write unformatted diagnostic bytes to the backend's debug output. */
backend_status_t backend_debug_write(const char *bytes, size_t length);

/* Write formatted output to the backend's debug output. */
int printk(const char *format, ...);

#endif
