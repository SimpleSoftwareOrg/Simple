#ifndef SYSTEMS_DESK_WORK_CATALOG_RECORDS_CATALOG_RECORDS_H
#define SYSTEMS_DESK_WORK_CATALOG_RECORDS_CATALOG_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum {
    WORK_STEPS_MAX = 64, WORK_STEP_INDEX_MAX = 63, WORK_NAME_BYTES = 32, WORK_JOB_ID_BYTES = 16,
    WORK_PUB_ID_BYTES = 16, WORK_HASH_BYTES = 32, WORK_STEP_BYTES = 120, WORK_PLAYBOOK_TAIL_MAX = 7680,
    WORK_PREVIEW_FIELDS_MAX = 12, WORK_FIELD_REF_BYTES = 40, WORK_PREVIEW_TAIL_MAX = 480,
    WORK_READBACK_STEPS_MAX = 16, WORK_READBACK_TAIL_MAX = 1920, WORK_READBACK_URL_MAX = 512,
    WORK_READBACK_TRIES_DEFAULT = 3, WORK_READBACK_SPACING_DEFAULT = 60, WORK_READBACK_TRIES_MAX = 16, WORK_READBACK_SPACING_MAX = 3600,
    WORK_STEP_CLASS_BYTES = 1, WORK_STEP_CLASSES_TAIL_MAX = 64, WORK_RETENTION_KEEP = 1, WORK_RETENTION_SHORT = 2, WORK_RETENTION_MAX = 2,
    WORK_SHORT_SPAN_DEFAULT_S = 86400, WORK_SHORT_SPAN_MIN_S = 3600, WORK_SHORT_SPAN_MAX_S = 2592000,
    WORK_KEEP_SPAN_DEFAULT_S = 7776000, WORK_KEEP_SPAN_MIN_S = 604800, WORK_KEEP_SPAN_MAX_S = 63072000
};

enum {
    WORK_PLAYBOOK_LOADED_BYTES = 48, WORK_RUN_WANTED_BYTES = 104, WORK_RUN_STARTED_BYTES = 112,
    WORK_STEP_STARTED_BYTES = 16, WORK_STEP_ENDED_BYTES = 16, WORK_VERIFY_ASKED_BYTES = 48,
    WORK_VERIFY_ANSWERED_BYTES = 48, WORK_GATE_OPENED_BYTES = 40, WORK_GATE_REFUSED_BYTES = 40,
    WORK_RUN_ENDED_BYTES = 48, WORK_REJECTED_BYTES = 16, WORK_TICK_BYTES = 8,
    WORK_TYPED_CONTENT_BYTES = 40, WORK_PREVIEW_FIELDS_BYTES = 48, WORK_PREVIEW_ASKED_BYTES = 80,
    WORK_PREVIEW_ENDED_BYTES = 48, WORK_GATE_RESULT_BYTES = 80, WORK_READBACK_LOADED_BYTES = 48,
    WORK_READBACK_STARTED_BYTES = 48, WORK_READBACK_ADDRESS_BYTES = 16, WORK_READBACK_ENDED_BYTES = 80,
    WORK_STEP_CLASSES_SET_BYTES = 40, WORK_RETENTION_SET_BYTES = 16, WORK_FRAME_REMOVED_BYTES = 56, WORK_VERIFY_USAGE_BYTES = 48,
};

enum {
    WORK_STOP_NONE = 0, WORK_STOP_LANDMARK_FAILED = 1, WORK_STOP_UNEXPECTED_SCREEN = 2,
    WORK_STOP_PREVIEW_DIFFERS = 3, WORK_STOP_CAP_REACHED = 4, WORK_STOP_PERSON_AT_CONSOLE = 5,
    WORK_STOP_VERIFIER_UNAVAILABLE = 6, WORK_STOP_SUBMIT_GATE_CLOSED = 7,
    WORK_STOP_MONITOR_DOWN = 8, WORK_STOP_VM_GONE = 9, WORK_STOP_VERIFIER_REFUSED = 10,
    WORK_STOP_CONTROL_MISSING = 11, WORK_STOP_KEY_STUCK = 12, WORK_STOP_FOCUS_MOVED = 13,
    WORK_STOP_WORD_NOT_SHOWN = 14,
    WORK_STOP_MAX = 14
};

