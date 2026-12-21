#ifndef SYSTEMS_DESK_WORK_CATALOG_BRIDGE_CATALOG_BRIDGE_H
#define SYSTEMS_DESK_WORK_CATALOG_BRIDGE_CATALOG_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_BRIDGE_SCOPE = 2, WORK_GUEST_CLICK_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 31,
    WORK_GUEST_TYPE_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 32, WORK_GUEST_KEY_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 33,
    WORK_GUEST_SCREEN_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 34, WORK_GUEST_INPUT_REFUSED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 35,
    WORK_GUEST_SCREEN_FRAME = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 36, WORK_GUEST_SCREEN_REFUSED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 37,
    WORK_GUEST_CONSOLE_LOCKED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 38, WORK_GUEST_MOVE_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 59,
    WORK_GUEST_INPUT_DONE = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 60, WORK_GUEST_MONITOR_DOWN = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 61,
    WORK_GUEST_VM_EVENT = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 62,
    WORK_GUEST_LANDMARK_WANTED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 77, WORK_GUEST_LANDMARK_CHECKED = WORK_BRIDGE_SCOPE * EV_SCOPE_KINDS + 78
};

enum {
    WORK_BRIDGE_TEXT_MAX = 2048, WORK_BRIDGE_INPUT_REFUSE_MAX = 12, WORK_BRIDGE_SCREEN_REFUSE_MAX = 9, WORK_BRIDGE_SCREEN_MAX_BYTES = 16777216,
    WORK_BRIDGE_FRAME_DIM_MAX = 16384, WORK_BRIDGE_SCREEN_FLAG_MAX = 1, WORK_GUEST_CLICK_WANTED_BYTES = 16, WORK_GUEST_MOVE_WANTED_BYTES = 16,
    WORK_GUEST_TYPE_WANTED_BYTES = 8, WORK_GUEST_KEY_WANTED_BYTES = 8, WORK_GUEST_SCREEN_WANTED_BYTES = 8, WORK_GUEST_INPUT_REFUSED_BYTES = 8,
    WORK_GUEST_SCREEN_FRAME_BYTES = 64, WORK_GUEST_SCREEN_REFUSED_BYTES = 8, WORK_GUEST_CONSOLE_LOCKED_BYTES = 8, WORK_GUEST_INPUT_DONE_BYTES = 8,
    WORK_GUEST_MONITOR_DOWN_BYTES = 16,
    WORK_GUEST_VM_EVENT_BYTES = 16,
    WORK_GUEST_LANDMARK_WANTED_BYTES = 48, WORK_GUEST_LANDMARK_CHECKED_BYTES = 16
};

typedef struct work_guest_click_wanted {
    uint32_t pos_x; uint32_t pos_y; uint16_t site_id; uint8_t button; uint8_t flags; uint8_t reserved[4];
} work_guest_click_wanted;

typedef struct work_guest_move_wanted {
    uint32_t pos_x; uint32_t pos_y; uint16_t site_id; uint8_t reserved[6];
} work_guest_move_wanted;

typedef struct work_guest_type_wanted {
    uint16_t text_bytes; uint8_t reserved[6];
} work_guest_type_wanted;

typedef struct work_guest_key_wanted {
    uint16_t key_code; uint16_t site_id; uint8_t modifiers; uint8_t flags; uint8_t reserved[2];
} work_guest_key_wanted;

typedef struct work_guest_screen_wanted {
    uint32_t step_num; uint8_t short_lived; uint8_t reserved[3];
} work_guest_screen_wanted;

typedef struct work_guest_input_refused {
    uint16_t reason; uint16_t detail; uint8_t reserved[4];
} work_guest_input_refused;

typedef struct work_guest_screen_frame {
    uint64_t frame_seq; uint32_t step_num; uint32_t byte_len; uint32_t width; uint32_t height; uint8_t hash[EV_BLOB_HASH_BYTES]; uint8_t short_lived;
    uint8_t reserved[7];
} work_guest_screen_frame;

