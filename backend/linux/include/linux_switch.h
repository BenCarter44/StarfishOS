#ifndef STARFISH_LINUX_CONTEXT_SWITCH_H
#define STARFISH_LINUX_CONTEXT_SWITCH_H

#include "linux_switch_offsets.h"
#include "backend/contract.h"

#include <stddef.h>
#include <stdint.h>
#include <ucontext.h>

typedef struct cpu_state cpu_state_t;

#if defined(__x86_64__)
#define CPU_FPSTATE_CAPACITY (64u * 1024u)
#else
#define CPU_FPSTATE_CAPACITY 1u
#endif

/* 64-byte alignment is required for the XSAVE areas below. */
struct cpu_state {
    /* Keep these fields in sync with linux_switch_offsets.h. */
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rbp;
    uint64_t rbx;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rax;
    uint64_t rsp;
    uint64_t rip;
    uint64_t rflags;
    uint64_t xsave_mask;
    uint64_t xsave_enabled;
    _Alignas(64) unsigned char cooperative_xstate[
        CPU_STATE_COOPERATIVE_XSTATE_CAPACITY];
    ucontext_t environment;
    size_t fpstate_size;
    int environment_valid;
#if defined(__x86_64__)
    _Alignas(64) unsigned char fpstate[CPU_FPSTATE_CAPACITY];
#endif
};

/* capture returns 0 initially, 1 when this saved state is resumed, or <0. */
int capture_cpu_state(void *state);
int resume_cpu_state(void *state);

/* Dispatch a synchronous page-fault event to the registered core handler. */
backend_status_t linux_raise_page_fault(backend_virtual_address_t address);

_Static_assert(offsetof(cpu_state_t, r15) == CPU_STATE_R15_OFFSET,
    "cpu_state_t r15 offset differs from assembly layout");
_Static_assert(offsetof(cpu_state_t, rflags) == CPU_STATE_RFLAGS_OFFSET,
    "cpu_state_t flags offset differs from assembly layout");
_Static_assert(offsetof(cpu_state_t, xsave_mask) == CPU_STATE_XSAVE_MASK_OFFSET,
    "cpu_state_t xsave mask offset differs from assembly layout");
_Static_assert(offsetof(cpu_state_t, xsave_enabled) == CPU_STATE_XSAVE_ENABLED_OFFSET,
    "cpu_state_t xsave flag offset differs from assembly layout");
_Static_assert(offsetof(cpu_state_t, cooperative_xstate) ==
    CPU_STATE_COOPERATIVE_XSTATE_OFFSET,
    "cpu_state_t xstate offset differs from assembly layout");

/* The callback returns the saved state to resume, or NULL to keep the current task.
 * Its work must be safe to run from a signal handler.
 */

#endif
