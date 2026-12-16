#ifndef STARFISH_LINUX_CONTEXT_SWITCH_H
#define STARFISH_LINUX_CONTEXT_SWITCH_H

#include <setjmp.h>
#include <stddef.h>

typedef struct cpu_state {
    jmp_buf environment;
} cpu_state_t;



#endif