enum {
    WORK_RESULT_NONE = 0, WORK_RESULT_DONE = 1, WORK_RESULT_STOPPED = 2,
    WORK_RESULT_UNKNOWN = 3, WORK_RESULT_WAITS_PERSON = 4, WORK_RESULT_MAX = 4
};

enum {
    WORK_NEXT_NONE = 0, WORK_NEXT_READBACK = 1, WORK_NEXT_PERSON = 2, WORK_NEXT_MAX = 2
};

enum {
    WORK_STEP_NONE = 0, WORK_STEP_MOVE = 1, WORK_STEP_CLICK = 2, WORK_STEP_TYPE = 3,
    WORK_STEP_UPLOAD = 4, WORK_STEP_KEY = 5, WORK_STEP_WAIT = 6, WORK_STEP_MAX = 6
};

enum {
    WORK_PHASE_NONE = 0, WORK_PHASE_ACT = 1, WORK_PHASE_CAPTURE = 2, WORK_PHASE_CHECK = 3,
    WORK_PHASE_LOCATE = 4,
    WORK_PHASE_MAX = 4
};

enum {
    WORK_STEP_FLAG_NONE = 0, WORK_STEP_FLAG_SUBMIT = 1, WORK_STEP_FLAG_PREVIEW = 2, WORK_STEP_FLAG_LANDMARK = 4,
    WORK_STEP_FLAG_LOCATE = 8
};

enum {
    WORK_STEP_RES_OK = 1, WORK_STEP_RES_STOPPED = 2, WORK_STEP_RES_SKIPPED = 3,
    WORK_STEP_RES_UNKNOWN = 4, WORK_STEP_RES_MAX = 4
};

enum {
    WORK_RUN_FLAG_DRY_RUN = 1, WORK_RUN_FLAG_PREPARE_ONLY = 2, WORK_RUN_FLAG_MASK = 3
};

enum {
    WORK_QID_NONE = 0, WORK_QID_SESSION_ALIVE = 1, WORK_QID_NO_BLOCKER = 2, WORK_QID_SCREEN_MATCHES = 3,
    WORK_QID_LOCATE_CONTROL = 4, WORK_QID_PREVIEW_MATCHES = 5, WORK_QID_SUBMIT_READY = 6,
    WORK_QID_READBACK_OUTCOME = 7, WORK_QID_CHOOSE_NEXT_STEP = 8, WORK_QID_MAX = 8
};

enum {
    WORK_VERIFY_YES = 1, WORK_VERIFY_NO = 2, WORK_VERIFY_POINT = 3, WORK_VERIFY_PRESENT = 4,
    WORK_VERIFY_ABSENT = 5, WORK_VERIFY_AMBIGUOUS = 6, WORK_VERIFY_UNAVAILABLE = 7,
    WORK_VERIFY_BAD_REPLY = 8, WORK_VERIFY_REFUSED = 9, WORK_VERIFY_MAX = 9
};

enum {
    WORK_GATE_REFUSE_NOT_READY = 1, WORK_GATE_REFUSE_PREVIEW = 2, WORK_GATE_REFUSE_APPROVAL = 3,
    WORK_GATE_REFUSE_LOCKED = 4, WORK_GATE_REFUSE_MAX = 4
};

enum {
    WORK_REJECT_BUSY = 1, WORK_REJECT_NO_PLAYBOOK = 2, WORK_REJECT_HASH_MISMATCH = 3,
    WORK_REJECT_BAD_PLAYBOOK = 4, WORK_REJECT_BAD_FLAGS = 5, WORK_REJECT_BAD_STEP = 6,
    WORK_REJECT_BAD_ANSWER = 7, WORK_REJECT_NO_RUN = 8, WORK_REJECT_CONSOLE_LOCKED = 9,
    WORK_REJECT_NOT_RELEASED = 10, WORK_REJECT_NO_YES = 11, WORK_REJECT_MAX = 11
};

enum {
    WORK_FIELD_NONE = 0, WORK_FIELD_TITLE = 1, WORK_FIELD_SHORT_TEXT = 2, WORK_FIELD_BODY_TEXT = 3,
    WORK_FIELD_EVENT_DATE = 4, WORK_FIELD_EVENT_TIME = 5, WORK_FIELD_LINEUP = 6, WORK_FIELD_DRESS_CODE = 7,
    WORK_FIELD_TICKET_NOTE = 8, WORK_FIELD_EVENT_URL = 9, WORK_FIELD_IMAGE_COUNT = 10, WORK_FIELD_MAX = 10
};

