#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/landaudit/tests/landaudit_kit.h"

static landaudit_state g_state;
static landaudit_kit_capture g_capture;
static char g_expected[131072];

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

static void t_clean_branch_has_no_findings(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    add_pair(2u, day_time(1u, 20u), 20u, 20u);
    add_pair(3u, day_time(2u, 30u), 30u, 30u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK_EQ_U64(test, g_state.day_count, 3u);
    CHECK_EQ_U64(test, g_state.clean_days, 3u);
}

static void t_a_day_with_one_commit_past_the_order_breaks_the_row(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_add_raw_commit(&g_state, day_time(1u, 50u), 99u, LANDMARK_NO_BLOCK);
    add_pair(2u, day_time(2u, 20u), 20u, 20u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING), 1u);
    CHECK_EQ_U64(test, g_state.clean_days, 1u);

    landaudit_reset(&g_state);
    for (uint32_t index = 1u; index <= 4u; index++) {
        add_pair(index, day_time(index, 10u), index, index);
    }
    landaudit_kit_add_raw_commit(&g_state, day_time(0u, 0u) - 1u, 99u, LANDMARK_NO_BLOCK);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, g_state.findings[0].day_index, day_time(4u, 0u) / LANDAUDIT_SECONDS_IN_DAY);
    CHECK_EQ_U64(test, g_state.clean_days, 0u);
}

static void t_each_single_fault_emits_only_itself(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_record_spec lost = {2u, 0u, day_time(0u, 20u), 0u, 20u, 20u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_record(&g_state, &lost);
    add_pair(3u, day_time(0u, 30u), 30u, 30u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT), 1u);

    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_commit_spec wrong_t = {2u, 1u, 1u, day_time(0u, 20u), 99u, 20u, 0u};
    landaudit_kit_record_spec rec_two = {2u, 0u, day_time(0u, 20u), 0u, 20u, 20u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &wrong_t);
    landaudit_kit_add_record(&g_state, &rec_two);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_WRONG_TREE), 1u);

    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_commit_spec bad_q = {2u, 1u, 1u, day_time(0u, 20u), 20u, 99u, 0u};
    landaudit_kit_add_commit(&g_state, &bad_q);
    landaudit_kit_add_record(&g_state, &rec_two);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_UNKNOWN_PROOF), 1u);
}

static void check_order_differs_case(ctest_t *test) {
    landaudit_reset(&g_state);
    landaudit_kit_commit_spec cm1 = {1u, 1u, 1u, day_time(0u, 10u), 10u, 10u, 0u};
    landaudit_kit_commit_spec cm2 = {2u, 1u, 1u, day_time(0u, 20u), 20u, 20u, 0u};
    landaudit_kit_commit_spec cm3 = {3u, 1u, 1u, day_time(0u, 30u), 30u, 30u, 0u};
    landaudit_kit_record_spec rc1 = {1u, 0u, day_time(0u, 10u), 0u, 10u, 10u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_record_spec rc3 = {3u, 0u, day_time(0u, 30u), 0u, 30u, 30u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_record_spec rc2 = {2u, 0u, day_time(0u, 20u), 0u, 20u, 20u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &cm1);
    landaudit_kit_add_commit(&g_state, &cm2);
    landaudit_kit_add_commit(&g_state, &cm3);
    landaudit_kit_add_record(&g_state, &rc1);
    landaudit_kit_add_record(&g_state, &rc3);
    landaudit_kit_add_record(&g_state, &rc2);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_ORDER_DIFFERS), 1u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, 3u);
}

static void check_order_against_all_before(ctest_t *test) {
    static const uint32_t record_order[] = {1u, 3u, 4u, 2u};
    landaudit_reset(&g_state);
    for (uint32_t index = 1u; index <= 4u; index++) {
        landaudit_kit_commit_spec commit = {index, 1u, 1u, day_time(0u, index), index, index, 0u};
        landaudit_kit_add_commit(&g_state, &commit);
    }
    for (uint32_t index = 0u; index < 4u; index++) {
        uint32_t num = record_order[index];
        landaudit_kit_record_spec rec = {num, 0u, day_time(0u, num), 0u, num, num, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
        landaudit_kit_add_record(&g_state, &rec);
    }
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 2u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_ORDER_DIFFERS), 2u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, 3u);
    CHECK_EQ_U64(test, g_state.findings[1].landing, 4u);
}

