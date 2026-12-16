
#include "starlib.h"
#include "backend/debugging.h"
#include "backend/memory.h"
#include "core/loader.h"

void run_program1(void);
int driver_main(void);

DriverInfo_t program1 = {
    .type = DRIVER_HW,
    .id.hardware = {
        .name = "program1"
    },
    .memory_locations = {
        .text = 0,
        .init_data = 32 * KB,
        .global_data = 64 * KB,
        .heap = 96 * KB,
        .stack = 128 * KB
    },
    .trigger_method = POLL,
    .tasks = {
        [0] = {
            .id = { .name = "/hello" },
            .perm = { .noop = 0 },
            .entry = run_program1
        }
    },
    .driver_main = driver_main
};

// should run on /hello
void run_program1(void)
{
    call_system();
    printk("Hello from program 1!\n");
}

int driver_main(void)
{
    printk("Hello from program 1 MAIN!\n");
    return 0;
}