enum {
    WORK_GATE_RES_OPENED = 1, WORK_GATE_RES_REFUSED = 2, WORK_GATE_RES_WAITS_PERSON = 3, WORK_GATE_RES_DONE_DRY = 4, WORK_GATE_RES_MAX = 4,
    WORK_GATE_SUB_NONE = 0, WORK_GATE_SUB_NOT_READY = 1, WORK_GATE_SUB_PREVIEW = 2, WORK_GATE_SUB_APPROVAL = 3,
    WORK_GATE_SUB_LOCKED = 4, WORK_GATE_SUB_DRY_RUN = 5, WORK_GATE_SUB_PREPARE_ONLY = 6, WORK_GATE_SUB_MAX = 6,
    WORK_RB_TRIGGER_SUBMIT = 1, WORK_RB_TRIGGER_UNKNOWN = 2, WORK_RB_TRIGGER_MAX = 2,
    WORK_RB_RES_LIVE = 1, WORK_RB_RES_UNKNOWN = 2, WORK_RB_RES_MAX = 2
};

typedef struct work_step {
    uint32_t pos_x; uint32_t pos_y; uint32_t cap_ticks; uint32_t max_repeats; uint16_t key_code; uint8_t kind; uint8_t flags; uint8_t question_code;
    uint8_t reserved[3]; char target[WORK_NAME_BYTES]; char text_ref[WORK_NAME_BYTES]; char landmark[WORK_NAME_BYTES];
} work_step;

typedef struct work_playbook_loaded {
    uint8_t playbook_hash[WORK_HASH_BYTES]; uint32_t wait_budget_ticks; uint32_t step_cap; uint16_t step_count; uint16_t gate_step; uint8_t reserved[4];
} work_playbook_loaded;

typedef struct work_run_wanted {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint8_t playbook_hash[WORK_HASH_BYTES]; uint8_t content_hash[WORK_HASH_BYTES];
    uint16_t site_id; uint8_t flags; uint8_t reserved[5];
} work_run_wanted;

typedef struct work_run_started {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint8_t playbook_hash[WORK_HASH_BYTES]; uint8_t content_hash[WORK_HASH_BYTES];
    uint32_t run_id; uint16_t step_count; uint16_t site_id; uint8_t flags; uint8_t reserved[7];
} work_run_started;

typedef struct work_step_started {
    uint32_t run_id; uint16_t step_index; uint8_t step_kind; uint8_t phase; uint32_t attempt; uint8_t reserved[4];
} work_step_started;

typedef struct work_step_ended {
    uint32_t run_id; uint16_t step_index; uint8_t result; uint8_t stop_reason; uint8_t reserved[8];
} work_step_ended;

typedef struct work_verify_asked {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint8_t question_code; uint8_t reserved[9];
} work_verify_asked;

typedef struct work_verify_answered {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint16_t point_x; uint16_t point_y; uint8_t question_code; uint8_t answer_code;
    uint8_t reserved[4];
} work_verify_answered;

typedef struct work_gate_opened {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint32_t run_id; uint16_t step_index; uint8_t reserved[2];
} work_gate_opened;

typedef struct work_gate_refused {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint32_t run_id; uint16_t step_index; uint8_t reason; uint8_t reserved[1];
} work_gate_refused;

typedef struct work_run_ended {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint32_t run_id; uint16_t last_step; uint8_t result; uint8_t stop_reason;
    uint8_t next_action; uint8_t reserved[7];
} work_run_ended;

typedef struct work_rejected {
    uint32_t run_id; uint16_t reason; uint16_t detail; uint8_t reserved[8];
} work_rejected;

typedef struct work_tick {
    uint32_t count; uint8_t reserved[4];
} work_tick;

