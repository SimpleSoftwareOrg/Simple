#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_BRIDGE_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_BRIDGE_SCOPE = 2,
    WORK_GUEST_CLICK_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 31,
    WORK_GUEST_TYPE_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 32,
    WORK_GUEST_KEY_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 33,
    WORK_GUEST_SCREEN_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 34,
    WORK_GUEST_INPUT_REFUSED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 35,
    WORK_GUEST_SCREEN_FRAME = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 36,
    WORK_GUEST_SCREEN_REFUSED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 37,
    WORK_GUEST_CONSOLE_LOCKED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 38,
    WORK_GUEST_MOVE_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 59,
    WORK_GUEST_INPUT_DONE = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 60,
    WORK_GUEST_MONITOR_DOWN = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 61,
    WORK_GUEST_VM_EVENT = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 62
};

enum {
    WORK_BRIDGE_TEXT_MAX = 2048,
    WORK_BRIDGE_INPUT_REFUSE_MAX = 12,
    WORK_BRIDGE_SCREEN_REFUSE_MAX = 9,
    WORK_BRIDGE_SCREEN_MAX_BYTES = 16777216,
    WORK_BRIDGE_FRAME_DIM_MAX = 16384,
    WORK_BRIDGE_SCREEN_FLAG_MAX = 1,
    WORK_GUEST_CLICK_WANTED_BYTES = 16,
    WORK_GUEST_MOVE_WANTED_BYTES = 16,
    WORK_GUEST_TYPE_WANTED_BYTES = 8,
    WORK_GUEST_KEY_WANTED_BYTES = 8,
    WORK_GUEST_SCREEN_WANTED_BYTES = 8,
    WORK_GUEST_INPUT_REFUSED_BYTES = 8,
    WORK_GUEST_SCREEN_FRAME_BYTES = 64,
    WORK_GUEST_SCREEN_REFUSED_BYTES = 8,
    WORK_GUEST_CONSOLE_LOCKED_BYTES = 8,
    WORK_GUEST_INPUT_DONE_BYTES = 8,
    WORK_GUEST_MONITOR_DOWN_BYTES = 16,
    WORK_GUEST_VM_EVENT_BYTES = 16
};

typedef struct work_guest_click_wanted {
    uint32_t pos_x;
    uint32_t pos_y;
    uint16_t site_id;
    uint8_t button;
    uint8_t flags;
    uint8_t reserved[4];
} work_guest_click_wanted;

typedef struct work_guest_move_wanted {
    uint32_t pos_x;
    uint32_t pos_y;
    uint16_t site_id;
    uint8_t reserved[6];
} work_guest_move_wanted;

typedef struct work_guest_type_wanted {
    uint16_t text_bytes;
    uint8_t reserved[6];
} work_guest_type_wanted;

typedef struct work_guest_key_wanted {
    uint16_t key_code;
    uint16_t site_id;
    uint8_t modifiers;
    uint8_t flags;
    uint8_t reserved[2];
} work_guest_key_wanted;

typedef struct work_guest_screen_wanted {
    uint32_t step_num;
    uint8_t short_lived;
    uint8_t reserved[3];
} work_guest_screen_wanted;

typedef struct work_guest_input_refused {
    uint16_t reason;
    uint16_t detail;
    uint8_t reserved[4];
} work_guest_input_refused;

typedef struct work_guest_screen_frame {
    uint64_t frame_seq;
    uint32_t step_num;
    uint32_t byte_len;
    uint32_t width;
    uint32_t height;
    uint8_t hash[EV_BLOB_HASH_BYTES];
    uint8_t short_lived;
    uint8_t reserved[7];
} work_guest_screen_frame;

typedef struct work_guest_screen_refused {
    uint16_t reason;
    uint16_t detail;
    uint8_t reserved[4];
} work_guest_screen_refused;

typedef struct work_guest_console_locked {
    uint8_t reserved[8];
} work_guest_console_locked;

typedef struct work_guest_input_done {
    uint64_t request_id;
} work_guest_input_done;

typedef struct work_guest_monitor_down {
    uint64_t session_num;
    uint8_t reason;
    uint8_t reserved[7];
} work_guest_monitor_down;

typedef struct work_guest_vm_event {
    uint64_t session_num;
    uint8_t kind;
    uint8_t reserved[7];
} work_guest_vm_event;

extern const ev_entry work_guest_click_wanted_entry;
extern const ev_entry work_guest_type_wanted_entry;
extern const ev_entry work_guest_key_wanted_entry;
extern const ev_entry work_guest_screen_wanted_entry;
extern const ev_entry work_guest_input_refused_entry;
extern const ev_entry work_guest_screen_frame_entry;
extern const ev_entry work_guest_screen_refused_entry;
extern const ev_entry work_guest_console_locked_entry;
extern const ev_entry work_guest_move_wanted_entry;
extern const ev_entry work_guest_input_done_entry;
extern const ev_entry work_guest_monitor_down_entry;
extern const ev_entry work_guest_vm_event_entry;

#endif
