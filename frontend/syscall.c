#include "frontend/syscall.h"

#include "core/errno.h"

void test_syscall(void)
{
}

int syscall_create_driver(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_setup(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_define_task(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_remove_task(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_poll(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_call(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_exit(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

int syscall_create_envelope(const SystemCallArgument_t *arguments)
{
    (void)arguments;
    return -ENOSYS;
}

/* The array index is the syscall number; entries follow the syscall list order. */
const SystemCallInfo_t system_calls[] = {
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_POINTER },
        .entrypoint = syscall_create_driver,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_INT },
        .entrypoint = syscall_setup,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_POINTER },
        .entrypoint = syscall_define_task,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_POINTER },
        .entrypoint = syscall_remove_task,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_POINTER },
        .entrypoint = syscall_poll,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 2,
        .argument_types = {
            SYSTEM_CALL_ARGUMENT_POINTER,
            SYSTEM_CALL_ARGUMENT_POINTER
        },
        .entrypoint = syscall_call,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_INT },
        .entrypoint = syscall_exit,
        .return_type = SYSTEM_CALL_RETURN_INT
    },
    {
        .argument_count = 1,
        .argument_types = { SYSTEM_CALL_ARGUMENT_INT },
        .entrypoint = syscall_create_envelope,
        .return_type = SYSTEM_CALL_RETURN_INT
    }
};

const size_t system_call_count = sizeof(system_calls) / sizeof(system_calls[0]);