typedef struct work_typed_content {
    uint8_t content_hash[WORK_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint8_t reserved[2];
} work_typed_content;
typedef struct work_field_ref {
    uint8_t field_hash[WORK_HASH_BYTES]; uint8_t field_code; uint8_t reserved[7];
} work_field_ref;
typedef struct work_preview_fields {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint16_t field_count; uint8_t reserved[8];
} work_preview_fields;
typedef struct work_preview_asked {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint8_t field_hash[WORK_HASH_BYTES];
    uint32_t run_id; uint16_t step_index; uint8_t question_code; uint8_t field_code; uint8_t reserved[8];
} work_preview_asked;
typedef struct work_preview_ended {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint32_t run_id; uint16_t step_index; uint8_t passed; uint8_t stop_reason;
    uint8_t field_code; uint8_t fields_checked; uint8_t reserved[6];
} work_preview_ended;
typedef struct work_gate_result {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint8_t frame_hash[WORK_HASH_BYTES];
    uint32_t run_id; uint16_t step_index; uint8_t result; uint8_t refuse_reason; uint8_t next_action; uint8_t reserved[7];
} work_gate_result;
typedef struct work_readback_loaded {
    uint8_t playbook_hash[WORK_HASH_BYTES]; uint16_t max_tries; uint16_t spacing_ticks; uint16_t step_count; uint16_t address_step; uint8_t reserved[8];
} work_readback_loaded;
typedef struct work_readback_started {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES];
    uint32_t run_id; uint16_t try_index; uint16_t max_tries; uint8_t trigger; uint8_t reserved[7];
} work_readback_started;
typedef struct work_readback_address {
    uint32_t run_id; uint16_t step_index; uint16_t url_bytes; uint8_t reserved[8];
} work_readback_address;
typedef struct work_readback_ended {
    uint8_t job_id[WORK_JOB_ID_BYTES]; uint8_t pub_id[WORK_PUB_ID_BYTES]; uint8_t frame_hash[WORK_HASH_BYTES];
    uint32_t run_id; uint16_t tries_done; uint16_t url_bytes; uint8_t result; uint8_t next_action; uint8_t stop_reason; uint8_t reserved[5];
} work_readback_ended;

typedef struct work_step_class { uint8_t retention_class; } work_step_class;
typedef struct work_step_classes_set {
    uint8_t playbook_hash[WORK_HASH_BYTES]; uint16_t step_count; uint8_t reserved[6];
} work_step_classes_set;
typedef struct work_retention_set { uint32_t short_span_s; uint32_t keep_span_s; uint8_t reserved[8]; } work_retention_set;
typedef struct work_frame_removed {
    uint8_t frame_hash[WORK_HASH_BYTES]; int64_t removed_time_us; uint32_t run_id; uint16_t step_index; uint8_t retention_class; uint8_t reserved[9];
} work_frame_removed;
typedef struct work_verify_usage {
    uint8_t frame_hash[WORK_HASH_BYTES]; uint32_t run_id; uint32_t tokens_in; uint32_t tokens_out;
    uint16_t step_index; uint8_t question_code; uint8_t answer_code;
} work_verify_usage;

