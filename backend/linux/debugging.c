#include "backend/contract.h"
#include "linux_debugging.h"

int printk(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int result = vprintf(format, args);
    va_end(args);
    return result;
}

backend_status_t backend_debug_write(const char *bytes, size_t length)
{
    if(bytes == NULL && length != 0)
    {
        return BACKEND_STATUS_INVALID_ARGUMENT;
    }
    if(length != 0 && fwrite(bytes, 1, length, stdout) != length)
    {
        return -EIO;
    }
    return BACKEND_STATUS_OK;
}
