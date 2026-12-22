#include "linux_switch.h"
#include "linux_debugging.h"

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <sys/time.h>

#define CPU_FPSTATE_MAGIC UINT32_C(0x46505853)
#define CPU_FPSTATE_HEADER_OFFSET 464u
#define LINUX_X86_PAGE_FAULT_VECTOR UINT64_C(14)

#if defined(__x86_64__)
typedef struct X86FPStateHeader {
    uint32_t magic;
    uint32_t extended_size;
    uint64_t features;
    uint32_t state_size;
    uint32_t reserved[7];
} X86FPStateHeader_t;

_Static_assert(sizeof(X86FPStateHeader_t) == 48,
    "x86 signal FP state header must be 48 bytes");
#endif

static struct itimerval timer_settings;
static int timer_is_configured;

static backend_interrupt_handler_t interrupt_handler;
static cpu_state_t current_cpu_state_storage;
static backend_cpu_context_t current_cpu_context = {
    .storage = &current_cpu_state_storage,
    .storage_size = sizeof(current_cpu_state_storage)
};
static cpu_state_t *current_cpu_state = &current_cpu_state_storage;

static int setup_timer(unsigned int milliseconds);
static int turn_on_timer(void);
static int turn_off_timer(void);

/* Avoid calling libc copy routines from the signal handler. */
static void copy_bytes(void *destination, const void *source, size_t size)
{
    volatile unsigned char *out = destination;
    const volatile unsigned char *in = source;
    for(size_t index = 0; index < size; ++index)
    {
        out[index] = in[index];
    }
}

static int save_signal_environment(cpu_state_t *state,
    const ucontext_t *signal_environment)
{
    copy_bytes(&state->environment, signal_environment, sizeof(ucontext_t));
    state->fpstate_size = 0;

#if defined(__x86_64__)
    if(signal_environment->uc_mcontext.__fpregs != NULL)
    {
        size_t fpstate_size = sizeof(*signal_environment->uc_mcontext.__fpregs);
        X86FPStateHeader_t header;
        copy_bytes(&header,
            (const unsigned char *)signal_environment->uc_mcontext.__fpregs +
                CPU_FPSTATE_HEADER_OFFSET,
            sizeof(header));
        if(header.magic == CPU_FPSTATE_MAGIC)
        {
            fpstate_size = header.extended_size;
        }

        if(fpstate_size < sizeof(*signal_environment->uc_mcontext.__fpregs) ||
           fpstate_size > CPU_FPSTATE_CAPACITY)
        {
            state->environment_valid = 0;
            return 0;
        }

        copy_bytes(state->fpstate,
            signal_environment->uc_mcontext.__fpregs, fpstate_size);
        state->fpstate_size = fpstate_size;
        state->environment.uc_mcontext.__fpregs = (fpregset_t)state->fpstate;
    }
#endif

    state->environment_valid = 1;
    return 1;
}

static int restore_signal_environment(ucontext_t *signal_environment,
    const cpu_state_t *state)
{
    if(!state->environment_valid)
    {
        return 0;
    }

    copy_bytes(signal_environment, &state->environment, sizeof(ucontext_t));
#if defined(__x86_64__)
    if(state->fpstate_size != 0)
    {
        if(state->fpstate_size > CPU_FPSTATE_CAPACITY)
        {
            return 0;
        }
        signal_environment->uc_mcontext.__fpregs = (fpregset_t)state->fpstate;
    }
#endif
    return 1;
}

static void timer_signal_handler(int signal_number, siginfo_t *signal_info,
    void *interrupted_context)
{
    (void)signal_number;
    (void)signal_info;

    if(interrupted_context == NULL || current_cpu_state == NULL ||
       interrupt_handler == NULL)
    {
        return;
    }

    ucontext_t *signal_environment = interrupted_context;
    if(!save_signal_environment(current_cpu_state, signal_environment))
    {
        return;
    }

    backend_interrupt_event_t event = {
        .abi_version = BACKEND_CONTRACT_ABI_VERSION,
        .struct_size = sizeof(event),
        .cpu_id = 0,
        .kind = BACKEND_EVENT_INTERRUPT,
        .flags = 0,
        .code = SIGALRM,
        .error_code = 0,
        .fault_address = 0,
        .interrupted_state = &current_cpu_context
    };
    backend_cpu_context_t *next_context = interrupt_handler(&event);
    if(next_context == NULL || next_context->storage == NULL ||
       next_context->storage_size < sizeof(cpu_state_t))
    {
        return;
    }

    cpu_state_t *next_state = next_context->storage;
    if(next_state != current_cpu_state &&
       !restore_signal_environment(signal_environment, next_state))
    {
        return;
    }

    current_cpu_context = *next_context;
    current_cpu_state = next_state;
}