static void t_missing_duplicate_and_order_differs(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    add_pair(3u, day_time(0u, 30u), 30u, 30u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_MISSING_NUMBER), 1u);

    landaudit_reset(&g_state);
    add_pair(1u, day_time(0u, 10u), 10u, 10u);
    landaudit_kit_commit_spec dup = {1u, 1u, 1u, day_time(0u, 20u), 10u, 10u, 0u};
    landaudit_kit_add_commit(&g_state, &dup);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_DUPLICATE_NUMBER), 1u);

    check_order_differs_case(test);
    check_order_against_all_before(test);
}

typedef struct undo_case {
    landaudit_undo_kind kind;
    bool has_read;
    bool before_landed;
    uint64_t read_offset;
    uint64_t now_offset;
    uint32_t want_findings;
    const char *want_detail;
} undo_case;

static void check_undo_case(ctest_t *test, const undo_case *spec) {
    uint64_t base = day_time(0u, 100u);
    uint64_t landed = base + 100u;
    uint64_t read_at = spec->before_landed ? landed - spec->read_offset : landed + spec->read_offset;
    landaudit_reset(&g_state);
    add_pair(1u, base, 10u, 10u);
    landaudit_kit_commit_spec undo_c = {2u, 1u, 1u, landed, 20u, 20u, 1u};
    landaudit_kit_record_spec undo_r = {2u, 0u, landed, 0u, 20u, 20u, 1u, spec->kind, spec->has_read, read_at};
    landaudit_kit_add_commit(&g_state, &undo_c);
    landaudit_kit_add_record(&g_state, &undo_r);
    CHECK(test, landaudit_compare(&g_state, base + spec->now_offset));
    CHECK_EQ_U64(test, g_state.finding_count, spec->want_findings);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_UNREAD_UNDO), spec->want_findings);
    if (spec->want_detail != NULL) {
        CHECK_EQ_U64(test, g_state.findings[0].landing, 2u);
        CHECK_EQ_MEM(test, g_state.findings[0].detail, strlen(g_state.findings[0].detail), spec->want_detail,
                     strlen(spec->want_detail));
    }
}

static void t_an_undoing_that_nobody_read_is_named_after_a_day(ctest_t *test) {
    const uint64_t day_over = 100u + LANDAUDIT_SECONDS_IN_DAY + 1u;
    const undo_case cases[] = {
        {LANDAUDIT_UNDO_RULE, false, false, 0u, day_over, 1u, "no_read_after"},
        {LANDAUDIT_UNDO_RULE, false, false, 0u, day_over - 1u, 0u, NULL},
        {LANDAUDIT_UNDO_RULE, false, false, 0u, 160u, 0u, NULL},
        {LANDAUDIT_UNDO_RULE, false, false, 0u, 0u, 0u, NULL},
        {LANDAUDIT_UNDO_RULE, true, true, 1u, 160u, 1u, "read_before_landed"},
        {LANDAUDIT_UNDO_RULE, true, false, LANDAUDIT_SECONDS_IN_DAY, 2u * day_over, 0u, NULL},
        {LANDAUDIT_UNDO_RULE, true, false, LANDAUDIT_SECONDS_IN_DAY + 1u, 2u * day_over, 1u, "read_after_24h"},
        {LANDAUDIT_UNDO_PLAIN, false, false, 0u, 2u * day_over, 0u, NULL},
    };
    for (uint32_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        check_undo_case(test, &cases[index]);
    }
}

static void t_the_list_from_the_branch_equals_the_list_from_the_records(ctest_t *test) {
    core_buf_t expected;
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    CHECK(test, core_buf_init(&expected, g_expected, sizeof g_expected));
    for (uint32_t index = 1u; index <= 200u; index++) {
        uint64_t when = day_time(index / 20u, index);
        add_pair(index, when, index, index);
        landaudit_kit_append_record_line(&expected, &g_state.records[index - 1u]);
    }
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK(test, landaudit_write_branch_list(&g_state, &out));
    core_str_t got = {g_capture.bytes, g_capture.used};
    core_str_t want = core_buf_str(&expected);
    CHECK_EQ_MEM(test, got.ptr, got.len, want.ptr, want.len);
}

