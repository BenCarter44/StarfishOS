#ifndef STARFISH_CORE_START
#define STARFISH_CORE_START

#include "backend/hardware.h"
#include <stddef.h>

int entrypoint(const HardwareDescriptor_t *hardware_table);

#endif
