#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_CATALOG_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog_bridge/catalog_bridge.h"
#include "systems/desk/work/catalog/work_club.h"
#include "systems/desk/work/catalog/work_content.h"
#include "systems/desk/work/catalog/work_keys.h"
#include "systems/desk/work/catalog/work_screen.h"

enum {
    WORK_SCOPE = 2, WORK_PLAYBOOK_LOADED = WORK_SCOPE * EV_SCOPE_KINDS + 0, WORK_RUN_WANTED = WORK_SCOPE * EV_SCOPE_KINDS + 1,
    WORK_RUN_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 2, WORK_STEP_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 3,
    WORK_STEP_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 4, WORK_VERIFY_ASKED = WORK_SCOPE * EV_SCOPE_KINDS + 5,
    WORK_VERIFY_ANSWERED = WORK_SCOPE * EV_SCOPE_KINDS + 6, WORK_GATE_OPENED = WORK_SCOPE * EV_SCOPE_KINDS + 7,
    WORK_GATE_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 8, WORK_RUN_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 9, WORK_REJECTED = WORK_SCOPE * EV_SCOPE_KINDS + 10,
    WORK_TICK = WORK_SCOPE * EV_SCOPE_KINDS + 11,
    WORK_TYPED_CONTENT = WORK_SCOPE * EV_SCOPE_KINDS + 12, WORK_PREVIEW_FIELDS = WORK_SCOPE * EV_SCOPE_KINDS + 13,
    WORK_PREVIEW_ASKED = WORK_SCOPE * EV_SCOPE_KINDS + 14, WORK_PREVIEW_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 15,
    WORK_GATE_RESULT = WORK_SCOPE * EV_SCOPE_KINDS + 16, WORK_READBACK_LOADED = WORK_SCOPE * EV_SCOPE_KINDS + 17,
    WORK_READBACK_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 18, WORK_READBACK_ADDRESS = WORK_SCOPE * EV_SCOPE_KINDS + 19,
    WORK_READBACK_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 20, WORK_STEP_CLASSES_SET = WORK_SCOPE * EV_SCOPE_KINDS + 21,
    WORK_RETENTION_SET = WORK_SCOPE * EV_SCOPE_KINDS + 22, WORK_FRAME_REMOVED = WORK_SCOPE * EV_SCOPE_KINDS + 23,
    WORK_VERIFY_USAGE = WORK_SCOPE * EV_SCOPE_KINDS + 24, WORK_SITE_REST_SET = WORK_SCOPE * EV_SCOPE_KINDS + 25,
    WORK_SITE_HOURS_SET = WORK_SCOPE * EV_SCOPE_KINDS + 26, WORK_SITE_CLEARED = WORK_SCOPE * EV_SCOPE_KINDS + 27,
    WORK_SITE_CLEAR_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 28, WORK_PERSON_NEEDED = WORK_SCOPE * EV_SCOPE_KINDS + 29,
    WORK_SITE_START_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 30,
    WORK_SITE_ENABLED_SET = WORK_SCOPE * EV_SCOPE_KINDS + 73,
    WORK_SITE_RESTED = WORK_SCOPE * EV_SCOPE_KINDS + 74
};

enum {
    WORK_ENTRIES = 84, WORK_STEPS_MAX = 64, WORK_STEP_INDEX_MAX = 63, WORK_NAME_BYTES = 32, WORK_JOB_ID_BYTES = 16,
    WORK_PUB_ID_BYTES = 16, WORK_HASH_BYTES = 32, WORK_STEP_BYTES = 120, WORK_PLAYBOOK_TAIL_MAX = 7680,
    WORK_PREVIEW_FIELDS_MAX = 12, WORK_FIELD_REF_BYTES = 40, WORK_PREVIEW_TAIL_MAX = 480,
    WORK_READBACK_STEPS_MAX = 16, WORK_READBACK_TAIL_MAX = 1920, WORK_READBACK_URL_MAX = 512,
    WORK_READBACK_TRIES_DEFAULT = 3, WORK_READBACK_SPACING_DEFAULT = 60, WORK_READBACK_TRIES_MAX = 16, WORK_READBACK_SPACING_MAX = 3600,
    WORK_STEP_CLASS_BYTES = 1, WORK_STEP_CLASSES_TAIL_MAX = 64, WORK_RETENTION_KEEP = 1, WORK_RETENTION_SHORT = 2, WORK_RETENTION_MAX = 2,
    WORK_SHORT_SPAN_DEFAULT_S = 86400, WORK_SHORT_SPAN_MIN_S = 3600, WORK_SHORT_SPAN_MAX_S = 2592000,
    WORK_KEEP_SPAN_DEFAULT_S = 7776000, WORK_KEEP_SPAN_MIN_S = 604800, WORK_KEEP_SPAN_MAX_S = 63072000,
    WORK_WARN_REST_DEFAULT_S = 86400, WORK_WARN_REST_MIN_S = 3600, WORK_WARN_REST_MAX_S = 2592000,
    WORK_WARN_REST_WINDOW_S = 604800, WORK_REST_CAP_MINUTES = 43200,
    WORK_OTHER_REST_DEFAULT_S = 0, WORK_OTHER_REST_MAX_S = 2592000, WORK_RUN_GAP_DEFAULT_S = 1800, WORK_RUN_GAP_MAX_S = 86400,
    WORK_UTC_MIN_MAX = 1439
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
    WORK_SITE_REST_SET_BYTES = 24, WORK_SITE_HOURS_SET_BYTES = 16, WORK_SITE_CLEARED_BYTES = 48,
    WORK_SITE_CLEAR_REFUSED_BYTES = 48, WORK_PERSON_NEEDED_BYTES = 48, WORK_SITE_START_REFUSED_BYTES = 56,
    WORK_SITE_ENABLED_SET_BYTES = 48, WORK_SITE_RESTED_BYTES = 56
};

