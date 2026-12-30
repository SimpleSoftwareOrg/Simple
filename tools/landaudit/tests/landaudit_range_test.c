#include "ctest/ctest.h"
#include "tools/landaudit/tests/landaudit_kit.h"

static landaudit_state g_state;

static uint64_t day_time(uint64_t day_offset, uint64_t seconds_in_day) {
    return 1769904000u + day_offset * LANDAUDIT_SECONDS_IN_DAY + seconds_in_day;
}

static void add_pair(uint32_t landing, uint64_t landed_s, uint32_t tree_num, uint32_t question_num) {
    landaudit_kit_commit_spec cspec = {landing, 1u, 1u, landed_s, tree_num, question_num, 0u};
    landaudit_kit_record_spec rspec = {landing, 0u, landed_s, 0u, tree_num, question_num, 0u, LANDAUDIT_UNDO_NONE,
                                       false, 0u};
    landaudit_kit_add_commit(&g_state, &cspec);
    landaudit_kit_add_record(&g_state, &rspec);
}

static void check_only_finding_day(ctest_t *test, uint64_t want_day_offset) {
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, g_state.findings[0].day_index, day_time(want_day_offset, 0u) / LANDAUDIT_SECONDS_IN_DAY);
}

static void t_a_finding_counts_no_earlier_than_the_landings_before_it(ctest_t *test) {
    landaudit_kit_commit_spec commit = {1u, 1u, 1u, day_time(2u, 0u), 10u, 10u, 0u};
    landaudit_kit_record_spec rec = {1u, 0u, day_time(5u, 0u), 0u, 10u, 10u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_reset(&g_state);
    landaudit_kit_add_commit(&g_state, &commit);
    landaudit_kit_add_record(&g_state, &rec);
    landaudit_kit_add_raw_commit(&g_state, day_time(0u, 0u), 99u, LANDMARK_NO_BLOCK);
    check_only_finding_day(test, 5u);

    landaudit_reset(&g_state);
    rec.landed_s = day_time(1u, 0u);
    landaudit_kit_add_commit(&g_state, &commit);
    landaudit_kit_add_record(&g_state, &rec);
    landaudit_kit_add_raw_commit(&g_state, day_time(0u, 0u), 99u, LANDMARK_NO_BLOCK);
    check_only_finding_day(test, 2u);

    landaudit_reset(&g_state);
    rec.landed_s = day_time(5u, 0u);
    commit.tree_num = 11u;
    landaudit_kit_add_commit(&g_state, &commit);
    landaudit_kit_add_record(&g_state, &rec);
    check_only_finding_day(test, 5u);

    landaudit_reset(&g_state);
    landaudit_kit_add_raw_commit(&g_state, day_time(9u, 0u), 98u, LANDMARK_NO_BLOCK);
    landaudit_kit_add_raw_commit(&g_state, day_time(0u, 0u), 99u, LANDMARK_NO_BLOCK);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.findings[1].day_index, day_time(0u, 0u) / LANDAUDIT_SECONDS_IN_DAY);
}

static void t_a_gap_counts_no_earlier_than_the_landings_before_it(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(3u, 0u), 10u, 10u);
    add_pair(3u, day_time(0u, 0u), 30u, 30u);
    check_only_finding_day(test, 3u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_MISSING_NUMBER), 1u);
}

static void t_another_commit_in_the_place_of_a_landing_is_named(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_fill_hex(g_state.records[0].commit, 'e', 7u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT), 1u);
    CHECK_EQ_U64(test, g_state.clean_days, 0u);
    CHECK_EQ_MEM(test, g_state.findings[0].commit, LANDAUDIT_HEX_ID, g_state.records[0].commit, LANDAUDIT_HEX_ID);
    CHECK_EQ_MEM(test, g_state.findings[0].detail, 11u, "branch_has:", 11u);
    CHECK_EQ_MEM(test, g_state.findings[0].detail + 11u, LANDAUDIT_HEX_ID, g_state.commits[0].commit, LANDAUDIT_HEX_ID);

    landaudit_reset(&g_state);
    landaudit_kit_commit_spec first = {5u, 1u, 2u, day_time(0u, 10u), 51u, 50u, 0u};
    landaudit_kit_commit_spec second = {5u, 2u, 2u, day_time(0u, 20u), 52u, 50u, 0u};
    landaudit_kit_record_spec rec = {5u, 0u, day_time(0u, 20u), 0u, 52u, 50u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &first);
    landaudit_kit_add_commit(&g_state, &second);
    landaudit_kit_add_long_record(&g_state, &rec, 1u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT), 1u);
}

static void add_contained_record(uint32_t landing, uint64_t landed_s) {
    landaudit_kit_record_spec spec = {landing, landed_s - 5u, landed_s, 0u, landing, landing, 0u, LANDAUDIT_UNDO_NONE,
                                      false, 0u};
    landaudit_kit_add_record(&g_state, &spec);
    g_state.records[g_state.record_count - 1u].contained = true;
}

