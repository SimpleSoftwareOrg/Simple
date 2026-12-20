#ifndef SYSTEMS_DESK_GUEST_CATALOG_GUEST_CATALOG_H
#define SYSTEMS_DESK_GUEST_CATALOG_GUEST_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GUEST_SCOPE = 1,
    GUEST_INPUT_CLICK_WANTED = GUEST_SCOPE * EV_SCOPE_KINDS + 0,
    GUEST_INPUT_TYPE_WANTED = GUEST_SCOPE * EV_SCOPE_KINDS + 1,
    GUEST_INPUT_KEY_WANTED = GUEST_SCOPE * EV_SCOPE_KINDS + 2,
    GUEST_INPUT_POINTER_MOVE = GUEST_SCOPE * EV_SCOPE_KINDS + 3,
    GUEST_INPUT_BUTTON = GUEST_SCOPE * EV_SCOPE_KINDS + 4,
    GUEST_INPUT_KEY = GUEST_SCOPE * EV_SCOPE_KINDS + 5,
    GUEST_INPUT_SENT = GUEST_SCOPE * EV_SCOPE_KINDS + 6,
    GUEST_INPUT_FAILED = GUEST_SCOPE * EV_SCOPE_KINDS + 7,
    GUEST_INPUT_REFUSED = GUEST_SCOPE * EV_SCOPE_KINDS + 8,
    GUEST_INPUT_CAPS_SET = GUEST_SCOPE * EV_SCOPE_KINDS + 9,
    GUEST_INPUT_SEED_SET = GUEST_SCOPE * EV_SCOPE_KINDS + 10,
    GUEST_INPUT_FRAME_SET = GUEST_SCOPE * EV_SCOPE_KINDS + 11,
    GUEST_INPUT_RUN_STARTED = GUEST_SCOPE * EV_SCOPE_KINDS + 12
};

enum {
    GUEST_ENTRIES = 13,
    GUEST_TEXT_MAX = 2048,
    GUEST_BTN_LEFT = 1,
    GUEST_BTN_MIDDLE = 2,
    GUEST_BTN_RIGHT = 3,
    GUEST_INPUT_FLAG_SUBMIT = 1,
    GUEST_MOD_SHIFT = 1,
    GUEST_MOD_CTRL = 2,
    GUEST_MOD_ALT = 4,
    GUEST_MOD_SUPER = 8,
    GUEST_MOD_MASK = 15,
    GUEST_FRAME_DIM_MAX = 16384,
    GUEST_KEY_PRESSED_MAX = 1
};

enum {
    GUEST_CLICK_WANTED_BYTES = 16,
    GUEST_TYPE_WANTED_BYTES = 8,
    GUEST_KEY_WANTED_BYTES = 8,
    GUEST_POINTER_MOVE_BYTES = 24,
    GUEST_BUTTON_BYTES = 16,
    GUEST_KEY_BYTES = 16,
    GUEST_SENT_BYTES = 8,
    GUEST_FAILED_BYTES = 16,
    GUEST_REFUSED_BYTES = 8,
    GUEST_CAPS_SET_BYTES = 16,
    GUEST_SEED_SET_BYTES = 8,
    GUEST_FRAME_SET_BYTES = 16,
    GUEST_RUN_STARTED_BYTES = 16
};

enum {
    GUEST_REFUSE_BUSY = 1,
    GUEST_REFUSE_CHORD = 2,
    GUEST_REFUSE_BAD_KEY = 3,
    GUEST_REFUSE_BAD_BUTTON = 4,
    GUEST_REFUSE_BAD_TEXT = 5,
    GUEST_REFUSE_NO_FRAME = 6,
    GUEST_REFUSE_BOUNDS = 7,
    GUEST_REFUSE_DRIVER = 8,
    GUEST_REFUSE_CAP_ACTIONS = 9,
    GUEST_REFUSE_CAP_RUNS = 10,
    GUEST_REFUSE_CAP_SUBMITS = 11,
    GUEST_REFUSE_CAP_SITES = 12,
    GUEST_REFUSE_MAX = 12
};

