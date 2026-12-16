#include "helpers/helpers.h"

#include <stdint.h>

static int stack_is_valid(const array_stack_t *stack)
{
    return stack != NULL
        && stack->array != NULL
        && stack->element_size != 0
        && stack->array_size != 0
        && stack->count <= stack->array_size
        && stack->array_size <= SIZE_MAX / stack->element_size;
}

static void copy_element(void *destination, const void *source,
    size_t element_size)
{
    unsigned char *destination_bytes = destination;
    const unsigned char *source_bytes = source;

    for(size_t i = 0; i < element_size; ++i)
    {
        destination_bytes[i] = source_bytes[i];
    }
}

int stack_init(array_stack_t **out_stack, void *array, size_t element_size, size_t array_size)
{
    if(out_stack == NULL)
    {
        return 0;
    }

    if( array == NULL || element_size == 0 || array_size == 0 || array_size > SIZE_MAX / element_size)
    {
        return 0;
    }

    (*out_stack)->array = array;
    (*out_stack)->element_size = element_size;
    (*out_stack)->array_size = array_size;
    (*out_stack)->count = 0;
    return 1;
}

int stack_is_empty(const array_stack_t *stack)
{
    return !stack_is_valid(stack) || stack->count == 0;
}

int stack_is_full(const array_stack_t *stack)
{
    return stack_is_valid(stack) && stack->count == stack->array_size;
}

int stack_push(array_stack_t *stack, const void *element)
{
    if(!stack_is_valid(stack) || element == NULL
        || stack->count == stack->array_size)
    {
        return 0;
    }

    unsigned char *array_bytes = stack->array;
    size_t offset = stack->count * stack->element_size;
    copy_element(array_bytes + offset, element, stack->element_size);
    ++stack->count;
    return 1;
}

int stack_pop(array_stack_t *stack, void *element_out)
{
    if(!stack_is_valid(stack) || element_out == NULL || stack->count == 0)
    {
        return 0;
    }

    --stack->count;
    const unsigned char *array_bytes = stack->array;
    size_t offset = stack->count * stack->element_size;
    copy_element(element_out, array_bytes + offset, stack->element_size);
    return 1;
}

int stack_peek(const array_stack_t *stack, void *element_out)
{
    if(!stack_is_valid(stack) || element_out == NULL || stack->count == 0)
    {
        return 0;
    }

    const unsigned char *array_bytes = stack->array;
    size_t offset = (stack->count - 1) * stack->element_size;
    copy_element(element_out, array_bytes + offset, stack->element_size);
    return 1;
}