_Static_assert(sizeof(work_step) == WORK_STEP_BYTES, "work_step is 120 bytes"); _Static_assert(offsetof(work_step, pos_y) == 4, "work_step.pos_y at 4");
_Static_assert(offsetof(work_step, cap_ticks) == 8, "work_step.cap_ticks at 8");
_Static_assert(offsetof(work_step, max_repeats) == 12, "work_step.max_repeats at 12");
_Static_assert(offsetof(work_step, key_code) == 16, "work_step.key_code at 16"); _Static_assert(offsetof(work_step, kind) == 18, "work_step.kind at 18");
_Static_assert(offsetof(work_step, flags) == 19, "work_step.flags at 19");
_Static_assert(offsetof(work_step, question_code) == 20, "work_step.question_code at 20");
_Static_assert(offsetof(work_step, reserved) == 21, "work_step.reserved at 21"); _Static_assert(offsetof(work_step, target) == 24, "work_step.target at 24");
_Static_assert(offsetof(work_step, text_ref) == 56, "work_step.text_ref at 56");
_Static_assert(offsetof(work_step, landmark) == 88, "work_step.landmark at 88");
_Static_assert(sizeof(work_playbook_loaded) == WORK_PLAYBOOK_LOADED_BYTES, "playbook_loaded is 48 bytes");
_Static_assert(offsetof(work_playbook_loaded, wait_budget_ticks) == 32, "playbook_loaded.wait_budget_ticks at 32");
_Static_assert(offsetof(work_playbook_loaded, step_cap) == 36, "playbook_loaded.step_cap at 36");
_Static_assert(offsetof(work_playbook_loaded, step_count) == 40, "playbook_loaded.step_count at 40");
_Static_assert(offsetof(work_playbook_loaded, gate_step) == 42, "playbook_loaded.gate_step at 42");
_Static_assert(offsetof(work_playbook_loaded, reserved) == 44, "playbook_loaded.reserved at 44");
_Static_assert(sizeof(work_run_wanted) == WORK_RUN_WANTED_BYTES, "run_wanted is 104 bytes");
_Static_assert(offsetof(work_run_wanted, pub_id) == 16, "run_wanted.pub_id at 16");
_Static_assert(offsetof(work_run_wanted, playbook_hash) == 32, "run_wanted.playbook_hash at 32");
_Static_assert(offsetof(work_run_wanted, content_hash) == 64, "run_wanted.content_hash at 64");
_Static_assert(offsetof(work_run_wanted, site_id) == 96, "run_wanted.site_id at 96");
_Static_assert(offsetof(work_run_wanted, flags) == 98, "run_wanted.flags at 98");
_Static_assert(offsetof(work_run_wanted, reserved) == 99, "run_wanted.reserved at 99");
_Static_assert(sizeof(work_run_started) == WORK_RUN_STARTED_BYTES, "run_started is 112 bytes");
_Static_assert(offsetof(work_run_started, pub_id) == 16, "run_started.pub_id at 16");
_Static_assert(offsetof(work_run_started, playbook_hash) == 32, "run_started.playbook_hash at 32");
_Static_assert(offsetof(work_run_started, content_hash) == 64, "run_started.content_hash at 64");
_Static_assert(offsetof(work_run_started, run_id) == 96, "run_started.run_id at 96");
_Static_assert(offsetof(work_run_started, step_count) == 100, "run_started.step_count at 100");
_Static_assert(offsetof(work_run_started, site_id) == 102, "run_started.site_id at 102");
_Static_assert(offsetof(work_run_started, flags) == 104, "run_started.flags at 104");
_Static_assert(offsetof(work_run_started, reserved) == 105, "run_started.reserved at 105");
_Static_assert(sizeof(work_step_started) == WORK_STEP_STARTED_BYTES, "step_started is 16 bytes");
_Static_assert(offsetof(work_step_started, step_index) == 4, "step_started.step_index at 4");
_Static_assert(offsetof(work_step_started, step_kind) == 6, "step_started.step_kind at 6");
_Static_assert(offsetof(work_step_started, phase) == 7, "step_started.phase at 7");
_Static_assert(offsetof(work_step_started, attempt) == 8, "step_started.attempt at 8");
_Static_assert(offsetof(work_step_started, reserved) == 12, "step_started.reserved at 12");
_Static_assert(sizeof(work_step_ended) == WORK_STEP_ENDED_BYTES, "step_ended is 16 bytes");
_Static_assert(offsetof(work_step_ended, step_index) == 4, "step_ended.step_index at 4");
_Static_assert(offsetof(work_step_ended, result) == 6, "step_ended.result at 6");
_Static_assert(offsetof(work_step_ended, stop_reason) == 7, "step_ended.stop_reason at 7");
_Static_assert(offsetof(work_step_ended, reserved) == 8, "step_ended.reserved at 8");
_Static_assert(sizeof(work_verify_asked) == WORK_VERIFY_ASKED_BYTES, "verify_asked is 48 bytes");
_Static_assert(offsetof(work_verify_asked, run_id) == 32, "verify_asked.run_id at 32");
_Static_assert(offsetof(work_verify_asked, step_index) == 36, "verify_asked.step_index at 36");
_Static_assert(offsetof(work_verify_asked, question_code) == 38, "verify_asked.question_code at 38");
_Static_assert(offsetof(work_verify_asked, reserved) == 39, "verify_asked.reserved at 39");
_Static_assert(sizeof(work_verify_answered) == WORK_VERIFY_ANSWERED_BYTES, "verify_answered is 48 bytes");
_Static_assert(offsetof(work_verify_answered, run_id) == 32, "verify_answered.run_id at 32");
_Static_assert(offsetof(work_verify_answered, step_index) == 36, "verify_answered.step_index at 36");
_Static_assert(offsetof(work_verify_answered, point_x) == 38, "verify_answered.point_x at 38");
_Static_assert(offsetof(work_verify_answered, point_y) == 40, "verify_answered.point_y at 40");
_Static_assert(offsetof(work_verify_answered, question_code) == 42, "verify_answered.question_code at 42");
_Static_assert(offsetof(work_verify_answered, answer_code) == 43, "verify_answered.answer_code at 43");
_Static_assert(offsetof(work_verify_answered, reserved) == 44, "verify_answered.reserved at 44");
_Static_assert(sizeof(work_gate_opened) == WORK_GATE_OPENED_BYTES, "gate_opened is 40 bytes");
_Static_assert(offsetof(work_gate_opened, pub_id) == 16, "gate_opened.pub_id at 16");
_Static_assert(offsetof(work_gate_opened, run_id) == 32, "gate_opened.run_id at 32");
_Static_assert(offsetof(work_gate_opened, step_index) == 36, "gate_opened.step_index at 36");
_Static_assert(offsetof(work_gate_opened, reserved) == 38, "gate_opened.reserved at 38");
_Static_assert(sizeof(work_gate_refused) == WORK_GATE_REFUSED_BYTES, "gate_refused is 40 bytes");
_Static_assert(offsetof(work_gate_refused, pub_id) == 16, "gate_refused.pub_id at 16");
_Static_assert(offsetof(work_gate_refused, run_id) == 32, "gate_refused.run_id at 32");
_Static_assert(offsetof(work_gate_refused, step_index) == 36, "gate_refused.step_index at 36");
_Static_assert(offsetof(work_gate_refused, reason) == 38, "gate_refused.reason at 38");
_Static_assert(offsetof(work_gate_refused, reserved) == 39, "gate_refused.reserved at 39");
_Static_assert(sizeof(work_run_ended) == WORK_RUN_ENDED_BYTES, "run_ended is 48 bytes");
_Static_assert(offsetof(work_run_ended, pub_id) == 16, "run_ended.pub_id at 16");
_Static_assert(offsetof(work_run_ended, run_id) == 32, "run_ended.run_id at 32");
_Static_assert(offsetof(work_run_ended, last_step) == 36, "run_ended.last_step at 36");
_Static_assert(offsetof(work_run_ended, result) == 38, "run_ended.result at 38");
_Static_assert(offsetof(work_run_ended, stop_reason) == 39, "run_ended.stop_reason at 39");
_Static_assert(offsetof(work_run_ended, next_action) == 40, "run_ended.next_action at 40");
_Static_assert(offsetof(work_run_ended, reserved) == 41, "run_ended.reserved at 41");
_Static_assert(sizeof(work_rejected) == WORK_REJECTED_BYTES, "rejected is 16 bytes");
_Static_assert(offsetof(work_rejected, reason) == 4, "rejected.reason at 4"); _Static_assert(offsetof(work_rejected, detail) == 6, "rejected.detail at 6");
_Static_assert(offsetof(work_rejected, reserved) == 8, "rejected.reserved at 8"); _Static_assert(sizeof(work_tick) == WORK_TICK_BYTES, "tick is 8 bytes");
_Static_assert(offsetof(work_tick, reserved) == 4, "tick.reserved at 4");