static void check_aim_unknown_edges(ctest_t *test) {
    landaudit_stats zero_old = {1u, 0u, 0u};
    landaudit_stats zero_new = {0u, 0u, 0u};
    landaudit_stats positive_old = {1u, 100u, 100u};
    CHECK_EQ_U64(test, landaudit_aim_of(&g_state.total_times[LANDAUDIT_METRIC_GOOD], &zero_old),
                 LANDAUDIT_AIM_UNKNOWN);
    CHECK_EQ_U64(test, landaudit_aim_of(&zero_new, &positive_old), LANDAUDIT_AIM_UNKNOWN);
}

static void t_times_and_r35_ratio_aim(ctest_t *test) {
    landaudit_reset(&g_state);
    for (uint32_t index = 1u; index <= 10u; index++) {
        uint64_t offered = day_time(0u, 0u);
        uint64_t landed = offered + index * 10u;
        uint64_t good = offered + index * 20u;
        landaudit_kit_commit_spec cspec = {index, 1u, 1u, landed, index, index, 0u};
        landaudit_kit_record_spec rspec = {index, offered, landed, good, index, index, 0u, LANDAUDIT_UNDO_NONE,
                                           false, 0u};
        landaudit_kit_add_commit(&g_state, &cspec);
        landaudit_kit_add_record(&g_state, &rspec);
    }
    g_state.has_old_times = true;
    g_state.old_times[LANDAUDIT_METRIC_LANDED][0] = 100u;
    g_state.old_count[LANDAUDIT_METRIC_LANDED] = 1u;
    g_state.old_times[LANDAUDIT_METRIC_GOOD][0] = 150u;
    g_state.old_count[LANDAUDIT_METRIC_GOOD] = 1u;
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.total_times[LANDAUDIT_METRIC_LANDED].p50, 50u);
    CHECK_EQ_U64(test, g_state.total_times[LANDAUDIT_METRIC_LANDED].p90, 90u);
    CHECK_EQ_U64(test, landaudit_aim_of(&g_state.total_times[LANDAUDIT_METRIC_LANDED],
                                        &g_state.total_old[LANDAUDIT_METRIC_LANDED]), LANDAUDIT_AIM_MET);
    CHECK_EQ_U64(test, landaudit_aim_of(&g_state.total_times[LANDAUDIT_METRIC_GOOD],
                                        &g_state.total_old[LANDAUDIT_METRIC_GOOD]), LANDAUDIT_AIM_NOT_MET);
    check_aim_unknown_edges(test);
}

