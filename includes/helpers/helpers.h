#ifndef STARFISH_HELPERS_H
#define STARFISH_HELPERS_H

#include "backend/hardware.h"
#include "backend/memory.h"

#include <stddef.h>

void test_helper(void);
void pretty_print_vm(void);
void pretty_print_free_physical_memory(void);
void pretty_print_page_table_usage(VirtualAddress_t virtual_address,
    unsigned int level);
void pretty_print_hardware(const HardwareDescriptor_t *hardware_table);

typedef struct array_stack {
    void *array;
    size_t element_size;
    size_t array_size;
    size_t count;
} array_stack_t;

/*
 * Initialize a stack over caller-owned array storage. array_size is the
 * number of elements the array can hold. storage must remain alive while the
 * stack is in use; on success, *out_stack points to storage.
 *
 * Returns 1 on success and 0 if an argument is invalid.
 */
int stack_init(array_stack_t **out_stack,
    void *array, size_t element_size, size_t array_size);

int stack_is_empty(const array_stack_t *stack);
int stack_is_full(const array_stack_t *stack);

/* Push/pop/peek copy one element. They return 1 on success, 0 on failure. */
int stack_push(array_stack_t *stack, const void *element);
int stack_pop(array_stack_t *stack, void *element_out);
int stack_peek(const array_stack_t *stack, void *element_out);

#endif
