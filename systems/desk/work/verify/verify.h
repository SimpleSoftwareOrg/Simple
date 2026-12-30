#ifndef SYSTEMS_DESK_WORK_VERIFY_VERIFY_H
#define SYSTEMS_DESK_WORK_VERIFY_VERIFY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    VERIFY_GATE_CLOSED = 0,
    VERIFY_GATE_OPEN = 1,
    VERIFY_GATE_REFUSED = 2,
    VERIFY_GATE_WAITS_PERSON = 3,
    VERIFY_GATE_DONE_DRY = 4,
    VERIFY_GATE_USED = 5
};

enum {
    VERIFY_PV_NONE = 0,
    VERIFY_PV_ASKING = 1,
    VERIFY_PV_PASSED = 2,
    VERIFY_PV_FAILED = 3
};

enum {
    VERIFY_RB_IDLE = 0,
    VERIFY_RB_WALKING = 1,
    VERIFY_RB_WAIT_FRAME = 2,
    VERIFY_RB_WAIT_VERIFY = 3,
    VERIFY_RB_WAIT_RETRY = 4,
    VERIFY_RB_LIVE = 5,
    VERIFY_RB_UNKNOWN = 6,
    VERIFY_RB_DEFERRED = 7
};

typedef struct verify_state {
    uint64_t preview_mask;
    uint64_t submit_mask;
    uint32_t run_id;
    uint32_t readback_run_id;
    uint32_t readback_wait_ticks;
    uint32_t verify_timeout_ticks;
    uint32_t verify_wait_ticks;
    uint32_t rb_defer_limit;
    uint32_t wake_s;
    uint16_t step_count;
    uint16_t gate_step;
    uint16_t site_id;
    uint16_t preview_step_index;
    uint16_t pending_step;
    uint16_t readback_step_count;
    uint16_t readback_address_step;
    uint16_t readback_step_index;
    uint16_t readback_tries;
    uint16_t readback_max_tries;
    uint16_t readback_spacing_ticks;
    uint16_t readback_url_len;
    uint16_t preview_field_count;
    uint16_t preview_index;
    uint16_t typed_field_count;
    uint8_t active;
    uint8_t has_playbook;
    uint8_t has_readback;
    uint8_t has_frame;
    uint8_t has_typed_hash;
    uint8_t has_typed_fields;
    uint8_t run_flags;
    uint8_t console_locked;
    uint8_t lock_since_preview;
    uint8_t preview_phase;
    uint8_t preview_passed;
    uint8_t preview_failed_field;
    uint8_t waiting_verify;
    uint8_t pending_qid;
    uint8_t pending_field_code;
    uint8_t gate_state;
    uint8_t gate_open;
    uint8_t gate_opened_once;
    uint8_t gate_decided;
    uint8_t gate_used;
    uint8_t gate_refuse_reason;
    uint8_t readback_started_for_run;
    uint8_t readback_phase;
    uint8_t readback_result;
    uint8_t readback_stop_reason;
    uint8_t readback_trigger;
    uint8_t verify_timeout_set;
    uint8_t verify_wait_fresh;
    uint8_t rb_wait_fresh;
    uint8_t rb_defer_set;
    uint8_t reserved_pad[4];
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t active_job_id[WORK_JOB_ID_BYTES];
    uint8_t active_pub_id[WORK_PUB_ID_BYTES];
    uint8_t content_hash[WORK_HASH_BYTES];
    uint8_t typed_content_hash[WORK_HASH_BYTES];
    uint8_t last_frame_hash[WORK_HASH_BYTES];
    uint8_t preview_frame_hash[WORK_HASH_BYTES];
    uint8_t pending_frame_hash[WORK_HASH_BYTES];
    uint8_t readback_job_id[WORK_JOB_ID_BYTES];
    uint8_t readback_pub_id[WORK_PUB_ID_BYTES];
    uint8_t readback_frame_hash[WORK_HASH_BYTES];
    uint8_t preview_results[WORK_FIELD_MAX + 1];
    uint8_t results_pad[5];
    work_field_ref preview_refs[WORK_PREVIEW_FIELDS_MAX];
    work_typed_field typed_fields[WORK_TYPED_FIELDS_MAX];
    work_step readback_steps[WORK_READBACK_STEPS_MAX];
    char readback_url[WORK_READBACK_URL_MAX];
} verify_state;

__attribute__((warn_unused_result)) uint32_t verify_pack_preview(const work_preview_fields *header, const work_field_ref *refs,
                                                                 unsigned char *buffer, uint32_t buffer_bytes);
__attribute__((warn_unused_result)) uint32_t verify_pack_readback(const work_readback_loaded *header, const work_step *steps,
                                                                  unsigned char *buffer, uint32_t buffer_bytes);

__attribute__((warn_unused_result)) bool verify_is_active(const verify_state *state);
__attribute__((warn_unused_result)) uint32_t verify_active_run_id(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_gate_state(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_gate_refuse_reason(const verify_state *state);
__attribute__((warn_unused_result)) bool verify_gate_opened_once(const verify_state *state);
__attribute__((warn_unused_result)) bool verify_gate_is_open(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_preview_state(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_preview_field_count(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_preview_field_result(const verify_state *state, uint8_t field_code);
__attribute__((warn_unused_result)) uint8_t verify_preview_failed_field(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_readback_state(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_readback_tries(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_readback_max_tries(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_readback_spacing_ticks(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_readback_step(const verify_state *state);
__attribute__((warn_unused_result)) uint8_t verify_readback_result(const verify_state *state);
__attribute__((warn_unused_result)) uint16_t verify_readback_url_len(const verify_state *state);
__attribute__((warn_unused_result)) const char *verify_readback_url(const verify_state *state);
__attribute__((warn_unused_result)) bool verify_console_locked_since_preview(const verify_state *state);
__attribute__((warn_unused_result)) bool verify_has_typed_hash(const verify_state *state);
__attribute__((warn_unused_result)) bool verify_has_typed_fields(const verify_state *state);
__attribute__((warn_unused_result)) uint32_t verify_verify_timeout_limit(const verify_state *state);
__attribute__((warn_unused_result)) uint32_t verify_readback_defer_limit(const verify_state *state);
__attribute__((warn_unused_result)) uint32_t verify_verify_wait_ticks(const verify_state *state);

extern const ev_module verify_module;

#endif
