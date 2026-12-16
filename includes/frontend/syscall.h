#ifndef STARFISH_FRONTEND_SYSCALL_H
#define STARFISH_FRONTEND_SYSCALL_H

#include <stddef.h>

#define SYSTEM_CALL_MAX_ARGUMENTS 2

typedef enum SystemCallArgumentType {
    SYSTEM_CALL_ARGUMENT_INT,
    SYSTEM_CALL_ARGUMENT_POINTER
} SystemCallArgumentType_t;

typedef union SystemCallArgument {
    int integer;
    void *pointer;
} SystemCallArgument_t;

typedef enum SystemCallReturnType {
    SYSTEM_CALL_RETURN_INT
} SystemCallReturnType_t;

typedef int (*SystemCallEntryPoint_t)(const SystemCallArgument_t *arguments);

typedef struct SystemCallInfo {
    size_t argument_count;
    SystemCallArgumentType_t argument_types[SYSTEM_CALL_MAX_ARGUMENTS];
    SystemCallEntryPoint_t entrypoint;
    SystemCallReturnType_t return_type;
} SystemCallInfo_t;

void test_syscall(void);
int syscall_create_driver(const SystemCallArgument_t *arguments);
int syscall_setup(const SystemCallArgument_t *arguments);
int syscall_define_task(const SystemCallArgument_t *arguments);
int syscall_remove_task(const SystemCallArgument_t *arguments);
int syscall_poll(const SystemCallArgument_t *arguments);
int syscall_call(const SystemCallArgument_t *arguments);
int syscall_exit(const SystemCallArgument_t *arguments);
int syscall_create_envelope(const SystemCallArgument_t *arguments);

extern const SystemCallInfo_t system_calls[];
extern const size_t system_call_count;

#endif
