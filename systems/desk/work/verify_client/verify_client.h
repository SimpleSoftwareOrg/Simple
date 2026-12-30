#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_VERIFY_CLIENT_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_VERIFY_CLIENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    VERIFY_CLIENT_SERVICE = 3,
    VERIFY_CLIENT_OPERATION = 1,
    VERIFY_CLIENT_QUEUE = 8,
    VERIFY_CLIENT_LANDMARK_PLAYBOOKS = 8,
    VERIFY_CLIENT_BUDGET_MS = 5000,
    VERIFY_CLIENT_FRAME_MAX = 1048576,
    VERIFY_CLIENT_FIELD_MAX = 8192,
    VERIFY_CLIENT_ANSWER_BODY_MAX = 65536,
    VERIFY_CLIENT_QUESTION_MAX = 4096,
    VERIFY_CLIENT_BUILD_SCRATCH = 8192,
    VERIFY_CLIENT_TAIL_MAX = 8192,
    VERIFY_CLIENT_SCRATCH_BYTES = 20736,
    VERIFY_CLIENT_TIMEOUT_DEFAULT = 5,
    VERIFY_CLIENT_TIMEOUT_MIN = 1,
    VERIFY_CLIENT_TIMEOUT_MAX = 60
};

typedef struct verify_client_arg {
    uint32_t frame_bytes;
    uint32_t field_bytes;
    uint8_t reserved[48];
} verify_client_arg;

typedef struct verify_client_blob_ref {
    uint8_t hash[WORK_HASH_BYTES];
    uint32_t bytes;
    uint32_t reserved;
} verify_client_blob_ref;

typedef struct verify_client_question {
    uint8_t question_code;
    uint8_t question_kind;
    uint8_t field_code;
    uint8_t reserved;
    core_str_t prefix;
    core_str_t suffix;
} verify_client_question;

typedef struct verify_client_build_input {
    uint64_t starts;
    uint64_t go_seq;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t budget_ms;
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    const verify_client_question *question;
    const verify_client_blob_ref *frame;
    const verify_client_blob_ref *field;
    core_str_t secret_name;
} verify_client_build_input;

typedef struct verify_client_build_output {
    outcall_request_blobs fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
    uint32_t reserved;
} verify_client_build_output;

typedef struct verify_client_parse_input {
    core_str_t body;
    unsigned char *scratch;
    uint32_t scratch_bytes;
    uint16_t http_status;
    uint16_t reserved;
} verify_client_parse_input;

typedef struct verify_client_parse_output {
    core_str_t reply;
    uint32_t tokens_in;
    uint32_t tokens_out;
    uint8_t refused;
    uint8_t reserved[3];
} verify_client_parse_output;

typedef struct verify_client_codec {
    bool (*build_request)(const verify_client_build_input *input,
                          unsigned char *scratch, uint32_t scratch_bytes,
                          verify_client_build_output *out);
    bool (*parse_answer)(const verify_client_parse_input *input,
                         verify_client_parse_output *out);
} verify_client_codec;

typedef struct verify_client_item {
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint8_t field_hash[WORK_HASH_BYTES];
    uint64_t go_seq;
    uint32_t frame_bytes;
    uint32_t field_bytes;
    uint32_t run_id;
    uint32_t call;
    uint32_t wait_ticks;
    uint16_t step_index;
    uint8_t question_code;
    uint8_t question_kind;
    uint8_t field_code;
    uint8_t wait_fresh;
    uint8_t expired;
    uint8_t used;
    uint8_t answered;
    uint8_t label_len;
    char label[WORK_CONTROL_LABEL_BYTES];
    uint8_t reserved[2];
} verify_client_item;

enum {
    VERIFY_CLIENT_JUDGE_NOBODY = 0,
    VERIFY_CLIENT_JUDGE_MODEL = 1,
    VERIFY_CLIENT_JUDGE_PICTURE = 2
};

typedef struct verify_client_pending {
    uint64_t request_num;
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint32_t frame_bytes;
    uint32_t run_id;
    uint16_t step_index;
    uint16_t record_pos;
    uint8_t question_code;
    uint8_t question_kind;
    uint8_t active;
    uint8_t screen_step_index;
    uint16_t point_x;
    uint16_t point_y;
    uint8_t control;
    uint8_t label_len;
    char label[WORK_CONTROL_LABEL_BYTES];
    uint8_t refused;
    uint8_t reserved;
} verify_client_pending;

typedef struct verify_client_run {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint32_t run_id;
    uint32_t local_asked;
    uint32_t local_matched;
    uint32_t local_model;
    uint32_t local_no;
    uint8_t valid;
    uint8_t reserved[3];
} verify_client_run;

