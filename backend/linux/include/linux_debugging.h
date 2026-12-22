#ifndef STARFISH_BACKING_LINUX_DEBUGGING_H
#define STARFISH_BACKING_LINUX_DEBUGGING_H

#include <stdarg.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>

int printk(const char *format, ...);

#endif