static void t_records_that_the_start_contains_do_not_count(ctest_t *test) {
    landaudit_reset(&g_state);
    add_contained_record(1u, day_time(0u, 10u));
    add_contained_record(3u, day_time(1u, 10u));
    add_pair(4u, day_time(2u, 10u), 40u, 40u);
    add_pair(5u, day_time(3u, 10u), 50u, 50u);
    landaudit_drop_contained(&g_state);
    CHECK_EQ_U64(test, g_state.record_count, 2u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK_EQ_U64(test, g_state.day_count, 2u);
    CHECK_EQ_U64(test, g_state.clean_days, 2u);
    CHECK_EQ_U64(test, g_state.total_times[LANDAUDIT_METRIC_LANDED].count, 0u);
}

static void t_the_start_still_bounds_numbers_and_days(ctest_t *test) {
    landaudit_reset(&g_state);
    add_contained_record(3u, day_time(6u, 10u));
    add_contained_record(2u, day_time(1u, 10u));
    add_pair(5u, day_time(7u, 10u), 50u, 50u);
    landaudit_drop_contained(&g_state);
    check_only_finding_day(test, 7u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_MISSING_NUMBER), 1u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, 4u);

    landaudit_reset(&g_state);
    add_contained_record(3u, day_time(6u, 10u));
    add_contained_record(2u, day_time(1u, 10u));
    landaudit_kit_add_raw_commit(&g_state, day_time(0u, 0u), 99u, LANDMARK_NO_BLOCK);
    landaudit_drop_contained(&g_state);
    check_only_finding_day(test, 6u);

    landaudit_reset(&g_state);
    add_contained_record(5u, day_time(6u, 10u));
    landaudit_kit_commit_spec again = {1u, 1u, 1u, day_time(0u, 0u), 10u, 10u, 0u};
    landaudit_kit_add_commit(&g_state, &again);
    landaudit_drop_contained(&g_state);
    check_only_finding_day(test, 6u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING), 1u);
}

static void check_one_double_number(ctest_t *test, uint64_t want_day_offset) {
    landaudit_drop_contained(&g_state);
    check_only_finding_day(test, want_day_offset);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_DUPLICATE_NUMBER), 1u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, 2u);
    CHECK_EQ_U64(test, g_state.clean_days, 0u);
}

static void t_a_number_that_the_start_contains_is_not_given_again(ctest_t *test) {
    landaudit_reset(&g_state);
    add_contained_record(2u, day_time(0u, 10u));
    add_contained_record(3u, day_time(1u, 10u));
    add_pair(2u, day_time(2u, 10u), 20u, 20u);
    check_one_double_number(test, 2u);
    CHECK_EQ_MEM(test, g_state.findings[0].commit, LANDAUDIT_HEX_ID, g_state.commits[0].commit, LANDAUDIT_HEX_ID);

    landaudit_reset(&g_state);
    add_contained_record(2u, day_time(0u, 10u));
    add_contained_record(3u, day_time(6u, 10u));
    add_pair(2u, day_time(2u, 10u), 20u, 20u);
    check_one_double_number(test, 6u);

    landaudit_reset(&g_state);
    add_contained_record(2u, day_time(0u, 10u));
    add_pair(2u, day_time(2u, 10u), 20u, 20u);
    landaudit_kit_record_spec third = {2u, 0u, day_time(3u, 10u), 0u, 20u, 20u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_record(&g_state, &third);
    landaudit_drop_contained(&g_state);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 2u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_DUPLICATE_NUMBER), 2u);
}

static void t_a_number_twice_before_the_start_is_not_named(ctest_t *test) {
    landaudit_reset(&g_state);
    add_contained_record(2u, day_time(0u, 10u));
    add_contained_record(2u, day_time(1u, 10u));
    add_pair(3u, day_time(2u, 10u), 30u, 30u);
    landaudit_drop_contained(&g_state);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
}

static void t_a_record_before_one_that_the_start_contains_is_out_of_order(ctest_t *test) {
    landaudit_reset(&g_state);
    add_contained_record(1u, day_time(0u, 10u));
    add_pair(3u, day_time(2u, 10u), 30u, 30u);
    add_contained_record(2u, day_time(1u, 10u));
    add_pair(4u, day_time(3u, 10u), 40u, 40u);
    landaudit_drop_contained(&g_state);
    check_only_finding_day(test, 2u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_ORDER_DIFFERS), 1u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, 3u);
}

CTEST_SUITE("landaudit_range",
            {"a_finding_counts_no_earlier_than_the_landings_before_it",
             t_a_finding_counts_no_earlier_than_the_landings_before_it},
            {"a_gap_counts_no_earlier_than_the_landings_before_it",
             t_a_gap_counts_no_earlier_than_the_landings_before_it},
            {"another_commit_in_the_place_of_a_landing_is_named",
             t_another_commit_in_the_place_of_a_landing_is_named},
            {"records_that_the_start_contains_do_not_count", t_records_that_the_start_contains_do_not_count},
            {"the_start_still_bounds_numbers_and_days", t_the_start_still_bounds_numbers_and_days},
            {"a_number_that_the_start_contains_is_not_given_again",
             t_a_number_that_the_start_contains_is_not_given_again},
            {"a_number_twice_before_the_start_is_not_named", t_a_number_twice_before_the_start_is_not_named},
            {"a_record_before_one_that_the_start_contains_is_out_of_order",
             t_a_record_before_one_that_the_start_contains_is_out_of_order})