enum {
    GUEST_KEY_NONE = 0,
    GUEST_KEY_A = 1,
    GUEST_KEY_B = 2,
    GUEST_KEY_C = 3,
    GUEST_KEY_D = 4,
    GUEST_KEY_E = 5,
    GUEST_KEY_F = 6,
    GUEST_KEY_G = 7,
    GUEST_KEY_H = 8,
    GUEST_KEY_I = 9,
    GUEST_KEY_J = 10,
    GUEST_KEY_K = 11,
    GUEST_KEY_L = 12,
    GUEST_KEY_M = 13,
    GUEST_KEY_N = 14,
    GUEST_KEY_O = 15,
    GUEST_KEY_P = 16,
    GUEST_KEY_Q = 17,
    GUEST_KEY_R = 18,
    GUEST_KEY_S = 19,
    GUEST_KEY_T = 20,
    GUEST_KEY_U = 21,
    GUEST_KEY_V = 22,
    GUEST_KEY_W = 23,
    GUEST_KEY_X = 24,
    GUEST_KEY_Y = 25,
    GUEST_KEY_Z = 26,
    GUEST_KEY_0 = 27,
    GUEST_KEY_1 = 28,
    GUEST_KEY_2 = 29,
    GUEST_KEY_3 = 30,
    GUEST_KEY_4 = 31,
    GUEST_KEY_5 = 32,
    GUEST_KEY_6 = 33,
    GUEST_KEY_7 = 34,
    GUEST_KEY_8 = 35,
    GUEST_KEY_9 = 36,
    GUEST_KEY_MINUS = 37,
    GUEST_KEY_EQUAL = 38,
    GUEST_KEY_LBRACKET = 39,
    GUEST_KEY_RBRACKET = 40,
    GUEST_KEY_BACKSLASH = 41,
    GUEST_KEY_SEMICOLON = 42,
    GUEST_KEY_APOSTROPHE = 43,
    GUEST_KEY_GRAVE = 44,
    GUEST_KEY_COMMA = 45,
    GUEST_KEY_PERIOD = 46,
    GUEST_KEY_SLASH = 47,
    GUEST_KEY_SPACE = 48,
    GUEST_KEY_ENTER = 49,
    GUEST_KEY_TAB = 50,
    GUEST_KEY_BACKSPACE = 51,
    GUEST_KEY_ESCAPE = 52,
    GUEST_KEY_DELETE = 53,
    GUEST_KEY_ARROW_UP = 54,
    GUEST_KEY_ARROW_DOWN = 55,
    GUEST_KEY_ARROW_LEFT = 56,
    GUEST_KEY_ARROW_RIGHT = 57,
    GUEST_KEY_F1 = 58,
    GUEST_KEY_F2 = 59,
    GUEST_KEY_F3 = 60,
    GUEST_KEY_F4 = 61,
    GUEST_KEY_F5 = 62,
    GUEST_KEY_F6 = 63,
    GUEST_KEY_F7 = 64,
    GUEST_KEY_F8 = 65,
    GUEST_KEY_F9 = 66,
    GUEST_KEY_F10 = 67,
    GUEST_KEY_F11 = 68,
    GUEST_KEY_F12 = 69,
    GUEST_KEY_SHIFT = 70,
    GUEST_KEY_CTRL = 71,
    GUEST_KEY_ALT = 72,
    GUEST_KEY_SUPER = 73,
    GUEST_KEY_MAX = 73
};

typedef struct guest_input_click_wanted {
    uint32_t pos_x;
    uint32_t pos_y;
    uint16_t site_id;
    uint8_t button;
    uint8_t flags;
    uint8_t reserved[4];
} guest_input_click_wanted;

typedef struct guest_input_type_wanted {
    uint16_t text_bytes;
    uint8_t reserved[6];
} guest_input_type_wanted;

