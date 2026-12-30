#ifndef SYSTEMS_DESK_WORK_RUN_PLAN_RUN_PLAN_H
#define SYSTEMS_DESK_WORK_RUN_PLAN_RUN_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/desk/work/catalog/work_catalog.h"

enum {
    RUN_PLAN_TICK_NONE = 0,
    RUN_PLAN_TICK_HANDLED = 1,
    RUN_PLAN_TICK_STOP = 2
};

typedef struct run_plan_stop {
    uint8_t step_result;
    uint8_t run_result;
    uint8_t stop_reason;
    uint8_t next_action;
} run_plan_stop;

typedef struct run_plan_stop_ctx {
    uint32_t run_id;
    uint16_t site_id;
    uint16_t reserved;
    uint8_t job_id[WORK_JOB_ID_BYTES];
    uint8_t pub_id[WORK_PUB_ID_BYTES];
} run_plan_stop_ctx;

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
    uint8_t page_active;
    uint8_t page_waits;
    uint32_t page_run_id;
    uint16_t page_site_id;
    uint8_t page_wait_reason;
    uint8_t has_page_plan;
    uint8_t page_plan_hash[WORK_HASH_BYTES];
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
    uint8_t step_mods[WORK_STEPS_MAX];
    work_step steps[WORK_STEPS_MAX];
} run_state;

typedef struct run_plan_typed_scan {
    uint16_t indices[WORK_TYPED_FIELDS_MAX];
    uint8_t codes[WORK_TYPED_FIELDS_MAX + 1];
    uint16_t count;
    uint8_t reserved[2];
} run_plan_typed_scan;

__attribute__((warn_unused_result)) bool run_plan_bound_ready(const run_state *state, const uint8_t job_id[WORK_JOB_ID_BYTES],
                                                              uint16_t step_index);
__attribute__((warn_unused_result)) bool run_plan_step_runnable(const run_state *state, uint16_t step_index);
__attribute__((warn_unused_result)) bool run_plan_frame_ready(const run_state *state);
__attribute__((warn_unused_result)) bool run_plan_locate_step(const run_state *state);
__attribute__((warn_unused_result)) bool run_plan_locate_frame_ready(const run_state *state);
__attribute__((warn_unused_result)) bool run_plan_locate_point_ok(uint16_t point_x, uint16_t point_y);
__attribute__((warn_unused_result)) bool run_plan_submit_step(const run_state *state);
__attribute__((warn_unused_result)) bool run_plan_stop_matches(const run_state *state, const work_run_stop_wanted *event);
__attribute__((warn_unused_result)) bool run_plan_bound_type(const run_state *state, uint16_t site_id, uint16_t step_index,
                                                             work_guest_blob_type_wanted *event);
__attribute__((warn_unused_result)) bool run_plan_typed_begin(const run_state *state, run_plan_typed_scan *scan,
                                                              work_typed_content *content, work_typed_fields *header);
__attribute__((warn_unused_result)) bool run_plan_typed_write(const run_state *state, const run_plan_typed_scan *scan,
                                                              unsigned char *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_plan_is_page_plan(const run_state *state, const uint8_t plan_hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) uint16_t run_plan_wanted_problem(const run_state *state, const work_run_wanted *event);
void run_plan_build_started(const run_state *state, const work_run_wanted *event,
                            work_run_started *started);
__attribute__((warn_unused_result)) uint32_t run_plan_readback_wait_limit(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_plan_verify_timeout_limit(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_plan_work_tick_action(const run_state *state, uint32_t delta, run_plan_stop *stop);
__attribute__((warn_unused_result)) uint8_t run_plan_clock_tick_action(const run_state *state, uint32_t step_delta,
                                                                       uint32_t verify_delta, run_plan_stop *stop);
__attribute__((warn_unused_result)) run_plan_stop run_plan_stop_gate(uint8_t flags);
__attribute__((warn_unused_result)) run_plan_stop run_plan_stop_refusal(const run_state *state);
void run_plan_preview_stop(const run_state *state, const work_preview_ended *event,
                           work_run_stop_detail *detail, run_plan_stop *stop);
void run_plan_reject_event(uint32_t run_id, uint16_t reason, uint16_t detail, work_rejected *event);
void run_plan_step_ended_for_stop(const run_plan_stop_ctx *ctx, uint16_t step_index, run_plan_stop spec,
                                  work_step_ended *event);
void run_plan_run_ended_for_stop(const run_plan_stop_ctx *ctx, uint16_t step_index, run_plan_stop spec,
                                 work_run_ended *event);
void run_plan_readback_ended(const run_state *state, const work_readback_ended *event,
                             work_run_ended *run_end);

#endif
