# Usermode Driver Example

`usermode/src/program1.c` shows the current driver metadata and task entry conventions. Usermode objects compile freestanding and are archived into `usermode/build/libusermode.a`; local usermode headers are under `usermode/include/`.

## `program1`

The example is currently marked `DRIVER_HW`, has hardware ID `program1`, and uses the `POLL` trigger method. Its `DriverMM_t` boundaries are 0, 32 KiB, 64 KiB, 96 KiB, and 128 KiB, for a total requested size of 128 KiB. The loader relocates these boundaries when it creates the driver.

The driver has one task, identified by `/hello`. Its entry is `run_program1()`, which calls the `call_system()` placeholder and prints a greeting with `printk()`. The driver-level entry pointer is `driver_main()`; the current example prints its own message and returns zero.

## Startup

The core startup registers `program1` with `create_driver()`, calls `run_driver()` for its `driver_main`, and then passes the driver to `intake_event()` to invoke its first task. This is a direct prototype flow; task selection, argument passing, syscall dispatch, and execution from relocated code are not implemented yet.
