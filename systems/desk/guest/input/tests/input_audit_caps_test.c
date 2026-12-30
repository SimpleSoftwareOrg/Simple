#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static input_state audit_saved;

static void input_audit_caps_refused_unchanged(ctest_t *test, uint16_t reason, uint16_t detail) {
    CHECK(test, input_audit_single_refused(reason, detail));
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_caps_actions_at_value_and_one_past(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(13), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(2, 5, 5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_move(200, 200, 10), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 2);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 10), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 9, 2);
    CHECK_EQ_I64(test, bench_move(300, 300, 10), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 9, 2);
}

static void input_audit_caps_actions_zero_refuses_first(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(0, 5, 5), EVTEST_OK);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_move(100, 100, 1), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 9, 0);
}

static void input_audit_caps_runs_at_value_and_one_past(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(100, 2, 5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_state()->runs_today, 2);
    CHECK_EQ_I64(test, bench_start_run(3, 10), EVTEST_OK);
    CHECK(test, input_audit_single_refused(10, 2));
    CHECK_EQ_U64(test, bench_state()->runs_today, 2);
    CHECK_EQ_U64(test, bench_state()->run_blocked, 1);
    CHECK_EQ_U64(test, bench_state()->current_run_id, 2);
}

static void input_audit_caps_runs_block_intents_until_next_day(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(100, 1, 5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK(test, input_audit_single_refused(10, 1));
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 10, 1);
    input_bench_set_time(bench_base_time_us + bench_day_us);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_state()->runs_today, 1);
    CHECK_EQ_U64(test, bench_state()->run_blocked, 0);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
}

static void input_audit_caps_runs_lowered_refuses_intents(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(3, 10), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->runs_today, 3);
    CHECK_EQ_I64(test, bench_set_caps(100, 1, 5), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->runs_today, 3);
    CHECK_EQ_U64(test, bench_state()->run_blocked, 0);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 10, 1);
}

static void input_audit_caps_submits_at_value_and_one_past(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(13), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(10, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->site_count, 1);
    CHECK_EQ_U64(test, bench_state()->sites[0].site_id, 7);
    CHECK_EQ_U64(test, bench_state()->sites[0].submits, 2);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 11, 7);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 8, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->site_count, 2);
    CHECK_EQ_U64(test, bench_state()->sites[1].site_id, 8);
    CHECK_EQ_U64(test, bench_state()->sites[1].submits, 1);
}

static void input_audit_caps_key_submit_counts_against_submits(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(13), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(10, 5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 1, 9), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->sites[0].site_id, 9);
    CHECK_EQ_U64(test, bench_state()->sites[0].submits, 1);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 1, 9), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 11, 9);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 9, 1), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 11, 9);
}

static void input_audit_caps_sites_at_value_and_one_past(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(13), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(100, 10, 5), EVTEST_OK);
    for (uint16_t site = 1; site <= 32; site++) {
        CHECK_EQ_I64(test, bench_click_site(10, 10, site, 1), EVTEST_OK);
        CHECK(test, bench_drain_sent(NULL));
    }
    CHECK_EQ_U64(test, bench_state()->site_count, 32);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click_site(10, 10, 33, 1), EVTEST_OK);
    input_audit_caps_refused_unchanged(test, 12, 33);
    CHECK_EQ_I64(test, bench_click_site(10, 10, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->site_count, 32);
    CHECK_EQ_U64(test, bench_state()->sites[0].submits, 2);
}

CTEST_SUITE("input_audit_caps",
            {"actions_at_value_and_one_past", input_audit_caps_actions_at_value_and_one_past},
            {"actions_zero_refuses_first", input_audit_caps_actions_zero_refuses_first},
            {"runs_at_value_and_one_past", input_audit_caps_runs_at_value_and_one_past},
            {"runs_block_intents_until_next_day", input_audit_caps_runs_block_intents_until_next_day},
            {"runs_lowered_refuses_intents", input_audit_caps_runs_lowered_refuses_intents},
            {"submits_at_value_and_one_past", input_audit_caps_submits_at_value_and_one_past},
            {"key_submit_counts_against_submits", input_audit_caps_key_submit_counts_against_submits},
            {"sites_at_value_and_one_past", input_audit_caps_sites_at_value_and_one_past})