static backend_status_t validate_context(const backend_cpu_context_t *context)
{
    if(context == NULL || context->storage == NULL ||
       context->storage_size < sizeof(cpu_state_t) ||
       (uintptr_t)context->storage % _Alignof(cpu_state_t) != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    return BACKEND_STATUS_OK;
}

backend_status_t backend_get_cpu_context_requirements(
    backend_cpu_context_requirements_t *requirements_out)
{
    if(requirements_out == NULL ||
       requirements_out->abi_version != BACKEND_CONTRACT_ABI_VERSION ||
       requirements_out->struct_size < sizeof(*requirements_out))
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }

    requirements_out->storage_size = sizeof(cpu_state_t);
    requirements_out->storage_alignment = _Alignof(cpu_state_t);
    return BACKEND_STATUS_OK;
}

backend_status_t backend_save_cpu_context(backend_cpu_context_t *context_out)
{
    backend_status_t status = validate_context(context_out);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    if(capture_cpu_state(context_out->storage) < 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    return BACKEND_STATUS_OK;
}

backend_status_t backend_restore_cpu_context(
    const backend_cpu_context_t *context)
{
    backend_status_t status = validate_context(context);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    (void)resume_cpu_state(context->storage);
    return BACKEND_STATUS_OK;
}

backend_status_t backend_set_interrupt_handler(
    backend_interrupt_handler_t handler)
{
    if(handler == NULL)
    {
        interrupt_handler = NULL;
        return turn_off_timer() == 0 ? BACKEND_STATUS_OK : -errno;
    }

    interrupt_handler = handler;
    if(!timer_is_configured && setup_timer(10) != 0)
    {
        interrupt_handler = NULL;
        return -errno;
    }

    if(turn_on_timer() != 0)
    {
        interrupt_handler = NULL;
        return -errno;
    }
    return BACKEND_STATUS_OK;
}

backend_status_t linux_raise_page_fault(backend_virtual_address_t address)
{
    if(interrupt_handler == NULL)
    {
        return BACKEND_STATUS_NOT_SUPPORTED;
    }
    if(current_cpu_state == NULL)
    {
        return BACKEND_STATUS_IO_ERROR;
    }
    int capture_status = capture_cpu_state(current_cpu_state);
    if(capture_status < 0)
    {
        return BACKEND_STATUS_IO_ERROR;
    }
    if(capture_status > 0)
    {
        /* Resuming this faulting context must continue after the handler. */
        return BACKEND_STATUS_OK;
    }

    backend_interrupt_event_t event = {
        .abi_version = BACKEND_CONTRACT_ABI_VERSION,
        .struct_size = sizeof(event),
        .cpu_id = 0,
        .kind = BACKEND_EVENT_EXCEPTION,
        .flags = BACKEND_EVENT_FLAG_HAS_FAULT_ADDRESS |
            BACKEND_EVENT_FLAG_PAGE_FAULT,
        .code = LINUX_X86_PAGE_FAULT_VECTOR,
        .error_code = 0,
        .fault_address = address,
        .interrupted_state = &current_cpu_context
    };

    backend_cpu_context_t *next_context = interrupt_handler(&event);
    if(next_context == NULL || next_context->storage == current_cpu_state)
    {
        return BACKEND_STATUS_OK;
    }

    backend_status_t status = validate_context(next_context);
    if(status != BACKEND_STATUS_OK)
    {
        return status;
    }

    current_cpu_context = *next_context;
    current_cpu_state = next_context->storage;
    return resume_cpu_state(current_cpu_state) < 0
        ? BACKEND_STATUS_INVALID_ARGUMENT
        : BACKEND_STATUS_OK;
}

backend_status_t backend_get_num_cpus(uint32_t *cpu_count_out)
{
    if(cpu_count_out == NULL)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    *cpu_count_out = 1;
    return BACKEND_STATUS_OK;
}

static int setup_timer(unsigned int milliseconds)
{
    if(milliseconds == 0)
    {
        return -EINVAL;
    }

    struct sigaction action = { 0 };
    action.sa_sigaction = timer_signal_handler;
    action.sa_flags = SA_SIGINFO;
    if(sigemptyset(&action.sa_mask) == -1 ||
       sigaction(SIGALRM, &action, NULL) == -1)
    {
        return -errno;
    }

    timer_settings.it_value.tv_sec = milliseconds / 1000;
    timer_settings.it_value.tv_usec = (milliseconds % 1000) * 1000;
    timer_settings.it_interval = timer_settings.it_value;
    timer_is_configured = 1;
    return 0;
}

static int turn_on_timer(void)
{
    if(!timer_is_configured || current_cpu_state == NULL ||
       interrupt_handler == NULL)
    {
        return -EINVAL;
    }

    if(setitimer(ITIMER_REAL, &timer_settings, NULL) == -1)
    {
        return -errno;
    }
    return 0;
}

static int turn_off_timer(void)
{
    const struct itimerval disabled_timer = { 0 };
    if(setitimer(ITIMER_REAL, &disabled_timer, NULL) == -1)
    {
        return -errno;
    }
    return 0;
}
