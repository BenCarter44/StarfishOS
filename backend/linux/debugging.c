#include "backend/debugging.h"
#include "linux_debugging.h"

int printk(const char *format, ...)
{
    if(format == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    va_list args;
    va_start(args, format);

    va_list measure_args;
    va_copy(measure_args, args);
    int output_length = vsnprintf(NULL, 0, format, measure_args);
    va_end(measure_args);

    if(output_length < 0)
    {
        va_end(args);
        return output_length;
    }

    char *output = malloc((size_t)output_length + 1);
    if(output == NULL)
    {
        va_end(args);
        return -1;
    }

    int formatted_length = vsnprintf(output, (size_t)output_length + 1, format, args);
    va_end(args);

    if(formatted_length < 0)
    {
        free(output);
        return formatted_length;
    }

    size_t bytes_to_write = (size_t)formatted_length;
    int append_newline = bytes_to_write == 0 || output[bytes_to_write - 1] != '\n';

    if(fwrite(output, 1, bytes_to_write, stdout) != bytes_to_write)
    {
        free(output);
        return -1;
    }

    if(append_newline && fputc('\n', stdout) == EOF)
    {
        free(output);
        return -1;
    }

    free(output);
    return formatted_length + append_newline;
}
