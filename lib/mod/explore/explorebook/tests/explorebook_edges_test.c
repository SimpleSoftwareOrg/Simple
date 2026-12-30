#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/src/explorebook_part.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run edge_run;
static explore_judged_row many_rows[EXPLORE_JUDGED_MOST];

static const explorebook_test_target_args edge_first = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args edge_second = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 1, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "till"};

static void open_edge_base(void) {
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&edge_run, &edge_first, &edge_second);
    explorebook_test_promote_rule(&edge_run, 1, &ref);
}

static uint64_t fill_wait_list(void) {
    uint64_t first_seq = 0;
    for (uint32_t idx = 0; idx < EXPLOREBOOK_MAX_WAITS; idx++) {
        explorebook_test_found_args find_args = {.version = 2, .cause = 1000 + idx, .rule_part = 55, .target = 2,
                                                 .steps = 9, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                                 .way = EXPLORE_WAY_USED, .rule_text = "focus"};
        uint64_t seq = explorebook_test_found(&edge_run, &find_args);
        if (idx == 0) first_seq = seq;
    }
    return first_seq;
}

static void t_wait_list_full_and_paused_eviction(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_list_reason reason = EXPLOREBOOK_LIST_YES;
    explorebook_list_ask ask = {.version = 1, .cause = 2000, .target = 1};
    explorebook_test_switch_args pause_two = {.answer_to = 2, .target = 2, .person = 5, .is_on = 0,
                                              .caller = EXPLORE_CALLER_PROGRAM};
    explorebook_test_found_args extra = {.version = 1, .cause = 2000, .rule_part = 55, .target = 1, .steps = 9,
                                         .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                         .rule_text = "focus"};
    open_edge_base();
    uint64_t first_seq = fill_wait_list();
    CHECK(test, !explorebook_would_list(explorebook_test_book(&edge_run), &ask, &reason));
    CHECK_EQ_U64(test, reason, EXPLOREBOOK_LIST_FULL);
    CHECK(test, explorebook_test_found(&edge_run, &extra) != 0);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_LIST_FULL);
    CHECK(test, explorebook_test_switch(&edge_run, &pause_two) == EVTEST_OK);
    extra.cause = 2001;
    CHECK(test, explorebook_test_found(&edge_run, &extra) != 0);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), first_seq) == NULL);
    CHECK(test, explorebook_find_wait_by_cause(explorebook_test_book(&edge_run), 2001) != NULL);
}

static uint64_t find_edge_cause(uint64_t version, uint64_t cause, uint64_t rule_part) {
    explorebook_test_found_args args = {.version = version, .cause = cause, .rule_part = rule_part, .target = 1,
                                        .steps = 9, .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                        .rule_text = "focus"};
    return explorebook_test_found(&edge_run, &args);
}

