#ifndef STARFISH_LOADER_H
#define STARFISH_LOADER_H

#include <stdint.h>

#define MAX_TASKS_PER_DRIVER 64

typedef enum DriverType {
    DRIVER_APP,
    DRIVER_HW
} DriverType_t;

typedef enum TriggerMethod {
    POLL,
    ASYNC,
    SEQ
} TriggerMethod_t;


// driver memory model

typedef struct DriverMM {
    uint64_t text;
    uint64_t init_data;
    uint64_t global_data;
    uint64_t heap;
    uint64_t stack;
    // rest is shared 
} DriverMM_t;

typedef struct DriverAppID {
    char name[32];
} DriverAppID_t;

typedef struct DriverHWID {
    char name[32];
} DriverHWID_t;

typedef struct TaskID {
    char name[32];
} TaskID_t;

typedef struct DeviceTaskPermissions {
    uint8_t noop;
} DeviceTaskPermissions_t;

typedef struct DriverTasks {
    TaskID_t id;
    DeviceTaskPermissions_t perm; 
    void (*entry)(void);
} DriverTasks_t;

typedef struct DriverInfo {
    DriverType_t type;
    union {
        DriverAppID_t app;
        DriverHWID_t hardware;
    } id;
    DriverMM_t memory_locations;
    TriggerMethod_t trigger_method;
    DriverTasks_t tasks[MAX_TASKS_PER_DRIVER];
    int (*driver_main)(void);

    // put at 128 .... 
} DriverInfo_t;

// int create_driver(DriverInfo_t *driver);


/*

A Device:

Type: APP / HW
Memory Locations

Task Endpoints:
- ID | Permissions (who can dial it?) | Function Ptr (for now)


*/


#endif
