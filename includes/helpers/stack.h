#ifndef STARFISH_HELPERS_STACK_H
#define STARFISH_HELPERS_STACK_H

#include <stddef.h>

typedef struct array_stack {
    void *array;
    size_t element_size;
    size_t array_size;
    size_t count;
} array_stack_t;

/* Initialize a stack over caller-owned array storage and stack descriptor. */
int stack_init(array_stack_t **out_stack,
    void *array, size_t element_size, size_t array_size);

/* Invalid stacks are treated as empty; invalid stacks are never full. */
int stack_is_empty(const array_stack_t *stack);
int stack_is_full(const array_stack_t *stack);

/* Push, pop, and peek copy one element; return 1 on success and 0 on failure. */
int stack_push(array_stack_t *stack, const void *element);
int stack_pop(array_stack_t *stack, void *element_out);
int stack_peek(const array_stack_t *stack, void *element_out);

#endif