static void keep_four_causes(ctest_t *test) {
    explorebook_test_simple_case_args cargs = {.version = 1, .cause = 9004, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    explorebook_test_closed_args close_args = {.version = 1, .cause = 9004, .app_first = 1, .screens_first = 1,
                                               .target = 1, .project = 2, .how = EXPLORE_HOW_REPAIRED,
                                               .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    close_args.case_number = explorebook_test_open_simple_case(&edge_run, &cargs);
    CHECK(test, explorebook_test_close_case(&edge_run, &close_args) == EVTEST_OK);
    cargs.cause = 9003;
    cargs.rule_part = 57;
    CHECK(test, explorebook_test_open_simple_case(&edge_run, &cargs) == 0);
    CHECK(test, find_edge_cause(1, 9002, 55) != 0);
    cargs.cause = 9001;
    cargs.rule_part = 55;
    CHECK(test, explorebook_test_open_simple_case(&edge_run, &cargs) != 0);
}

static bool knows_cause(uint64_t cause) {
    return explorebook_find_cause(explorebook_test_book(&edge_run), cause) != NULL;
}

static void t_causes_full_evicts_oldest_and_keeps_open_and_waiting(ctest_t *test) {
    explorebook_test_target_args off = edge_first;
    off.version = 3;
    off.app_first = 3;
    off.rank = EXPLORE_RANK_REST;
    off.is_on = 0;
    off.live = 0;
    open_edge_base();
    keep_four_causes(test);
    CHECK(test, explorebook_test_target(&edge_run, &off) == EVTEST_OK);
    for (uint32_t idx = 0; idx <= EXPLOREBOOK_MAX_CAUSES; idx++) CHECK(test, find_edge_cause(3, 5000 + idx, 55) != 0);
    for (uint64_t cause = 9001; cause <= 9004; cause++) CHECK(test, knows_cause(cause));
    CHECK(test, !knows_cause(5000));
    CHECK(test, !knows_cause(5004));
    CHECK(test, knows_cause(5005));
    CHECK(test, knows_cause(5000 + EXPLOREBOOK_MAX_CAUSES));
}

static void t_cases_full_refuses_without_losing_proof(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_limit_args raise = {.answer_to = 1, .limit = 100, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    explorebook_test_simple_case_args cargs = {.version = 1, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    open_edge_base();
    CHECK(test, explorebook_test_limit(&edge_run, &raise) == EVTEST_OK);
    for (uint32_t idx = 0; idx < EXPLOREBOOK_MAX_CASES; idx++) {
        cargs.cause = 7000 + idx;
        CHECK(test, explorebook_test_open_simple_case(&edge_run, &cargs) != 0);
    }
    cargs.cause = 7999;
    CHECK(test, explorebook_test_open_simple_case(&edge_run, &cargs) == 0);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CASES_FULL);
    CHECK(test, explorebook_find_cause(explorebook_test_book(&edge_run), 7999)->has_checked == 1);
}

static void t_rules_full_refuses(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    open_edge_base();
    for (uint32_t idx = 0; idx < EXPLORE_JUDGED_MOST - 1; idx++) {
        many_rows[idx] = (explore_judged_row){.rule_part = 1000 + idx, .times = 1,
                                              .rule_family = EXPLORE_FAMILY_PLATFORM, .state = EXPLORE_RULE_LOOKED};
    }
    explorebook_test_judged_args batch = {.version = 1, .target = 1, .rows = many_rows,
                                          .count = EXPLORE_JUDGED_MOST - 1};
    CHECK(test, explorebook_test_judged(&edge_run, &batch) == EVTEST_OK);
    explore_judged_row extra = {.rule_part = 9999, .times = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                .state = EXPLORE_RULE_LOOKED};
    batch = (explorebook_test_judged_args){.version = 1, .target = 1, .rows = &extra, .count = 1};
    CHECK(test, explorebook_test_judged(&edge_run, &batch) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_RULES_FULL);
}

static void t_versions_and_targets_full_refuse_at_1024(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_target_args tgt = {.rank = EXPLORE_RANK_NEW, .kind = EXPLORE_KIND_RANDOM_INPUT, .is_on = 1,
                                        .project = 2, .name = "fuzz"};
    explorebook_test_again_args again = {.version = 1025, .target = 1, .cause = 1, .times = 1};
    open_edge_base();
    for (uint32_t idx = 3; idx <= EXPLOREBOOK_MAX_VERSIONS + 1; idx++) {
        tgt.version = idx;
        tgt.good_version = idx;
        tgt.app_first = idx;
        tgt.target = idx;
        CHECK(test, explorebook_test_target(&edge_run, &tgt) == EVTEST_OK);
    }
    CHECK(test, explorebook_find_version(explorebook_test_book(&edge_run), 1024) != NULL);
    CHECK(test, explorebook_find_version(explorebook_test_book(&edge_run), 1025) == NULL);
    CHECK(test, explorebook_test_found_again(&edge_run, &again) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSION_NOT_KNOWN);
}

static void t_checked_incomplete_waits_until_off_or_day(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_found_args find_args = {.version = 1, .cause = 6001, .rule_part = 55, .target = 1, .steps = 12,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "text_overlap"};
    explorebook_test_again_args again = {.version = 1, .target = 1, .cause = 6999, .times = 2};
    open_edge_base();
    uint64_t find_seq = explorebook_test_found(&edge_run, &find_args);
    explorebook_test_checked_args fail = {.find = find_seq, .end = EXPLORE_END_FAILED};
    CHECK(test, explorebook_test_checked(&edge_run, &fail) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) != NULL);
    edge_run.now_s += EXPLOREBOOK_TEST_DAY_S - 10;
    CHECK(test, explorebook_test_checked(&edge_run, &fail) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) != NULL);
    edge_run.now_s += 20;
    CHECK(test, explorebook_test_checked(&edge_run, &fail) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) == NULL);
    CHECK(test, explorebook_test_found_again(&edge_run, &again) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_NEEDS_FOLDER);
}

