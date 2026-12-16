#include "linux_switch.h"
#include "backend/context_switch.h"

#include "core/errno.h"

int resume_cpu_state(void* state)
{
    if(state == NULL)
    {
        return -EINVAL;
    }

    longjmp(((cpu_state_t*)state)->environment, 1);
}


/*
 * setjmp must run in the caller's frame. Use in a controlling expression,
 * for example: if(capture_cpu_state(&state) == 0) { ... } ... will be 1 on return
 * That frame must remain active until the saved state is no longer resumed.
 */
int capture_cpu_state(void* state)
{
    if(setjmp((((cpu_state_t*)state))->environment) == 0)
    {
        return 0;  
    };
    return 1;
}