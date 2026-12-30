#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static void t_actions_per_run_cap_stops_until_new_run(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(2, 5, 5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 10), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_click(200, 200, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(9));
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_click(200, 200, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
}

static void t_runs_per_day_cap_stops_until_next_day(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(5, 1, 5), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK(test, bench_out_refused(10));
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(10));
    input_bench_set_time(bench_base_time_us + bench_day_us);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_click(100, 100, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
}

static void t_submits_per_site_per_day_cap_is_per_site(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(10, 5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(11));
    CHECK_EQ_I64(test, bench_click_site(100, 100, 8, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
    input_bench_set_time(bench_base_time_us + bench_day_us);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
}

static void t_site_table_full_refuses_extra_site(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(100, 10, 5), EVTEST_OK);
    for (uint16_t site = 1; site <= 32; site++) {
        CHECK_EQ_I64(test, bench_click_site(10, 10, site, 1), EVTEST_OK);
        CHECK(test, bench_drain_sent(NULL));
    }
    CHECK_EQ_I64(test, bench_click_site(10, 10, 33, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(12));
    CHECK_EQ_I64(test, bench_move(10, 10, 33), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
}

static void t_input_move_counts_as_action_not_submit(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(3, 5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_start_run(1, 7), EVTEST_OK);
    CHECK_EQ_I64(test, bench_move(100, 100, 7), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
    CHECK_EQ_U64(test, bench_state()->site_count, 0);
    CHECK_EQ_I64(test, bench_click_site(100, 100, 7, 1), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 2);
    CHECK_EQ_U64(test, bench_state()->site_count, 1);
    CHECK_EQ_I64(test, bench_move(200, 200, 7), EVTEST_OK);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 3);
    CHECK_EQ_I64(test, bench_move(300, 300, 7), EVTEST_OK);
    CHECK(test, bench_out_refused(9));
}

CTEST_SUITE("input_caps",
            {"actions_per_run_cap_stops_until_new_run", t_actions_per_run_cap_stops_until_new_run},
            {"runs_per_day_cap_stops_until_next_day", t_runs_per_day_cap_stops_until_next_day},
            {"submits_per_site_per_day_cap_is_per_site", t_submits_per_site_per_day_cap_is_per_site},
            {"site_table_full_refuses_extra_site", t_site_table_full_refuses_extra_site},
            {"input_move_counts_as_action_not_submit", t_input_move_counts_as_action_not_submit})