static void t_no_fault_close_drops_waiting_find(ctest_t *test) {
    explorebook_test_found_args find_args = {.version = 1, .cause = 6010, .rule_part = 55, .target = 1, .steps = 12,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "text_overlap"};
    open_edge_base();
    uint64_t find_seq = explorebook_test_found(&edge_run, &find_args);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) != NULL);
    explorebook_test_closed_args close_args = {.case_number = 9999, .version = 1, .cause = 6010, .app_first = 1,
                                               .screens_first = 1, .said = 1, .person = 1, .target = 1, .project = 2,
                                               .how = EXPLORE_HOW_NO_FAULT, .quiet = EXPLORE_QUIET_UNTIL_A_PERSON};
    CHECK(test, explorebook_test_close_case(&edge_run, &close_args) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) == NULL);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&edge_run, EXPLOREBOOK_BIND_REFUSED), 0);
    CHECK(test, explorebook_test_close_case(&edge_run, &close_args) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_book(&edge_run)->last_refused_reason, EXPLORE_REFUSED_CASE_NOT_OPEN);
}

static void check_switch_global_refusals(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_switch_args args = {.target = 0, .person = 1, .is_on = 0, .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    args = (explorebook_test_switch_args){.target = 2, .person = 1, .is_on = 1, .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_ALL_OFF);
    args.target = 0;
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_IS_SO_ALREADY);
}

static void t_switched_caller_and_state_refusals(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_switch_args args = {.target = 1, .person = 5, .is_on = 0, .caller = EXPLORE_CALLER_PROGRAM,
                                         .answer_to = 11};
    open_edge_base();
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&edge_run), 1));
    args.is_on = 1;
    CHECK(test, explorebook_test_switch(&edge_run, &args) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_ONLY_A_PERSON);
    check_switch_global_refusals(test);
}

static void t_more_than_64_rules_continue_on_tick(ctest_t *test) {
    open_edge_base();
    for (uint32_t idx = 0; idx < 70; idx++) {
        many_rows[idx] = (explore_judged_row){.rule_part = 2000 + idx, .times = 1000,
                                              .rule_family = EXPLORE_FAMILY_PLATFORM, .state = EXPLORE_RULE_LOOKED};
    }
    explorebook_test_judged_args batch = {.version = 1, .target = 1, .rows = many_rows, .count = 70};
    CHECK(test, explorebook_test_judged(&edge_run, &batch) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&edge_run, EXPLOREBOOK_BIND_RULE_CHANGED), 65);
    CHECK(test, explorebook_need(explorebook_test_book(&edge_run), edge_run.now_s * 1000000LL).data_time);
    CHECK(test, explorebook_test_tick(&edge_run, (uint32_t)(edge_run.now_s + 1)) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&edge_run, EXPLOREBOOK_BIND_RULE_CHANGED), 71);
    CHECK(test, !explorebook_need(explorebook_test_book(&edge_run), edge_run.now_s * 1000000LL).data_time);
}

static void t_unsound_records_refused(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explore_found bad_found;
    open_edge_base();
    memset(&bad_found, 0, sizeof bad_found);
    bad_found.version = 1;
    bad_found.rule_part = 55;
    bad_found.list_bytes = 10;
    bad_found.steps = 1;
    bad_found.target = 1;
    bad_found.node = 1;
    bad_found.rule_bytes = 4;
    bad_found.rule_family = EXPLORE_FAMILY_PLATFORM;
    bad_found.way = EXPLORE_WAY_RANDOM_INPUT;
    memcpy(edge_run.buf, &bad_found, sizeof bad_found);
    memcpy(edge_run.buf + sizeof bad_found, "rule", 4);
    explorebook_test_raw_args raw = {.payload = edge_run.buf, .len = sizeof bad_found + 4,
                                     .sec = edge_run.now_s + 1, .slot = EXPLOREBOOK_BIND_FOUND};
    CHECK(test, explorebook_test_step_raw(&edge_run, &raw) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);
}

static void t_checked_on_off_version_drops_without_causes_full(ctest_t *test) {
    explorebook_test_found_args find_args = {.version = 1, .cause = 9040, .rule_part = 55, .target = 1, .steps = 20,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "text_overlap"};
    explorebook_test_target_args off_one = edge_first;
    off_one.is_on = 0;
    open_edge_base();
    uint64_t find_seq = explorebook_test_found(&edge_run, &find_args);
    CHECK(test, explorebook_test_target(&edge_run, &off_one) == EVTEST_OK);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = 9043, .steps = 20, .runs = 3, .came_back = 1,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 5,
                                         .list_bytes = 120};
    CHECK(test, explorebook_test_checked(&edge_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) == NULL);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&edge_run, EXPLOREBOOK_BIND_REFUSED), 0);
}