enum {
    WORK_STOP_NONE = 0, WORK_STOP_LANDMARK_FAILED = 1, WORK_STOP_UNEXPECTED_SCREEN = 2,
    WORK_STOP_PREVIEW_DIFFERS = 3, WORK_STOP_CAP_REACHED = 4, WORK_STOP_PERSON_AT_CONSOLE = 5,
    WORK_STOP_VERIFIER_UNAVAILABLE = 6, WORK_STOP_SUBMIT_GATE_CLOSED = 7,
    WORK_STOP_MONITOR_DOWN = 8, WORK_STOP_VM_GONE = 9, WORK_STOP_VERIFIER_REFUSED = 10, WORK_STOP_MAX = 10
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
    WORK_PHASE_NONE = 0, WORK_PHASE_ACT = 1, WORK_PHASE_CAPTURE = 2, WORK_PHASE_CHECK = 3, WORK_PHASE_MAX = 3
};

enum {
    WORK_STEP_FLAG_NONE = 0, WORK_STEP_FLAG_SUBMIT = 1, WORK_STEP_FLAG_PREVIEW = 2, WORK_STEP_FLAG_LANDMARK = 4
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
    WORK_REJECT_BAD_ANSWER = 7, WORK_REJECT_NO_RUN = 8, WORK_REJECT_CONSOLE_LOCKED = 9, WORK_REJECT_MAX = 9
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

enum {
    WORK_START_ALLOWED = 0, WORK_START_WAITS_PERSON = 1, WORK_START_RESTING = 2,
    WORK_START_OUTSIDE_HOURS = 3, WORK_START_TOO_SOON = 4, WORK_START_OTHER_ACTIVE = 5,
    WORK_START_DISABLED = 6, WORK_START_REFUSE_MAX = 6,
    WORK_CLEAR_REFUSE_UNKNOWN_SITE = 1, WORK_CLEAR_REFUSE_NOTHING_OPEN = 2,
    WORK_CLEAR_REFUSE_BAD_PERSON = 3, WORK_CLEAR_REFUSE_BAD_REASON = 4, WORK_CLEAR_REFUSE_MAX = 4
};

typedef struct work_site_rest_set {
    uint32_t warning_rest_s; uint32_t other_rest_s; uint32_t run_gap_s; uint8_t reserved[12];
} work_site_rest_set;

typedef struct work_site_hours_set {
    uint16_t start_min_utc; uint16_t end_min_utc; uint8_t enabled; uint8_t reserved[11];
} work_site_hours_set;

typedef struct work_site_cleared {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t cleared_time_us; uint32_t person_id; uint8_t stop_reason; uint8_t reserved[3];
} work_site_cleared;

typedef struct work_site_clear_refused {
    uint8_t site_key[WORK_HASH_BYTES]; uint32_t person_id; uint8_t reason; uint8_t stop_reason; uint8_t reserved[10];
} work_site_clear_refused;

typedef struct work_person_needed {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t rest_until_us; uint32_t run_id; uint8_t stop_reason; uint8_t reserved[3];
} work_person_needed;

typedef struct work_site_start_refused {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t until_us; uint32_t run_id; uint8_t reason; uint8_t stop_reason; uint8_t reserved[10];
} work_site_start_refused;

typedef struct work_site_enabled_set {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t changed_time_us; uint32_t person_id; uint8_t enabled; uint8_t reserved[3];
} work_site_enabled_set;

typedef struct work_site_rested {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t rest_until_us; int64_t requested_time_us; uint32_t person_id; uint8_t reserved[4];
} work_site_rested;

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

extern const ev_entry work_playbook_loaded_entry;
extern const ev_entry work_run_wanted_entry; extern const ev_entry work_run_started_entry;
extern const ev_entry work_step_started_entry; extern const ev_entry work_step_ended_entry;
extern const ev_entry work_verify_asked_entry; extern const ev_entry work_verify_answered_entry;
extern const ev_entry work_gate_opened_entry;
extern const ev_entry work_gate_refused_entry;
extern const ev_entry work_run_ended_entry;
extern const ev_entry work_tick_entry; extern const ev_entry work_rejected_entry;
extern const ev_entry work_typed_content_entry;
extern const ev_entry work_preview_fields_entry;
extern const ev_entry work_preview_asked_entry;
extern const ev_entry work_preview_ended_entry;
extern const ev_entry work_gate_result_entry;
extern const ev_entry work_readback_loaded_entry;
extern const ev_entry work_readback_started_entry;
extern const ev_entry work_readback_address_entry;
extern const ev_entry work_readback_ended_entry;
extern const ev_entry work_step_classes_set_entry;
extern const ev_entry work_retention_set_entry;
extern const ev_entry work_frame_removed_entry;
extern const ev_entry work_verify_usage_entry;
extern const ev_entry work_site_rest_set_entry;
extern const ev_entry work_site_hours_set_entry;
extern const ev_entry work_site_cleared_entry;
extern const ev_entry work_site_clear_refused_entry;
extern const ev_entry work_person_needed_entry;
extern const ev_entry work_site_start_refused_entry;
extern const ev_entry work_site_enabled_set_entry;
extern const ev_entry work_site_rested_entry;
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
extern const ev_entry work_guest_landmark_wanted_entry;
extern const ev_entry work_guest_landmark_checked_entry;
extern const ev_entry work_site_start_allowed_entry;
extern const ev_entry work_typed_fields_entry;
extern const ev_entry work_run_stop_detail_entry;
extern const ev_entry work_verify_replied_entry;
extern const ev_entry work_verify_timeout_set_entry;
extern const ev_catalog work_catalog;

#endif
