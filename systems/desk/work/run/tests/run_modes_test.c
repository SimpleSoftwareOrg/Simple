#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void t_second_run_wanted_is_refused_busy(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_active_id(run_bench_state()), 1);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(1));
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_active_id(run_bench_state()), 1);
}

static void t_prepare_only_ends_waiting_for_person(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_TYPE, 0, 10);
    memcpy(steps[0].text_ref, "title", 5);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(WORK_RUN_FLAG_PREPARE_ONLY, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_TYPE));
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK(test, run_bench_out_ended(4, 0, 2));
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 3);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 4);
}

static void t_dry_run_skips_submit_and_finishes_done(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_KEY, 0, 10);
    steps[0].key_code = GUEST_KEY_ENTER;
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(WORK_RUN_FLAG_DRY_RUN, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_KEY));
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(2, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK(test, run_bench_out_ended(1, 0, 0));
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 4);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 1);
}

static void t_open_gate_allows_submit_and_completes_run(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK(test, run_gate_is_open(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 1), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK(test, run_waiting_readback(run_bench_state()));
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 7);
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_LIVE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    CHECK(test, run_bench_out_ended(1, 0, 0));
    CHECK(test, !run_is_active(run_bench_state()));
}

static void t_readback_unknown_ends_run_unknown(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_UNKNOWN, WORK_STOP_NONE, WORK_NEXT_PERSON), EVTEST_OK);
    CHECK(test, run_bench_out_ended(3, 0, 2));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 3);
}

static void t_verify_replied_ignores_other_question_kinds(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_PREVIEW, WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_READBACK, WORK_VERIFY_ABSENT, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_STEP, WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(1, 0, 0));
}

static void t_gate_refused_closes_opened_gate(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_refuse(1, 1, WORK_GATE_REFUSE_PREVIEW), EVTEST_OK);
    CHECK(test, !run_gate_is_open(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 7, 2));
}

static void t_run_wanted_rejects_bad_hash_flags_and_missing_playbook(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(2));
    CHECK_EQ_I64(test, run_bench_want(4, 17), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(5));
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 99), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(3));
}

static void t_direct_load_playbook_stores_steps(ctest_t *test) {
    static run_state local;
    work_playbook_loaded header = {0};
    run_step step;
    memset(&local, 0, sizeof local);
    run_bench_make_step(&step, WORK_STEP_MOVE, 0, 5);
    header.step_count = 1;
    header.gate_step = 0;
    CHECK(test, run_load_playbook(&local, &header, &step, 1));
    CHECK_EQ_U64(test, local.has_playbook, 1);
    CHECK_EQ_U64(test, local.step_count, 1);
    CHECK(test, !run_load_playbook(&local, &header, &step, 65));
}

static void t_run_wanted_rejects_corrupt_stored_playbook(ctest_t *test) {
    static run_state preset;
    work_site_start_allowed event = {0};
    memset(&preset, 0, sizeof preset);
    preset.has_playbook = 1;
    preset.step_count = 1;
    CHECK(test, run_bench_open());
    CHECK(test, run_bench_preset(&preset));
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_SITE_START_ALLOWED, &event, sizeof event), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK(test, !run_is_active(run_bench_state()));
}

static void run_enter_wait_readback(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 1), EVTEST_OK);
    CHECK(test, run_waiting_readback(run_bench_state()));
}

static void t_readback_wait_defaults_and_expires_unknown(ctest_t *test) {
    run_enter_wait_readback(test);
    CHECK_EQ_U64(test, run_readback_wait_limit(run_bench_state()), 600);
    CHECK_EQ_I64(test, run_bench_tick(599), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK(test, run_waiting_readback(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK(test, run_bench_out_ended(3, 4, 2));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_LIVE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
}

static void t_readback_wait_setting_bounds_and_custom_limit(ctest_t *test) {
    work_readback_wait_set bad_low = {.wait_ticks = 0u};
    work_readback_wait_set bad_high = {.wait_ticks = 86401u};
    work_readback_wait_set good = {.wait_ticks = 5u};
    run_enter_wait_readback(test);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_READBACK_WAIT_SET, &bad_low, sizeof bad_low), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(WORK_REJECT_BAD_STEP));
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_READBACK_WAIT_SET, &bad_high, sizeof bad_high), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(WORK_REJECT_BAD_STEP));
    CHECK_EQ_U64(test, run_readback_wait_limit(run_bench_state()), 600);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_READBACK_WAIT_SET, &good, sizeof good), EVTEST_OK);
    CHECK_EQ_U64(test, run_readback_wait_limit(run_bench_state()), 5);
    CHECK_EQ_I64(test, run_bench_tick(4), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(3, 4, 2));
}

static void t_stop_wanted_stops_before_and_at_submit(ctest_t *test) {
    work_run_stop_wanted stop = {.run_id = 1u, .reason = WORK_STOP_REQ_LEASE_LOST};
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    stop.job_id[0] = 0xAAu;
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_RUN_STOP_WANTED, &stop, sizeof stop), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    memset(stop.job_id, 0, sizeof stop.job_id);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_RUN_STOP_WANTED, &stop, sizeof stop), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 0, 0));
    run_enter_wait_readback(test);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_RUN_STOP_WANTED, &stop, sizeof stop), EVTEST_OK);
    CHECK(test, run_bench_out_ended(3, 0, 2));
}

