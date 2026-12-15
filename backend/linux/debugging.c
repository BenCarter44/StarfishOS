#include "backend/debugging.h"
#include "linux_debugging.h"

int printk(const char *format, ...) {
    va_list args;
    va_start(args, format);
    int result = vprintf(format, args);
    va_end(args);
    return result;
}