_Static_assert(sizeof(work_typed_content) == WORK_TYPED_CONTENT_BYTES, "typed_content is 40 bytes");
_Static_assert(offsetof(work_typed_content, run_id) == 32, "typed_content.run_id at 32");
_Static_assert(offsetof(work_typed_content, step_index) == 36, "typed_content.step_index at 36");
_Static_assert(offsetof(work_typed_content, reserved) == 38, "typed_content.reserved at 38");
_Static_assert(sizeof(work_field_ref) == WORK_FIELD_REF_BYTES, "field_ref is 40 bytes");
_Static_assert(offsetof(work_field_ref, field_code) == 32, "field_ref.field_code at 32");
_Static_assert(offsetof(work_field_ref, reserved) == 33, "field_ref.reserved at 33");
_Static_assert(sizeof(work_preview_fields) == WORK_PREVIEW_FIELDS_BYTES, "preview_fields is 48 bytes");
_Static_assert(offsetof(work_preview_fields, run_id) == 32, "preview_fields.run_id at 32");
_Static_assert(offsetof(work_preview_fields, step_index) == 36, "preview_fields.step_index at 36");
_Static_assert(offsetof(work_preview_fields, field_count) == 38, "preview_fields.field_count at 38");
_Static_assert(offsetof(work_preview_fields, reserved) == 40, "preview_fields.reserved at 40");
_Static_assert(sizeof(work_preview_asked) == WORK_PREVIEW_ASKED_BYTES, "preview_asked is 80 bytes");
_Static_assert(offsetof(work_preview_asked, field_hash) == 32, "preview_asked.field_hash at 32");
_Static_assert(offsetof(work_preview_asked, run_id) == 64, "preview_asked.run_id at 64");
_Static_assert(offsetof(work_preview_asked, step_index) == 68, "preview_asked.step_index at 68");
_Static_assert(offsetof(work_preview_asked, question_code) == 70, "preview_asked.question_code at 70");
_Static_assert(offsetof(work_preview_asked, field_code) == 71, "preview_asked.field_code at 71");
_Static_assert(offsetof(work_preview_asked, reserved) == 72, "preview_asked.reserved at 72");
_Static_assert(sizeof(work_preview_ended) == WORK_PREVIEW_ENDED_BYTES, "preview_ended is 48 bytes");
_Static_assert(offsetof(work_preview_ended, run_id) == 32, "preview_ended.run_id at 32");
_Static_assert(offsetof(work_preview_ended, step_index) == 36, "preview_ended.step_index at 36");
_Static_assert(offsetof(work_preview_ended, passed) == 38, "preview_ended.passed at 38");
_Static_assert(offsetof(work_preview_ended, stop_reason) == 39, "preview_ended.stop_reason at 39");
_Static_assert(offsetof(work_preview_ended, field_code) == 40, "preview_ended.field_code at 40");
_Static_assert(offsetof(work_preview_ended, fields_checked) == 41, "preview_ended.fields_checked at 41");
_Static_assert(offsetof(work_preview_ended, reserved) == 42, "preview_ended.reserved at 42");
_Static_assert(sizeof(work_gate_result) == WORK_GATE_RESULT_BYTES, "gate_result is 80 bytes");
_Static_assert(offsetof(work_gate_result, pub_id) == 16, "gate_result.pub_id at 16");
_Static_assert(offsetof(work_gate_result, frame_hash) == 32, "gate_result.frame_hash at 32");
_Static_assert(offsetof(work_gate_result, run_id) == 64, "gate_result.run_id at 64");
_Static_assert(offsetof(work_gate_result, step_index) == 68, "gate_result.step_index at 68");
_Static_assert(offsetof(work_gate_result, result) == 70, "gate_result.result at 70");
_Static_assert(offsetof(work_gate_result, refuse_reason) == 71, "gate_result.refuse_reason at 71");
_Static_assert(offsetof(work_gate_result, next_action) == 72, "gate_result.next_action at 72");
_Static_assert(offsetof(work_gate_result, reserved) == 73, "gate_result.reserved at 73");
_Static_assert(sizeof(work_readback_loaded) == WORK_READBACK_LOADED_BYTES, "readback_loaded is 48 bytes");
_Static_assert(offsetof(work_readback_loaded, max_tries) == 32, "readback_loaded.max_tries at 32");
_Static_assert(offsetof(work_readback_loaded, spacing_ticks) == 34, "readback_loaded.spacing_ticks at 34");
_Static_assert(offsetof(work_readback_loaded, step_count) == 36, "readback_loaded.step_count at 36");
_Static_assert(offsetof(work_readback_loaded, address_step) == 38, "readback_loaded.address_step at 38");
_Static_assert(offsetof(work_readback_loaded, reserved) == 40, "readback_loaded.reserved at 40");
_Static_assert(sizeof(work_readback_started) == WORK_READBACK_STARTED_BYTES, "readback_started is 48 bytes");
_Static_assert(offsetof(work_readback_started, pub_id) == 16, "readback_started.pub_id at 16");
_Static_assert(offsetof(work_readback_started, run_id) == 32, "readback_started.run_id at 32");
_Static_assert(offsetof(work_readback_started, try_index) == 36, "readback_started.try_index at 36");
_Static_assert(offsetof(work_readback_started, max_tries) == 38, "readback_started.max_tries at 38");
_Static_assert(offsetof(work_readback_started, trigger) == 40, "readback_started.trigger at 40");
_Static_assert(offsetof(work_readback_started, reserved) == 41, "readback_started.reserved at 41");
_Static_assert(sizeof(work_readback_address) == WORK_READBACK_ADDRESS_BYTES, "readback_address is 16 bytes");
_Static_assert(offsetof(work_readback_address, step_index) == 4, "readback_address.step_index at 4");
_Static_assert(offsetof(work_readback_address, url_bytes) == 6, "readback_address.url_bytes at 6");
_Static_assert(offsetof(work_readback_address, reserved) == 8, "readback_address.reserved at 8");
_Static_assert(sizeof(work_readback_ended) == WORK_READBACK_ENDED_BYTES, "readback_ended is 80 bytes");
_Static_assert(offsetof(work_readback_ended, pub_id) == 16, "readback_ended.pub_id at 16");
_Static_assert(offsetof(work_readback_ended, frame_hash) == 32, "readback_ended.frame_hash at 32");
_Static_assert(offsetof(work_readback_ended, run_id) == 64, "readback_ended.run_id at 64");
_Static_assert(offsetof(work_readback_ended, tries_done) == 68, "readback_ended.tries_done at 68");
_Static_assert(offsetof(work_readback_ended, url_bytes) == 70, "readback_ended.url_bytes at 70");
_Static_assert(offsetof(work_readback_ended, result) == 72, "readback_ended.result at 72");
_Static_assert(offsetof(work_readback_ended, next_action) == 73, "readback_ended.next_action at 73");
_Static_assert(offsetof(work_readback_ended, stop_reason) == 74, "readback_ended.stop_reason at 74");
_Static_assert(offsetof(work_readback_ended, reserved) == 75, "readback_ended.reserved at 75");
_Static_assert(sizeof(work_step_class) == WORK_STEP_CLASS_BYTES, "work_step_class is 1 byte");
_Static_assert(sizeof(work_step_classes_set) == WORK_STEP_CLASSES_SET_BYTES, "step_classes_set is 40 bytes");
_Static_assert(offsetof(work_step_classes_set, step_count) == 32, "step_classes_set.step_count at 32");
_Static_assert(offsetof(work_step_classes_set, reserved) == 34, "step_classes_set.reserved at 34");
_Static_assert(sizeof(work_retention_set) == WORK_RETENTION_SET_BYTES, "retention_set is 16 bytes");
_Static_assert(offsetof(work_retention_set, keep_span_s) == 4, "retention_set.keep_span_s at 4");
_Static_assert(offsetof(work_retention_set, reserved) == 8, "retention_set.reserved at 8");
_Static_assert(sizeof(work_frame_removed) == WORK_FRAME_REMOVED_BYTES, "frame_removed is 56 bytes");
_Static_assert(offsetof(work_frame_removed, removed_time_us) == 32, "frame_removed.removed_time_us at 32");
_Static_assert(offsetof(work_frame_removed, run_id) == 40, "frame_removed.run_id at 40");
_Static_assert(offsetof(work_frame_removed, step_index) == 44, "frame_removed.step_index at 44");
_Static_assert(offsetof(work_frame_removed, retention_class) == 46, "frame_removed.retention_class at 46");
_Static_assert(offsetof(work_frame_removed, reserved) == 47, "frame_removed.reserved at 47");
_Static_assert(sizeof(work_verify_usage) == WORK_VERIFY_USAGE_BYTES, "verify_usage is 48 bytes");
_Static_assert(offsetof(work_verify_usage, run_id) == 32, "verify_usage.run_id at 32");
_Static_assert(offsetof(work_verify_usage, tokens_in) == 36, "verify_usage.tokens_in at 36");
_Static_assert(offsetof(work_verify_usage, tokens_out) == 40, "verify_usage.tokens_out at 40");
_Static_assert(offsetof(work_verify_usage, step_index) == 44, "verify_usage.step_index at 44");
_Static_assert(offsetof(work_verify_usage, question_code) == 46, "verify_usage.question_code at 46");
_Static_assert(offsetof(work_verify_usage, answer_code) == 47, "verify_usage.answer_code at 47");

#endif
