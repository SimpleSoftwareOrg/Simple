#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetsweep.h"

enum { GRACE_MS = 120000, WAIT_MOST_MS = 90000, TURNS_MS = 2000 };

static void check_found(ctest_t *test, fleetsweep_plant plant, uint64_t seed, fleetsweep_check check) {
    static fleetsweep_plan plan;
    static fleetsweep_result result;
    fleetsweep_plan_make(&plan, seed);
    fleetsweep_run(&plan, plant, &result);
    CHECK(test, fleetsweep_found(&result, check));
    fleetsweep_run(&plan, FLEETSWEEP_NO_PLANT, &result);
    CHECK_EQ_U64(test, result.broken, 0);
}

static void t_a_box_that_starts_before_its_record_is_synced(ctest_t *test) {
    check_found(test, FLEETSWEEP_EARLY_START, 38, FLEETSWEEP_ONE_START);
}

static void t_the_list_of_closed_keys_deleted_at_a_restart(ctest_t *test) {
    check_found(test, FLEETSWEEP_CLOSED_LOST, 55, FLEETSWEEP_ONE_START);
}

static void t_a_forged_forget_and_a_head_that_never_stored_the_end(ctest_t *test) {
    check_found(test, FLEETSWEEP_FORGED_FORGET, 3, FLEETSWEEP_KEPT_END);
}

static void t_the_last_group_cut_from_the_log_of_the_head(ctest_t *test) {
    check_found(test, FLEETSWEEP_LOG_CUT, 44, FLEETSWEEP_KEPT_END);
    check_found(test, FLEETSWEEP_LOG_CUT, 44, FLEETSWEEP_ONE_RESULT);
    check_found(test, FLEETSWEEP_LOG_CUT, 1, FLEETSWEEP_SAME);
}

static void t_a_rule_that_never_places_large_jobs(ctest_t *test) {
    check_found(test, FLEETSWEEP_NO_LARGE, 1, FLEETSWEEP_NO_WAIT);
}

static void t_a_wait_is_red_90_s_after_the_120_s_that_follow_the_last_fault(ctest_t *test) {
    static fleetsweep_plan plan;
    static fleetsweep_result result;
    uint64_t least_ms;
    fleetsweep_plan_make(&plan, 1);
    least_ms = fleetsweep_plan_quiet_ms(&plan) + GRACE_MS + WAIT_MOST_MS;
    fleetsweep_run(&plan, FLEETSWEEP_NO_LARGE, &result);
    CHECK(test, result.finds[FLEETSWEEP_NO_WAIT].world_ms > least_ms);
    CHECK(test, result.finds[FLEETSWEEP_NO_WAIT].world_ms <= least_ms + TURNS_MS);
}

static void t_a_placement_that_sees_twice_the_memory(ctest_t *test) {
    check_found(test, FLEETSWEEP_DOUBLE_MEMORY, 1, FLEETSWEEP_ROOM);
}

static void t_one_random_draw_more(ctest_t *test) {
    check_found(test, FLEETSWEEP_EXTRA_DRAW, 1, FLEETSWEEP_SAME);
}

static void t_a_box_port_that_says_gone_while_the_box_starts(ctest_t *test) {
    check_found(test, FLEETSWEEP_EARLY_GONE, 18, FLEETSWEEP_ONE_START);
}

static void t_an_end_file_lost_on_a_machine_that_lives(ctest_t *test) {
    check_found(test, FLEETSWEEP_END_LOST, 1, FLEETSWEEP_KEPT_END);
}

static void t_a_lost_end_is_found_at_once_though_the_node_writes_its_own(ctest_t *test) {
    static fleetsweep_plan plan;
    static fleetsweep_result result;
    fleetsweep_plan_make(&plan, 2);
    fleetsweep_run(&plan, FLEETSWEEP_END_LOST, &result);
    CHECK(test, fleetsweep_found(&result, FLEETSWEEP_KEPT_END));
    CHECK(test, result.finds[FLEETSWEEP_KEPT_END].world_ms < result.world_ms);
}

CTEST_SUITE("fleetsweep_plant",
    {"a_box_that_starts_before_its_record_is_synced", t_a_box_that_starts_before_its_record_is_synced},
    {"the_list_of_closed_keys_deleted_at_a_restart", t_the_list_of_closed_keys_deleted_at_a_restart},
    {"a_forged_forget_and_a_head_that_never_stored_the_end", t_a_forged_forget_and_a_head_that_never_stored_the_end},
    {"the_last_group_cut_from_the_log_of_the_head", t_the_last_group_cut_from_the_log_of_the_head},
    {"a_rule_that_never_places_large_jobs", t_a_rule_that_never_places_large_jobs},
    {"a_wait_is_red_90_s_after_the_120_s_that_follow_the_last_fault", t_a_wait_is_red_90_s_after_the_120_s_that_follow_the_last_fault},
    {"a_placement_that_sees_twice_the_memory", t_a_placement_that_sees_twice_the_memory},
    {"one_random_draw_more", t_one_random_draw_more},
    {"a_box_port_that_says_gone_while_the_box_starts", t_a_box_port_that_says_gone_while_the_box_starts},
    {"an_end_file_lost_on_a_machine_that_lives", t_an_end_file_lost_on_a_machine_that_lives},
    {"a_lost_end_is_found_at_once_though_the_node_writes_its_own", t_a_lost_end_is_found_at_once_though_the_node_writes_its_own})
