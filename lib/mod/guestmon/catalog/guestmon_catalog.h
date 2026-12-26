#ifndef LIB_MOD_GUESTMON_CATALOG_GUESTMON_CATALOG_H
#define LIB_MOD_GUESTMON_CATALOG_GUESTMON_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GUESTMON_MOVE_BYTES = 16,
    GUESTMON_BUTTON_BYTES = 16,
    GUESTMON_KEY_BYTES = 16,
    GUESTMON_SCREENDUMP_BYTES = 8,
    GUESTMON_DONE_BYTES = 16,
    GUESTMON_SHOT_DONE_BYTES = 56,
    GUESTMON_FAILED_BYTES = 24,
    GUESTMON_UP_BYTES = 8,
    GUESTMON_DOWN_BYTES = 16,
    GUESTMON_VM_EVENT_BYTES = 16,
    GUESTMON_RELEASE_BYTES = 16
};

enum {
    GUESTMON_AXIS_MAX = 32767,
    GUESTMON_KEY_CODE_MAX = 65,
    GUESTMON_PRESSED_MAX = 1,
    GUESTMON_SHOT_HASH_BYTES = 32,
    GUESTMON_SHOT_MAX_BYTES = 1048576
};

enum {
    GUESTMON_BTN_LEFT = 1,
    GUESTMON_BTN_MIDDLE = 2,
    GUESTMON_BTN_RIGHT = 3
};

enum {
    GUESTMON_FAIL_DOWN = 1,
    GUESTMON_FAIL_BUSY = 2,
    GUESTMON_FAIL_TIMEOUT = 3,
    GUESTMON_FAIL_BAD_REQUEST = 4,
    GUESTMON_FAIL_MONITOR_ERR = 5,
    GUESTMON_FAIL_CLOSED = 6,
    GUESTMON_FAIL_NET = 7,
    GUESTMON_FAIL_TOO_LARGE = 8,
    GUESTMON_FAIL_NO_FILE = 9,
    GUESTMON_FAIL_BLOB = 10,
    GUESTMON_FAIL_NOT_PICTURE = 11
};

enum {
    GUESTMON_DOWN_CONNECT = 1,
    GUESTMON_DOWN_CLOSED = 2,
    GUESTMON_DOWN_NET = 3,
    GUESTMON_DOWN_TOO_LONG = 4,
    GUESTMON_DOWN_BAD_MSG = 5,
    GUESTMON_DOWN_BAD_GREETING = 6,
    GUESTMON_DOWN_HANDSHAKE_ERR = 7,
    GUESTMON_DOWN_TIMEOUT = 8
};

enum {
    GUESTMON_VM_STOP = 1,
    GUESTMON_VM_SHUTDOWN = 2,
    GUESTMON_VM_RESET = 3
};

typedef struct guestmon_pointer_move {
    uint64_t request_num;
    uint16_t pos_x;
    uint16_t pos_y;
    uint8_t reserved[4];
} guestmon_pointer_move;

typedef struct guestmon_button {
    uint64_t request_num;
    uint8_t button;
    uint8_t pressed;
    uint8_t reserved[6];
} guestmon_button;

typedef struct guestmon_key {
    uint64_t request_num;
    uint16_t key_code;
    uint8_t pressed;
    uint8_t reserved[5];
} guestmon_key;

typedef struct guestmon_release {
    uint64_t request_num;
    uint8_t keep_space;
    uint8_t reserved[7];
} guestmon_release;
_Static_assert(sizeof(guestmon_release) == GUESTMON_RELEASE_BYTES, "release is 16 bytes");

typedef struct guestmon_screendump {
    uint64_t request_num;
} guestmon_screendump;

typedef struct guestmon_done {
    uint64_t request_num;
    uint64_t cmd_id;
} guestmon_done;

typedef struct guestmon_shot_done {
    uint64_t request_num;
    uint64_t cmd_id;
    uint32_t byte_len;
    uint8_t reserved[4];
    uint8_t hash[GUESTMON_SHOT_HASH_BYTES];
} guestmon_shot_done;

typedef struct guestmon_failed {
    uint64_t request_num;
    uint64_t cmd_id;
    uint8_t reason;
    uint8_t reserved[7];
} guestmon_failed;

typedef struct guestmon_up {
    uint64_t session_num;
} guestmon_up;