static void t_multi_commit_landing_counts_once(ctest_t *test) {
    landaudit_reset(&g_state);
    landaudit_kit_commit_spec first = {5u, 1u, 2u, day_time(0u, 10u), 51u, 50u, 0u};
    landaudit_kit_commit_spec second = {5u, 2u, 2u, day_time(0u, 20u), 52u, 50u, 0u};
    landaudit_kit_add_commit(&g_state, &first);
    landaudit_kit_add_commit(&g_state, &second);
    landaudit_kit_record_spec rec = {5u, 0u, day_time(0u, 20u), 0u, 52u, 50u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_long_record(&g_state, &rec, 2u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK_EQ_U64(test, g_state.days[0].landings, 1u);
}

static bool has_finding_detail(landaudit_finding_kind kind, const char *detail) {
    for (uint32_t index = 0u; index < g_state.finding_count; index++) {
        if (g_state.findings[index].kind == kind && strcmp(g_state.findings[index].detail, detail) == 0) {
            return true;
        }
    }
    return false;
}

static void t_uint32_max_landing_and_gap(ctest_t *test) {
    landaudit_reset(&g_state);
    add_pair(UINT32_MAX, day_time(0u, 10u), 10u, 10u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK_EQ_U64(test, g_state.day_count, 1u);
    CHECK_EQ_U64(test, g_state.clean_days, 1u);

    landaudit_reset(&g_state);
    add_pair(UINT32_MAX - 2u, day_time(0u, 10u), 10u, 10u);
    add_pair(UINT32_MAX, day_time(0u, 20u), 20u, 20u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_MISSING_NUMBER), 1u);
    CHECK_EQ_U64(test, g_state.findings[0].landing, UINT32_MAX - 1u);
}

static void check_out_of_order_proof(ctest_t *test, const landaudit_kit_record_spec *rec) {
    landaudit_reset(&g_state);
    landaudit_kit_commit_spec final_first = {5u, 2u, 2u, day_time(0u, 10u), 53u, 50u, 0u};
    landaudit_kit_commit_spec first_bad_proof = {5u, 1u, 2u, day_time(0u, 20u), 51u, 99u, 0u};
    landaudit_kit_add_commit(&g_state, &final_first);
    landaudit_kit_add_commit(&g_state, &first_bad_proof);
    landaudit_kit_add_long_record(&g_state, rec, 2u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK_EQ_U64(test, landaudit_kit_count_kind(&g_state, LANDAUDIT_FIND_UNKNOWN_PROOF), 1u);
}

static void t_multi_commit_incomplete_and_out_of_order(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    landaudit_kit_commit_spec part_one = {5u, 1u, 3u, day_time(0u, 10u), 51u, 50u, 0u};
    landaudit_kit_commit_spec part_three = {5u, 3u, 3u, day_time(0u, 30u), 53u, 50u, 0u};
    landaudit_kit_record_spec rec = {5u, 0u, day_time(0u, 30u), 0u, 53u, 50u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &part_one);
    landaudit_kit_add_commit(&g_state, &part_three);
    landaudit_kit_add_long_record(&g_state, &rec, 3u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK(test, has_finding_detail(LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, "incomplete_landing"));
    CHECK_EQ_U64(test, g_state.days[0].landings, 0u);
    CHECK(test, landaudit_write_branch_list(&g_state, &out));
    CHECK_EQ_U64(test, g_capture.used, 0u);

    landaudit_reset(&g_state);
    landaudit_kit_commit_spec only_first = {5u, 1u, 2u, day_time(0u, 10u), 51u, 50u, 0u};
    landaudit_kit_add_commit(&g_state, &only_first);
    landaudit_kit_add_long_record(&g_state, &rec, 3u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 1u);
    CHECK(test, has_finding_detail(LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, "incomplete_landing"));

    check_out_of_order_proof(test, &rec);
}

static void t_multi_commit_non_contiguous_and_bad_total(ctest_t *test) {
    landaudit_reset(&g_state);
    landaudit_kit_commit_spec first_five = {5u, 1u, 2u, day_time(0u, 10u), 51u, 50u, 0u};
    landaudit_kit_commit_spec middle_six = {6u, 1u, 1u, day_time(0u, 20u), 61u, 60u, 0u};
    landaudit_kit_commit_spec second_five = {5u, 2u, 2u, day_time(0u, 30u), 52u, 50u, 0u};
    landaudit_kit_record_spec rec_five = {5u, 0u, day_time(0u, 30u), 0u, 52u, 50u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_record_spec rec_six = {6u, 0u, day_time(0u, 20u), 0u, 61u, 60u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &first_five);
    landaudit_kit_add_commit(&g_state, &middle_six);
    landaudit_kit_add_commit(&g_state, &second_five);
    landaudit_kit_add_long_record(&g_state, &rec_five, 2u);
    landaudit_kit_add_record(&g_state, &rec_six);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, has_finding_detail(LANDAUDIT_FIND_DUPLICATE_NUMBER, "non_contiguous"));

    landaudit_reset(&g_state);
    landaudit_kit_commit_spec bad_tot = {5u, 2u, 3u, day_time(0u, 20u), 52u, 50u, 0u};
    landaudit_kit_add_commit(&g_state, &first_five);
    landaudit_kit_add_commit(&g_state, &bad_tot);
    landaudit_kit_add_long_record(&g_state, &rec_five, 2u);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, has_finding_detail(LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, "bad_total"));
}

static void t_group_commits_skips_gaps(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    landaudit_kit_commit_spec first = {1u, 1u, 1u, day_time(0u, 10u), 10u, 10u, 0u};
    landaudit_kit_commit_spec far = {5000u, 1u, 1u, day_time(0u, 20u), 20u, 20u, 0u};
    landaudit_kit_add_commit(&g_state, &first);
    landaudit_kit_add_commit(&g_state, &far);
    CHECK(test, landaudit_group_commits(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, 0u);
    CHECK_EQ_U64(test, g_state.group_count, 2u);
    CHECK(test, landaudit_write_branch_list(&g_state, &out));
    core_str_t text = {g_capture.bytes, g_capture.used};
    CHECK(test, landaudit_kit_has_text(text, "1\t"));
    CHECK(test, landaudit_kit_has_text(text, "5000\t"));
}

static void fill_raw_commits(uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        landaudit_kit_add_raw_commit(&g_state, day_time(0u, index), index + 1u, LANDMARK_NO_BLOCK);
    }
}

static void t_findings_limit_at_max_and_above(ctest_t *test) {
    landaudit_reset(&g_state);
    fill_raw_commits(LANDAUDIT_FINDINGS_MOST);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.finding_count, LANDAUDIT_FINDINGS_MOST);
    CHECK(test, !g_state.findings_overflow);

    landaudit_reset(&g_state);
    fill_raw_commits(LANDAUDIT_FINDINGS_MOST);
    landaudit_kit_record_spec extra = {1u, 0u, day_time(0u, 10u), 0u, 10u, 10u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_record(&g_state, &extra);
    CHECK(test, !landaudit_kit_compare(&g_state));
    CHECK(test, g_state.findings_overflow);
}

static void t_days_limit_at_max_and_above(ctest_t *test) {
    landaudit_reset(&g_state);
    for (uint32_t index = 0u; index < LANDAUDIT_DAYS_MOST; index++) {
        add_pair(index + 1u, day_time(index, 10u), index + 1u, index + 1u);
    }
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK_EQ_U64(test, g_state.day_count, LANDAUDIT_DAYS_MOST);
    CHECK(test, !g_state.days_overflow);
    CHECK_EQ_U64(test, g_state.clean_days, LANDAUDIT_DAYS_MOST);

    landaudit_reset(&g_state);
    for (uint32_t index = 0u; index < LANDAUDIT_DAYS_MOST - 1u; index++) {
        add_pair(index + 1u, day_time(index, 10u), index + 1u, index + 1u);
    }
    uint32_t last_num = LANDAUDIT_DAYS_MOST;
    landaudit_kit_commit_spec last_c = {last_num, 1u, 1u, day_time(LANDAUDIT_DAYS_MOST - 1u, 10u), last_num, last_num,
                                        1u};
    landaudit_kit_record_spec last_r = {last_num, 0u, day_time(LANDAUDIT_DAYS_MOST, 10u), 0u, last_num, last_num, 1u,
                                        LANDAUDIT_UNDO_RULE, false, 0u};
    landaudit_kit_add_commit(&g_state, &last_c);
    landaudit_kit_add_record(&g_state, &last_r);
    CHECK(test, !landaudit_kit_compare(&g_state));
    CHECK(test, g_state.days_overflow);
}

CTEST_SUITE("landaudit_check",
            {"clean_branch_has_no_findings", t_clean_branch_has_no_findings},
            {"a_day_with_one_commit_past_the_order_breaks_the_row",
             t_a_day_with_one_commit_past_the_order_breaks_the_row},
            {"each_single_fault_emits_only_itself", t_each_single_fault_emits_only_itself},
            {"missing_duplicate_and_order_differs", t_missing_duplicate_and_order_differs},
            {"an_undoing_that_nobody_read_is_named_after_a_day", t_an_undoing_that_nobody_read_is_named_after_a_day},
            {"the_list_from_the_branch_equals_the_list_from_the_records",
             t_the_list_from_the_branch_equals_the_list_from_the_records},
            {"times_and_r35_ratio_aim", t_times_and_r35_ratio_aim},
            {"multi_commit_landing_counts_once", t_multi_commit_landing_counts_once},
            {"uint32_max_landing_and_gap", t_uint32_max_landing_and_gap},
            {"multi_commit_incomplete_and_out_of_order", t_multi_commit_incomplete_and_out_of_order},
            {"multi_commit_non_contiguous_and_bad_total", t_multi_commit_non_contiguous_and_bad_total},
            {"group_commits_skips_gaps", t_group_commits_skips_gaps},
            {"findings_limit_at_max_and_above", t_findings_limit_at_max_and_above},
            {"days_limit_at_max_and_above", t_days_limit_at_max_and_above})