typedef struct verify_client_checks {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    work_screen_check records[WORK_SCREEN_CHECKS_MAX];
    work_screen_check candidate[WORK_SCREEN_CHECKS_MAX];
    uint32_t invalid_count;
    uint16_t count;
    uint8_t valid;
    uint8_t reserved[1];
} verify_client_checks;

typedef struct verify_client_controls {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    work_control_check records[WORK_CONTROL_CHECKS_MAX];
    unsigned char candidate[WORK_CONTROL_CHECKS_LOADED_BYTES + WORK_CONTROL_CHECKS_TAIL_MAX];
    uint32_t invalid_count;
    uint16_t count;
    uint8_t valid;
    uint8_t reserved;
} verify_client_controls;

typedef struct verify_client_frame {
    uint8_t hash[WORK_HASH_BYTES];
    uint32_t bytes;
    uint8_t valid;
    uint8_t reserved[3];
} verify_client_frame;

typedef struct verify_client_landmark_playbook {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint16_t step_index;
    uint8_t used;
    uint8_t has_step;
    uint8_t reserved[4];
} verify_client_landmark_playbook;

typedef struct verify_client_landmark_request {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t open;
    uint8_t reserved[7];
} verify_client_landmark_request;

typedef struct verify_client_landmark {
    verify_client_landmark_playbook playbooks[VERIFY_CLIENT_LANDMARK_PLAYBOOKS];
    verify_client_landmark_request request;
    uint32_t wait_ticks;
    uint8_t cursor;
    uint8_t wait_active;
    uint8_t wait_fresh;
    uint8_t reserved[1];
} verify_client_landmark;

typedef struct verify_client_state {
    const verify_client_codec *codec;
    verify_client_item items[VERIFY_CLIENT_QUEUE];
    uint32_t next_call;
    uint32_t timeout_ticks;
    uint32_t reserved_tick;
    uint8_t timeout_set;
    uint8_t reserved[3];
    uint64_t frame_request_num;
    verify_client_pending pending;
    verify_client_run run;
    verify_client_checks checks;
    verify_client_controls controls;
    verify_client_frame frame;
    verify_client_landmark landmark;
} verify_client_state;

_Static_assert(sizeof(verify_client_arg) == OUTCALL_ARG_BYTES, "verify_client_arg is 56 bytes");
_Static_assert(sizeof(verify_client_item) == 168, "verify_client_item is 168 bytes");
_Static_assert(sizeof(verify_client_pending) == 128, "verify_client_pending is 128 bytes");
_Static_assert(sizeof(verify_client_run) == 56, "verify_client_run is 56 bytes");
_Static_assert(sizeof(verify_client_checks) == 12328, "verify_client_checks is 12328 bytes");
_Static_assert(sizeof(verify_client_controls) == 14416, "verify_client_controls is 14416 bytes");
_Static_assert(sizeof(verify_client_frame) == 40, "verify_client_frame is 40 bytes");
_Static_assert(sizeof(verify_client_landmark_playbook) == 40, "verify_client_landmark_playbook is 40 bytes");
_Static_assert(sizeof(verify_client_landmark_request) == 40, "verify_client_landmark_request is 40 bytes");
_Static_assert(sizeof(verify_client_landmark) == 368, "verify_client_landmark is 368 bytes");
_Static_assert(sizeof(verify_client_state) == 28712, "verify_client_state is 28712 bytes");
_Static_assert(sizeof(verify_client_state) <= EV_MAX_STATE_BYTES, "verify_client_state fits EV_MAX_STATE_BYTES");

__attribute__((warn_unused_result)) const verify_client_state *verify_client_read_state(const ev_view *view);
__attribute__((warn_unused_result)) uint32_t verify_client_local_asked(const verify_client_state *state);
__attribute__((warn_unused_result)) uint32_t verify_client_local_matched(const verify_client_state *state);
__attribute__((warn_unused_result)) uint32_t verify_client_local_model(const verify_client_state *state);
__attribute__((warn_unused_result)) uint32_t verify_client_local_no(const verify_client_state *state);
__attribute__((warn_unused_result)) uint32_t verify_client_local_run_id(const verify_client_state *state);
__attribute__((warn_unused_result)) bool verify_client_checks_loaded(const verify_client_state *state,
                                                                     uint8_t out_playbook_hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool verify_client_landmark_step(const work_playbook_loaded *event, ev_bytes steps, uint16_t *out_step);
__attribute__((warn_unused_result)) uint8_t verify_client_landmark_judge(const verify_client_state *state, const uint8_t playbook_hash[WORK_HASH_BYTES]);
extern const ev_module verify_client_module;

#endif
