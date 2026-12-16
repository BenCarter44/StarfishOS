#ifndef STARFISH_CONTEXT_SWITCH
#define STARFISH_CONTEXT_SWITCH

/* Resume a live state captured by capture_cpu_state(); valid calls do not return. */
int resume_cpu_state(void* state);

int capture_cpu_state(void* state);

#endif