typedef struct guest_input_key_wanted {
    uint16_t key_code;
    uint16_t site_id;
    uint8_t modifiers;
    uint8_t flags;
    uint8_t reserved[2];
} guest_input_key_wanted;

typedef struct guest_input_pointer_move {
    uint64_t request_id;
    uint32_t pos_x;
    uint32_t pos_y;
    uint32_t delay_us;
    uint8_t reserved[4];
} guest_input_pointer_move;

typedef struct guest_input_button {
    uint64_t request_id;
    uint32_t delay_us;
    uint8_t button;
    uint8_t pressed;
    uint8_t reserved[2];
} guest_input_button;

typedef struct guest_input_key {
    uint64_t request_id;
    uint32_t delay_us;
    uint16_t key_code;
    uint8_t pressed;
    uint8_t reserved[1];
} guest_input_key;

typedef struct guest_input_sent {
    uint64_t request_id;
} guest_input_sent;

typedef struct guest_input_failed {
    uint64_t request_id;
    uint32_t error_code;
    uint8_t reserved[4];
} guest_input_failed;

typedef struct guest_input_refused {
    uint16_t reason;
    uint16_t detail;
    uint8_t reserved[4];
} guest_input_refused;

typedef struct guest_input_caps_set {
    uint32_t actions_per_run;
    uint32_t runs_per_day;
    uint32_t submits_per_site_per_day;
    uint8_t reserved[4];
} guest_input_caps_set;

typedef struct guest_input_seed_set {
    uint64_t seed;
} guest_input_seed_set;

typedef struct guest_input_frame_set {
    uint32_t width;
    uint32_t height;
    uint8_t reserved[8];
} guest_input_frame_set;

typedef struct guest_input_run_started {
    uint64_t run_id;
    uint16_t site_id;
    uint8_t reserved[6];
} guest_input_run_started;