static void t_rank_rest_with_is_on_stays_on(ctest_t *test) {
    explorebook_test_target_args rest_on = {
        .version = 15, .good_version = 51, .app_first = 11, .screens_first = 14, .target = 1, .project = 2,
        .rank = EXPLORE_RANK_REST, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};
    explorebook_test_found_args find_args = {.version = 15, .cause = 9100, .rule_part = 55, .target = 1, .steps = 9,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "focus_order"};
    open_edge_base();
    CHECK(test, explorebook_test_target(&edge_run, &rest_on) == EVTEST_OK);
    CHECK(test, explorebook_version_is_on(explorebook_test_book(&edge_run), 15));
    uint64_t find_seq = explorebook_test_found(&edge_run, &find_args);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&edge_run), find_seq) != NULL);
}

static void t_unsound_case_closed_leaves_state_unchanged(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_simple_case_args cargs = {.version = 1, .cause = 9091, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 1};
    open_edge_base();
    uint64_t open_seq = explorebook_test_open_simple_case(&edge_run, &cargs);
    CHECK(test, open_seq != 0);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&edge_run), 1));
    explorebook_test_closed_args bad_close = {.case_number = open_seq, .version = 1, .cause = 9091, .app_first = 1,
                                              .screens_first = 1, .target = 1, .project = 2,
                                              .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER_APP};
    CHECK(test, explorebook_test_close_case(&edge_run, &bad_close) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&edge_run), open_seq) != NULL);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&edge_run), 1));
}

static void t_wrong_case_number_close_keeps_open_case(ctest_t *test) {
    ev_head head;
    explore_refused refused;
    explorebook_test_simple_case_args cargs = {.version = 1, .cause = 9090, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    open_edge_base();
    uint64_t open_seq = explorebook_test_open_simple_case(&edge_run, &cargs);
    CHECK(test, open_seq != 0);
    explorebook_test_closed_args wrong = {.case_number = open_seq + 500, .version = 1, .cause = 9090, .app_first = 1,
                                          .screens_first = 1, .target = 1, .project = 2,
                                          .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&edge_run, &wrong) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&edge_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CASE_NOT_OPEN);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&edge_run), open_seq) != NULL);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&edge_run), 9090)->has_open, 1);
}

static void t_day_passed_handles_far_past_timestamp(ctest_t *test) {
    CHECK(test, explorebook_day_passed(1000, INT64_MIN + 1));
    CHECK(test, !explorebook_day_passed(INT64_MIN + 1, 1000));
    CHECK(test, !explorebook_day_passed(INT64_MIN, 1000));
}

CTEST_SUITE("explorebook_edges",
            {"wait_list_full_and_paused_eviction", t_wait_list_full_and_paused_eviction},
            {"causes_full_evicts_oldest_and_keeps_open_and_waiting",
             t_causes_full_evicts_oldest_and_keeps_open_and_waiting},
            {"cases_full_refuses_without_losing_proof", t_cases_full_refuses_without_losing_proof},
            {"rules_full_refuses", t_rules_full_refuses},
            {"versions_and_targets_full_refuse_at_1024", t_versions_and_targets_full_refuse_at_1024},
            {"checked_incomplete_waits_until_off_or_day", t_checked_incomplete_waits_until_off_or_day},
            {"checked_on_off_version_drops_without_causes_full", t_checked_on_off_version_drops_without_causes_full},
            {"rank_rest_with_is_on_stays_on", t_rank_rest_with_is_on_stays_on},
            {"no_fault_close_drops_waiting_find", t_no_fault_close_drops_waiting_find},
            {"unsound_case_closed_leaves_state_unchanged", t_unsound_case_closed_leaves_state_unchanged},
            {"wrong_case_number_close_keeps_open_case", t_wrong_case_number_close_keeps_open_case},
            {"day_passed_handles_far_past_timestamp", t_day_passed_handles_far_past_timestamp},
            {"switched_caller_and_state_refusals", t_switched_caller_and_state_refusals},
            {"more_than_64_rules_continue_on_tick", t_more_than_64_rules_continue_on_tick},
            {"unsound_records_refused", t_unsound_records_refused})