typedef struct guestmon_down {
    uint64_t session_num;
    uint8_t reason;
    uint8_t reserved[7];
} guestmon_down;

typedef struct guestmon_vm_event {
    uint64_t session_num;
    uint8_t kind;
    uint8_t reserved[7];
} guestmon_vm_event;

_Static_assert(sizeof(guestmon_pointer_move) == GUESTMON_MOVE_BYTES, "move is 16 bytes");
_Static_assert(offsetof(guestmon_pointer_move, pos_x) == 8, "move.pos_x at 8");
_Static_assert(offsetof(guestmon_pointer_move, pos_y) == 10, "move.pos_y at 10");
_Static_assert(offsetof(guestmon_pointer_move, reserved) == 12, "move.reserved at 12");
_Static_assert(sizeof(guestmon_button) == GUESTMON_BUTTON_BYTES, "button is 16 bytes");
_Static_assert(offsetof(guestmon_button, button) == 8, "button.button at 8");
_Static_assert(offsetof(guestmon_button, pressed) == 9, "button.pressed at 9");
_Static_assert(offsetof(guestmon_button, reserved) == 10, "button.reserved at 10");
_Static_assert(sizeof(guestmon_key) == GUESTMON_KEY_BYTES, "key is 16 bytes");
_Static_assert(offsetof(guestmon_key, key_code) == 8, "key.key_code at 8");
_Static_assert(offsetof(guestmon_key, pressed) == 10, "key.pressed at 10");
_Static_assert(offsetof(guestmon_key, reserved) == 11, "key.reserved at 11");
_Static_assert(sizeof(guestmon_screendump) == GUESTMON_SCREENDUMP_BYTES, "screendump is 8 bytes");
_Static_assert(sizeof(guestmon_done) == GUESTMON_DONE_BYTES, "done is 16 bytes");
_Static_assert(offsetof(guestmon_done, cmd_id) == 8, "done.cmd_id at 8");
_Static_assert(sizeof(guestmon_shot_done) == GUESTMON_SHOT_DONE_BYTES, "shot_done is 56 bytes");
_Static_assert(offsetof(guestmon_shot_done, cmd_id) == 8, "shot_done.cmd_id at 8");
_Static_assert(offsetof(guestmon_shot_done, byte_len) == 16, "shot_done.byte_len at 16");
_Static_assert(offsetof(guestmon_shot_done, reserved) == 20, "shot_done.reserved at 20");
_Static_assert(offsetof(guestmon_shot_done, hash) == 24, "shot_done.hash at 24");
_Static_assert(sizeof(guestmon_failed) == GUESTMON_FAILED_BYTES, "failed is 24 bytes");
_Static_assert(offsetof(guestmon_failed, cmd_id) == 8, "failed.cmd_id at 8");
_Static_assert(offsetof(guestmon_failed, reason) == 16, "failed.reason at 16");
_Static_assert(offsetof(guestmon_failed, reserved) == 17, "failed.reserved at 17");
_Static_assert(sizeof(guestmon_up) == GUESTMON_UP_BYTES, "up is 8 bytes");
_Static_assert(sizeof(guestmon_down) == GUESTMON_DOWN_BYTES, "down is 16 bytes");
_Static_assert(offsetof(guestmon_down, reason) == 8, "down.reason at 8");
_Static_assert(offsetof(guestmon_down, reserved) == 9, "down.reserved at 9");
_Static_assert(sizeof(guestmon_vm_event) == GUESTMON_VM_EVENT_BYTES, "vm_event is 16 bytes");
_Static_assert(offsetof(guestmon_vm_event, kind) == 8, "vm_event.kind at 8");
_Static_assert(offsetof(guestmon_vm_event, reserved) == 9, "vm_event.reserved at 9");

extern const ev_entry guestmon_pointer_move_entry;
extern const ev_entry guestmon_button_entry;
extern const ev_entry guestmon_key_entry;
extern const ev_entry guestmon_release_entry;
extern const ev_entry guestmon_screendump_entry;
extern const ev_entry guestmon_done_entry;
extern const ev_entry guestmon_shot_done_entry;
extern const ev_entry guestmon_failed_entry;
extern const ev_entry guestmon_up_entry;
extern const ev_entry guestmon_down_entry;
extern const ev_entry guestmon_vm_event_entry;
extern const ev_catalog guestmon_library;

#endif