_Static_assert(sizeof(guest_input_click_wanted) == GUEST_CLICK_WANTED_BYTES, "click_wanted is 16 bytes");
_Static_assert(offsetof(guest_input_click_wanted, pos_y) == 4, "click_wanted.pos_y at 4");
_Static_assert(offsetof(guest_input_click_wanted, site_id) == 8, "click_wanted.site_id at 8");
_Static_assert(offsetof(guest_input_click_wanted, button) == 10, "click_wanted.button at 10");
_Static_assert(offsetof(guest_input_click_wanted, flags) == 11, "click_wanted.flags at 11");
_Static_assert(offsetof(guest_input_click_wanted, reserved) == 12, "click_wanted.reserved at 12");
_Static_assert(sizeof(guest_input_type_wanted) == GUEST_TYPE_WANTED_BYTES, "type_wanted is 8 bytes");
_Static_assert(offsetof(guest_input_type_wanted, reserved) == 2, "type_wanted.reserved at 2");
_Static_assert(sizeof(guest_input_key_wanted) == GUEST_KEY_WANTED_BYTES, "key_wanted is 8 bytes");
_Static_assert(offsetof(guest_input_key_wanted, site_id) == 2, "key_wanted.site_id at 2");
_Static_assert(offsetof(guest_input_key_wanted, modifiers) == 4, "key_wanted.modifiers at 4");
_Static_assert(offsetof(guest_input_key_wanted, flags) == 5, "key_wanted.flags at 5");
_Static_assert(offsetof(guest_input_key_wanted, reserved) == 6, "key_wanted.reserved at 6");
_Static_assert(sizeof(guest_input_pointer_move) == GUEST_POINTER_MOVE_BYTES, "pointer_move is 24 bytes");
_Static_assert(offsetof(guest_input_pointer_move, pos_x) == 8, "pointer_move.pos_x at 8");
_Static_assert(offsetof(guest_input_pointer_move, pos_y) == 12, "pointer_move.pos_y at 12");
_Static_assert(offsetof(guest_input_pointer_move, delay_us) == 16, "pointer_move.delay_us at 16");
_Static_assert(offsetof(guest_input_pointer_move, reserved) == 20, "pointer_move.reserved at 20");
_Static_assert(sizeof(guest_input_button) == GUEST_BUTTON_BYTES, "button is 16 bytes");
_Static_assert(offsetof(guest_input_button, delay_us) == 8, "button.delay_us at 8");
_Static_assert(offsetof(guest_input_button, button) == 12, "button.button at 12");
_Static_assert(offsetof(guest_input_button, pressed) == 13, "button.pressed at 13");
_Static_assert(offsetof(guest_input_button, reserved) == 14, "button.reserved at 14");
_Static_assert(sizeof(guest_input_key) == GUEST_KEY_BYTES, "key is 16 bytes");
_Static_assert(offsetof(guest_input_key, delay_us) == 8, "key.delay_us at 8");
_Static_assert(offsetof(guest_input_key, key_code) == 12, "key.key_code at 12");
_Static_assert(offsetof(guest_input_key, pressed) == 14, "key.pressed at 14");
_Static_assert(offsetof(guest_input_key, reserved) == 15, "key.reserved at 15");
_Static_assert(sizeof(guest_input_sent) == GUEST_SENT_BYTES, "sent is 8 bytes");
_Static_assert(sizeof(guest_input_failed) == GUEST_FAILED_BYTES, "failed is 16 bytes");
_Static_assert(offsetof(guest_input_failed, error_code) == 8, "failed.error_code at 8");
_Static_assert(offsetof(guest_input_failed, reserved) == 12, "failed.reserved at 12");
_Static_assert(sizeof(guest_input_refused) == GUEST_REFUSED_BYTES, "refused is 8 bytes");
_Static_assert(offsetof(guest_input_refused, detail) == 2, "refused.detail at 2");
_Static_assert(offsetof(guest_input_refused, reserved) == 4, "refused.reserved at 4");
_Static_assert(sizeof(guest_input_caps_set) == GUEST_CAPS_SET_BYTES, "caps_set is 16 bytes");
_Static_assert(offsetof(guest_input_caps_set, runs_per_day) == 4, "caps_set.runs_per_day at 4");
_Static_assert(offsetof(guest_input_caps_set, submits_per_site_per_day) == 8, "caps_set.submits_per_site_per_day at 8");
_Static_assert(offsetof(guest_input_caps_set, reserved) == 12, "caps_set.reserved at 12");
_Static_assert(sizeof(guest_input_seed_set) == GUEST_SEED_SET_BYTES, "seed_set is 8 bytes");
_Static_assert(sizeof(guest_input_frame_set) == GUEST_FRAME_SET_BYTES, "frame_set is 16 bytes");
_Static_assert(offsetof(guest_input_frame_set, height) == 4, "frame_set.height at 4");
_Static_assert(offsetof(guest_input_frame_set, reserved) == 8, "frame_set.reserved at 8");
_Static_assert(sizeof(guest_input_run_started) == GUEST_RUN_STARTED_BYTES, "run_started is 16 bytes");
_Static_assert(offsetof(guest_input_run_started, site_id) == 8, "run_started.site_id at 8");
_Static_assert(offsetof(guest_input_run_started, reserved) == 10, "run_started.reserved at 10");

extern const ev_entry guest_input_click_wanted_entry;
extern const ev_entry guest_input_type_wanted_entry;
extern const ev_entry guest_input_key_wanted_entry;
extern const ev_entry guest_input_pointer_move_entry;
extern const ev_entry guest_input_button_entry;
extern const ev_entry guest_input_key_entry;
extern const ev_entry guest_input_sent_entry;
extern const ev_entry guest_input_failed_entry;
extern const ev_entry guest_input_refused_entry;
extern const ev_entry guest_input_caps_set_entry;
extern const ev_entry guest_input_seed_set_entry;
extern const ev_entry guest_input_frame_set_entry;
extern const ev_entry guest_input_run_started_entry;
extern const ev_catalog guest_catalog;

#endif
