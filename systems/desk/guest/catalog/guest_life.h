#ifndef SYSTEMS_DESK_GUEST_CATALOG_GUEST_LIFE_H
#define SYSTEMS_DESK_GUEST_CATALOG_GUEST_LIFE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GUEST_LIFE_SCOPE = 1,
    GUEST_INPUT_DONE = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 32,
    GUEST_DRIVER_SCREEN_WANTED = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 33,
    GUEST_MONITOR_UP = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 34,
    GUEST_MONITOR_DOWN = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 35,
    GUEST_VM_EVENT = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 36,
    GUEST_CLOCK_TICK = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 37,
    GUEST_CLOCK_WAKE = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 38,
    GUEST_INPUT_END_WANTED = GUEST_LIFE_SCOPE * EV_SCOPE_KINDS + 55
};

enum {
    GUEST_VM_STOP = 1,
    GUEST_VM_SHUTDOWN = 2,
    GUEST_VM_RESET = 3,
    GUEST_VM_MAX = 3,
    GUEST_INPUT_DONE_BYTES = 8,
    GUEST_MONITOR_UP_BYTES = 8,
    GUEST_MONITOR_DOWN_BYTES = 16,
    GUEST_VM_EVENT_BYTES = 16,
    GUEST_INPUT_END_WANTED_BYTES = 8
};

typedef struct guest_input_done {
    uint64_t request_id;
} guest_input_done;

typedef struct guest_monitor_up {
    uint64_t session_num;
} guest_monitor_up;

typedef struct guest_monitor_down {
    uint64_t session_num;
    uint8_t reason;
    uint8_t reserved[7];
} guest_monitor_down;

typedef struct guest_vm_event {
    uint64_t session_num;
    uint8_t kind;
    uint8_t reserved[7];
} guest_vm_event;

typedef struct guest_input_end_wanted {
    uint8_t reserved[8];
} guest_input_end_wanted;

extern const ev_entry guest_input_done_entry;
extern const ev_entry guest_driver_screen_wanted_entry;
extern const ev_entry guest_monitor_up_entry;
extern const ev_entry guest_monitor_down_entry;
extern const ev_entry guest_vm_event_entry;
extern const ev_entry guest_input_end_wanted_entry;

#endif