static void t_stop_for_a_post_not_sendable_stops_only_before_the_click(ctest_t *test) {
    work_run_stop_wanted stop = {.run_id = 1u, .reason = WORK_STOP_REQ_NOT_SENDABLE};
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_RUN_STOP_WANTED, &stop, sizeof stop), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 0, 0));
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    run_enter_wait_readback(test);
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_RUN_STOP_WANTED, &stop, sizeof stop), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK(test, run_waiting_readback(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_LIVE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    CHECK(test, run_bench_out_ended(1, 0, 0));
}

static void t_run_move_emits_move_wanted_not_click(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_MOVE, 0, 10);
    step.pos_x = 400;
    step.pos_y = 300;
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_MOVE));
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
}

static void t_run_key_zero_and_submit_flag_stay_safe(ctest_t *test) {
    run_step step;
    guest_input_key_wanted key_ev;
    run_bench_make_step(&step, WORK_STEP_KEY, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_KEY));
    for (uint32_t idx = 0u; idx < run_bench_outputs(); idx++) {
        if (run_bench_out_kind(idx) == RUN_BENCH_FOREIGN_KEY) memcpy(&key_ev, run_bench_out_payload(idx), sizeof key_ev);
    }
    CHECK_EQ_U64(test, key_ev.key_code, 0);
    CHECK_EQ_U64(test, key_ev.flags, 0);
    run_bench_make_step(&step, WORK_STEP_KEY, WORK_STEP_FLAG_SUBMIT, 10);
    step.key_code = GUEST_KEY_ENTER;
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_KEY));
    CHECK(test, run_bench_out_ended(2, 7, 2));
}

static void t_run_type_and_upload_reject_unlisted_refs(ctest_t *test) {
    run_step step;
    guest_input_type_wanted typed;
    run_bench_make_step(&step, WORK_STEP_TYPE, 0, 10);
    memcpy(step.text_ref, "free text", 9);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_TYPE));
    for (uint32_t idx = 0u; idx < run_bench_outputs(); idx++) {
        if (run_bench_out_kind(idx) == RUN_BENCH_FOREIGN_TYPE) memcpy(&typed, run_bench_out_payload(idx), sizeof typed);
    }
    CHECK_EQ_U64(test, typed.text_bytes, 0);
    run_bench_make_step(&step, WORK_STEP_UPLOAD, 0, 10);
    memcpy(step.text_ref, "/tmp/bad.png", 12);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_TYPE));
    for (uint32_t idx = 0u; idx < run_bench_outputs(); idx++) {
        if (run_bench_out_kind(idx) == RUN_BENCH_FOREIGN_TYPE) memcpy(&typed, run_bench_out_payload(idx), sizeof typed);
    }
    CHECK_EQ_U64(test, typed.text_bytes, 0);
}

CTEST_SUITE("run_modes",
            {"second_run_wanted_is_refused_busy", t_second_run_wanted_is_refused_busy},
            {"prepare_only_ends_waiting_for_person", t_prepare_only_ends_waiting_for_person},
            {"dry_run_skips_submit_and_finishes_done", t_dry_run_skips_submit_and_finishes_done},
            {"open_gate_allows_submit_and_completes_run", t_open_gate_allows_submit_and_completes_run},
            {"gate_refused_closes_opened_gate", t_gate_refused_closes_opened_gate},
            {"run_wanted_rejects_bad_hash_flags_and_missing_playbook",
             t_run_wanted_rejects_bad_hash_flags_and_missing_playbook},
            {"direct_load_playbook_stores_steps", t_direct_load_playbook_stores_steps},
            {"run_wanted_rejects_corrupt_stored_playbook", t_run_wanted_rejects_corrupt_stored_playbook},
            {"readback_unknown_ends_run_unknown", t_readback_unknown_ends_run_unknown},
            {"verify_replied_ignores_other_question_kinds", t_verify_replied_ignores_other_question_kinds},
            {"readback_wait_defaults_and_expires_unknown", t_readback_wait_defaults_and_expires_unknown},
            {"readback_wait_setting_bounds_and_custom_limit", t_readback_wait_setting_bounds_and_custom_limit},
            {"stop_wanted_stops_before_and_at_submit", t_stop_wanted_stops_before_and_at_submit},
            {"stop_for_a_post_not_sendable_stops_only_before_the_click",
             t_stop_for_a_post_not_sendable_stops_only_before_the_click},
            {"run_move_emits_move_wanted_not_click", t_run_move_emits_move_wanted_not_click},
            {"run_key_zero_and_submit_flag_stay_safe", t_run_key_zero_and_submit_flag_stay_safe},
            {"run_type_and_upload_reject_unlisted_refs", t_run_type_and_upload_reject_unlisted_refs})