typedef struct work_guest_screen_refused {
    uint16_t reason; uint16_t detail; uint8_t reserved[4];
} work_guest_screen_refused;

typedef struct work_guest_console_locked {
    uint8_t reserved[8];
} work_guest_console_locked;

typedef struct work_guest_input_done {
    uint64_t request_id;
} work_guest_input_done;

typedef struct work_guest_monitor_down {
    uint64_t session_num; uint8_t reason; uint8_t reserved[7];
} work_guest_monitor_down;

typedef struct work_guest_vm_event {
    uint64_t session_num; uint8_t kind; uint8_t reserved[7];
} work_guest_vm_event;

typedef struct work_guest_landmark_wanted {
    uint64_t check_id; uint8_t playbook_hash[EV_BLOB_HASH_BYTES]; uint32_t landmark_code; uint16_t site_id; uint8_t reserved[2];
} work_guest_landmark_wanted;

typedef struct work_guest_landmark_checked {
    uint64_t check_id; uint16_t site_id; uint8_t passed; uint8_t reserved[5];
} work_guest_landmark_checked;

_Static_assert(sizeof(work_guest_click_wanted) == WORK_GUEST_CLICK_WANTED_BYTES, "click_wanted is 16 bytes");
_Static_assert(offsetof(work_guest_click_wanted, pos_y) == 4, "click_wanted.pos_y at 4");
_Static_assert(offsetof(work_guest_click_wanted, site_id) == 8, "click_wanted.site_id at 8");
_Static_assert(offsetof(work_guest_click_wanted, button) == 10, "click_wanted.button at 10");
_Static_assert(offsetof(work_guest_click_wanted, flags) == 11, "click_wanted.flags at 11");
_Static_assert(offsetof(work_guest_click_wanted, reserved) == 12, "click_wanted.reserved at 12");
_Static_assert(sizeof(work_guest_type_wanted) == WORK_GUEST_TYPE_WANTED_BYTES, "type_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_type_wanted, reserved) == 2, "type_wanted.reserved at 2");
_Static_assert(sizeof(work_guest_key_wanted) == WORK_GUEST_KEY_WANTED_BYTES, "key_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_key_wanted, site_id) == 2, "key_wanted.site_id at 2");
_Static_assert(offsetof(work_guest_key_wanted, modifiers) == 4, "key_wanted.modifiers at 4");
_Static_assert(offsetof(work_guest_key_wanted, flags) == 5, "key_wanted.flags at 5");
_Static_assert(offsetof(work_guest_key_wanted, reserved) == 6, "key_wanted.reserved at 6");
_Static_assert(sizeof(work_guest_screen_wanted) == WORK_GUEST_SCREEN_WANTED_BYTES, "screen_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_screen_wanted, short_lived) == 4, "screen_wanted.short_lived at 4");
_Static_assert(offsetof(work_guest_screen_wanted, reserved) == 5, "screen_wanted.reserved at 5");
_Static_assert(sizeof(work_guest_input_refused) == WORK_GUEST_INPUT_REFUSED_BYTES, "input_refused is 8 bytes");
_Static_assert(offsetof(work_guest_input_refused, detail) == 2, "input_refused.detail at 2");
_Static_assert(offsetof(work_guest_input_refused, reserved) == 4, "input_refused.reserved at 4");
_Static_assert(sizeof(work_guest_screen_frame) == WORK_GUEST_SCREEN_FRAME_BYTES, "screen_frame is 64 bytes");
_Static_assert(offsetof(work_guest_screen_frame, step_num) == 8, "screen_frame.step_num at 8");
_Static_assert(offsetof(work_guest_screen_frame, byte_len) == 12, "screen_frame.byte_len at 12");
_Static_assert(offsetof(work_guest_screen_frame, width) == 16, "screen_frame.width at 16");
_Static_assert(offsetof(work_guest_screen_frame, height) == 20, "screen_frame.height at 20");
_Static_assert(offsetof(work_guest_screen_frame, hash) == 24, "screen_frame.hash at 24");
_Static_assert(offsetof(work_guest_screen_frame, short_lived) == 56, "screen_frame.short_lived at 56");
_Static_assert(offsetof(work_guest_screen_frame, reserved) == 57, "screen_frame.reserved at 57");
_Static_assert(sizeof(work_guest_screen_refused) == WORK_GUEST_SCREEN_REFUSED_BYTES, "screen_refused is 8 bytes");
_Static_assert(offsetof(work_guest_screen_refused, detail) == 2, "screen_refused.detail at 2");
_Static_assert(offsetof(work_guest_screen_refused, reserved) == 4, "screen_refused.reserved at 4");
_Static_assert(sizeof(work_guest_console_locked) == WORK_GUEST_CONSOLE_LOCKED_BYTES, "console_locked is 8 bytes");

enum {
    WORK_SEAMS_SCOPE = 2, WORK_SITE_START_ALLOWED = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 39, WORK_TYPED_FIELDS = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 40,
    WORK_RUN_STOP_DETAIL = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 41, WORK_VERIFY_REPLIED = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 42,
    WORK_VERIFY_TIMEOUT_SET = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 63
};

enum {
    WORK_LANDMARK_RUN_ID = 2147483647, WORK_LANDMARK_STEP_INDEX = 0,
    WORK_SEAMS_HASH_BYTES = 32, WORK_SEAMS_JOB_ID_BYTES = 16, WORK_SEAMS_PUB_ID_BYTES = 16, WORK_SEAMS_FIELD_LEN_MAX = 2048, WORK_TYPED_FIELDS_MAX = 12,
    WORK_TYPED_FIELD_BYTES = 40, WORK_TYPED_FIELDS_TAIL_MAX = 480, WORK_SITE_START_ALLOWED_BYTES = 104, WORK_TYPED_FIELDS_BYTES = 48,
    WORK_RUN_STOP_DETAIL_BYTES = 16, WORK_VERIFY_REPLIED_BYTES = 48, WORK_VERIFY_TIMEOUT_SET_BYTES = 8, WORK_VERIFY_TIMEOUT_DEFAULT_TICKS = 5,
    WORK_VERIFY_TIMEOUT_MIN_TICKS = 1,
    WORK_VERIFY_TIMEOUT_MAX_TICKS = 60
};

enum {
    WORK_QKIND_STEP = 1, WORK_QKIND_PREVIEW = 2, WORK_QKIND_READBACK = 3,
    WORK_QKIND_LANDMARK = 4,
    WORK_QKIND_MAX = 4
};

typedef struct work_site_start_allowed {
    uint8_t job_id[WORK_SEAMS_JOB_ID_BYTES]; uint8_t pub_id[WORK_SEAMS_PUB_ID_BYTES]; uint8_t playbook_hash[WORK_SEAMS_HASH_BYTES];
    uint8_t content_hash[WORK_SEAMS_HASH_BYTES]; uint16_t site_id; uint8_t flags; uint8_t reserved[5];
} work_site_start_allowed;

typedef struct work_typed_field {
    uint8_t field_hash[WORK_SEAMS_HASH_BYTES]; uint16_t field_len; uint8_t field_code; uint8_t reserved[5];
} work_typed_field;

typedef struct work_typed_fields {
    uint8_t content_hash[WORK_SEAMS_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint16_t field_count; uint8_t reserved[8];
} work_typed_fields;

typedef struct work_run_stop_detail {
    uint32_t run_id; uint16_t step_index; uint16_t detail; uint8_t stop_reason; uint8_t reserved[7];
} work_run_stop_detail;

typedef struct work_verify_replied {
    uint8_t frame_hash[WORK_SEAMS_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint16_t point_x; uint16_t point_y; uint8_t question_code;
    uint8_t answer_code; uint8_t question_kind; uint8_t reserved[3];
} work_verify_replied;

typedef struct work_verify_timeout_set {
    uint32_t timeout_ticks; uint8_t reserved[4];
} work_verify_timeout_set;

_Static_assert(sizeof(work_site_start_allowed) == WORK_SITE_START_ALLOWED_BYTES, "start_allowed is 104 bytes");
_Static_assert(offsetof(work_site_start_allowed, pub_id) == 16, "start_allowed.pub_id at 16");
_Static_assert(offsetof(work_site_start_allowed, playbook_hash) == 32, "start_allowed.playbook_hash at 32");
_Static_assert(offsetof(work_site_start_allowed, content_hash) == 64, "start_allowed.content_hash at 64");
_Static_assert(offsetof(work_site_start_allowed, site_id) == 96, "start_allowed.site_id at 96");
_Static_assert(offsetof(work_site_start_allowed, flags) == 98, "start_allowed.flags at 98");
_Static_assert(offsetof(work_site_start_allowed, reserved) == 99, "start_allowed.reserved at 99");
_Static_assert(sizeof(work_typed_field) == WORK_TYPED_FIELD_BYTES, "typed_field is 40 bytes");
_Static_assert(offsetof(work_typed_field, field_len) == 32, "typed_field.field_len at 32");
_Static_assert(offsetof(work_typed_field, field_code) == 34, "typed_field.field_code at 34");
_Static_assert(offsetof(work_typed_field, reserved) == 35, "typed_field.reserved at 35");
_Static_assert(sizeof(work_typed_fields) == WORK_TYPED_FIELDS_BYTES, "typed_fields is 48 bytes");
_Static_assert(offsetof(work_typed_fields, run_id) == 32, "typed_fields.run_id at 32");
_Static_assert(offsetof(work_typed_fields, step_index) == 36, "typed_fields.step_index at 36");
_Static_assert(offsetof(work_typed_fields, field_count) == 38, "typed_fields.field_count at 38");
_Static_assert(offsetof(work_typed_fields, reserved) == 40, "typed_fields.reserved at 40");
_Static_assert(sizeof(work_run_stop_detail) == WORK_RUN_STOP_DETAIL_BYTES, "run_stop_detail is 16 bytes");
_Static_assert(offsetof(work_run_stop_detail, step_index) == 4, "run_stop_detail.step_index at 4");
_Static_assert(offsetof(work_run_stop_detail, detail) == 6, "run_stop_detail.detail at 6");
_Static_assert(offsetof(work_run_stop_detail, stop_reason) == 8, "run_stop_detail.stop_reason at 8");
_Static_assert(offsetof(work_run_stop_detail, reserved) == 9, "run_stop_detail.reserved at 9");
_Static_assert(sizeof(work_verify_replied) == WORK_VERIFY_REPLIED_BYTES, "verify_replied is 48 bytes");
_Static_assert(offsetof(work_verify_replied, run_id) == 32, "verify_replied.run_id at 32");
_Static_assert(offsetof(work_verify_replied, step_index) == 36, "verify_replied.step_index at 36");
_Static_assert(offsetof(work_verify_replied, point_x) == 38, "verify_replied.point_x at 38");
_Static_assert(offsetof(work_verify_replied, point_y) == 40, "verify_replied.point_y at 40");
_Static_assert(offsetof(work_verify_replied, question_code) == 42, "verify_replied.question_code at 42");
_Static_assert(offsetof(work_verify_replied, answer_code) == 43, "verify_replied.answer_code at 43");
_Static_assert(offsetof(work_verify_replied, question_kind) == 44, "verify_replied.question_kind at 44");
_Static_assert(offsetof(work_verify_replied, reserved) == 45, "verify_replied.reserved at 45");

#endif
