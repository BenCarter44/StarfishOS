#include "linux_switch.h"
#include "backend/context_switch.h"

#include "core/errno.h"

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <sys/time.h>

#define CPU_FPSTATE_MAGIC UINT32_C(0x46505853)
#define CPU_FPSTATE_HEADER_OFFSET 464u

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

os_interrupt_handler_t os_interrupt_handler = NULL;
cpu_state_t *current_cpu_state = NULL;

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
       os_interrupt_handler == NULL)
    {
        return;
    }

    ucontext_t *signal_environment = interrupted_context;
    if(!save_signal_environment(current_cpu_state, signal_environment))
    {
        return;
    }

    cpu_state_t *next_state = os_interrupt_handler(current_cpu_state);
    if(next_state == NULL || next_state == current_cpu_state ||
       !restore_signal_environment(signal_environment, next_state))
    {
        return;
    }

    current_cpu_state = next_state;
}

int setup_timer(unsigned int milliseconds)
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

int turn_on_timer(void)
{
    if(!timer_is_configured || current_cpu_state == NULL ||
       os_interrupt_handler == NULL)
    {
        return -EINVAL;
    }

    if(setitimer(ITIMER_REAL, &timer_settings, NULL) == -1)
    {
        return -errno;
    }
    return 0;
}

int turn_off_timer(void)
{
    const struct itimerval disabled_timer = { 0 };
    if(setitimer(ITIMER_REAL, &disabled_timer, NULL) == -1)
    {
        return -errno;
    }
    return 0;
}
