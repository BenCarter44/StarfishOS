#ifndef STARFISH_CONTEXT_SWITCH
#define STARFISH_CONTEXT_SWITCH

struct cpu_state;
typedef struct cpu_state cpu_state_t;

typedef cpu_state_t *(*os_interrupt_handler_t)(cpu_state_t *interrupted_state);

/* Assembly context helpers: capture returns 0 initially and 1 after resume. */
int capture_cpu_state(void *state);
int resume_cpu_state(void* state);

/* Configure a periodic SIGALRM interval, then enable or disable it. */
int setup_timer(unsigned int milliseconds);
int turn_on_timer(void);
int turn_off_timer(void);

/* Set the active state before enabling the timer. On SIGALRM, the callback receives
 * its newly saved state and returns the next saved state, or NULL to continue it.
 */
extern os_interrupt_handler_t os_interrupt_handler;
extern cpu_state_t *current_cpu_state;

#endif
