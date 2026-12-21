#ifndef SYSTEMS_DESK_WORK_RUN_RUN_H
#define SYSTEMS_DESK_WORK_RUN_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    RUN_MAX_STEPS = WORK_STEPS_MAX
};

enum {
    RUN_STATE_IDLE = 0,
    RUN_STATE_RUNNING = 1,
    RUN_STATE_AT_GATE = 2,
    RUN_STATE_WAITING_PERSON = 3,
    RUN_STATE_DONE = 4,
    RUN_STATE_STOPPED = 5,
    RUN_STATE_UNKNOWN = 6,
    RUN_STATE_WAIT_READBACK = 7
};

typedef work_step run_step;

typedef struct run_state {
    uint16_t last_stop_detail;
    uint8_t waiting_readback;
    uint8_t readback_wait_set;
    uint32_t readback_wait_ticks;
    uint32_t verify_timeout_ticks;
    uint32_t verify_wait_ticks;
    uint32_t wake_s;
    uint8_t verify_timeout_set;
    uint8_t verify_asked_pending;
    uint8_t verify_wait_fresh;
    uint8_t step_wait_fresh;
    uint8_t monitor_down;
    uint8_t input_done;
    uint8_t life_pad[2];
    uint32_t run_id;
    uint32_t last_run_id;
    uint32_t wait_budget_ticks;
    uint32_t step_cap;
    uint32_t steps_taken;
    uint32_t step_attempts;
    uint32_t step_wait_ticks;
    uint32_t total_wait_ticks;
    uint16_t step_count;
    uint16_t gate_step;
    uint16_t step_index;
    uint16_t last_step_index;
    uint16_t active_site_id;
    uint8_t active;
    uint8_t run_phase;
    uint8_t step_phase;
    uint8_t has_playbook;
    uint8_t console_locked;
    uint8_t gate_open;
    uint8_t gate_refused_flag;
    uint8_t active_flags;
    uint8_t has_frame;
    uint8_t waiting_verify;
    uint8_t verify_question;
    uint8_t last_result;
    uint8_t last_stop_reason;
    uint8_t last_next_action;
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t active_job_id[WORK_JOB_ID_BYTES];
    uint8_t active_pub_id[WORK_PUB_ID_BYTES];
    uint8_t active_playbook_hash[WORK_HASH_BYTES];
    uint8_t active_content_hash[WORK_HASH_BYTES];
    uint8_t last_frame_hash[WORK_HASH_BYTES];
    uint8_t bound_valid;
    uint8_t bound_has_text_blob;
    uint8_t bound_image_count;
    uint8_t media_dir_len;
    uint16_t bound_field_count;
    uint8_t bound_pad[2];
    uint8_t bound_job_id[WORK_JOB_ID_BYTES];
    uint8_t bound_text_blob_hash[WORK_HASH_BYTES];
    uint8_t bound_image_hashes[WORK_CONTENT_IMAGE_HASHES_BYTES];
    work_content_field bound_fields[WORK_CONTENT_TEXT_FIELDS_MAX];
    char media_dir[WORK_MEDIA_DIR_MAX];
    uint8_t step_mods[RUN_MAX_STEPS];
    run_step steps[RUN_MAX_STEPS];
} run_state;

uint32_t run_pack_playbook(const work_playbook_loaded *header, const run_step *steps,
                           unsigned char *buffer, uint32_t buffer_bytes);
bool run_load_playbook(run_state *state, const work_playbook_loaded *header, const run_step *steps,
                       uint32_t step_count);
uint32_t run_pack_playbook_mods(const work_playbook_mods_set *header, const uint8_t *mods,
                                unsigned char *buffer, uint32_t buffer_bytes);
uint8_t run_step_modifiers(const run_state *state, uint16_t step_index);

bool run_is_active(const run_state *state);
uint32_t run_active_id(const run_state *state);
uint16_t run_current_step(const run_state *state);
uint8_t run_current_phase(const run_state *state);
uint8_t run_current_state(const run_state *state);
uint8_t run_last_result(const run_state *state);
uint8_t run_last_stop_reason(const run_state *state);
uint16_t run_last_stop_detail(const run_state *state);
uint8_t run_last_next_action(const run_state *state);
bool run_waiting_readback(const run_state *state);
uint32_t run_readback_wait_limit(const run_state *state);
uint32_t run_verify_timeout_limit(const run_state *state);
uint32_t run_verify_wait_ticks(const run_state *state);
bool run_monitor_is_down(const run_state *state);
bool run_input_is_done(const run_state *state);
bool run_gate_is_open(const run_state *state);
bool run_console_is_locked(const run_state *state);
uint32_t run_step_attempts(const run_state *state);
uint32_t run_steps_taken(const run_state *state);
uint32_t run_step_wait_ticks(const run_state *state);
uint32_t run_total_wait_ticks(const run_state *state);

extern const ev_module run_module;

#endif
