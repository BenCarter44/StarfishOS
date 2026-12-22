#ifndef STARFISH_BACKEND_VM_EMULATOR_H
#define STARFISH_BACKEND_VM_EMULATOR_H

#include "backend/contract.h"

/*
 * Walk the backend's page tables for this virtual address. If it is unmapped,
 * raise a page-fault exception through the registered interrupt handler and
 * retry the lookup. Returns BACKEND_STATUS_NOT_FOUND if it remains unmapped.
 */
backend_status_t emulate_virtual_page_access(
    backend_virtual_address_t virtual_address);

#endif
