#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run fix_run;
static explorebook_test_opened_out fix_opened;

static const explorebook_test_target_args fix_first = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args fix_second = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 1, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "till"};

static void open_fix_base(void) {
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&fix_run, &fix_first, &fix_second);
    explorebook_test_promote_rule(&fix_run, 1, &ref);
}

static void prepare_deferred_sim_at_limit(ctest_t *test, const explorebook_test_found_args *find_args) {
    explorebook_test_limit_args one = {.answer_to = 1, .limit = 1, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    explorebook_test_switch_args pause_one = {.answer_to = 2, .target = 1, .person = 1, .is_on = 0,
                                              .caller = EXPLORE_CALLER_PERSON};
    explorebook_test_switch_args resume_one = {.answer_to = 3, .target = 1, .person = 1, .is_on = 1,
                                               .caller = EXPLORE_CALLER_PERSON};
    open_fix_base();
    CHECK(test, explorebook_test_limit(&fix_run, &one) == EVTEST_OK);
    uint64_t find_seq = explorebook_test_found(&fix_run, find_args);
    CHECK(test, find_seq != 0);
    CHECK(test, explorebook_test_switch(&fix_run, &pause_one) == EVTEST_OK);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = 9300, .steps = 5, .runs = 3, .came_back = 1,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 14,
                                         .list_bytes = 120};
    CHECK(test, explorebook_test_checked(&fix_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_switch(&fix_run, &resume_one) == EVTEST_OK);
}

static void assert_sim_limit_reached(ctest_t *test) {
    ev_head head;
    explore_paused paused;
    CHECK_EQ_U64(test, explorebook_test_count_slot(&fix_run, EXPLOREBOOK_BIND_CASE_OPENED), 1);
    CHECK(test, explorebook_test_last_opened(&fix_run, &fix_opened));
    CHECK_EQ_U64(test, fix_opened.opened.about, EXPLORE_ABOUT_SIMULATION);
    CHECK(test, explorebook_test_last_paused(&fix_run, &head, &paused));
    CHECK_EQ_U64(test, paused.why, EXPLORE_PAUSE_LIMIT);
    CHECK_EQ_U64(test, explorebook_test_book(&fix_run)->limit_paused, 1);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&fix_run), 1));
}

static void t_deferred_sim_limit_on_found(ctest_t *test) {
    explorebook_test_found_args find_args = {.version = 1, .cause = 9300, .rule_part = 55, .target = 1, .steps = 12,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "sim_limit"};
    prepare_deferred_sim_at_limit(test, &find_args);
    CHECK(test, explorebook_test_found(&fix_run, &find_args) != 0);
    assert_sim_limit_reached(test);
}

static void t_deferred_sim_limit_on_found_again(ctest_t *test) {
    explorebook_test_found_args find_args = {.version = 1, .cause = 9300, .rule_part = 55, .target = 1, .steps = 12,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                             .rule_text = "sim_limit"};
    explorebook_test_again_args again_args = {.version = 1, .cause = 9300, .target = 1, .times = 1};
    prepare_deferred_sim_at_limit(test, &find_args);
    CHECK(test, explorebook_test_found_again(&fix_run, &again_args) == EVTEST_OK);
    assert_sim_limit_reached(test);
}

static void t_versions_full_leaves_no_ghost_target(ctest_t *test) {
    explorebook_test_target_args tgt = {.rank = EXPLORE_RANK_NEW, .kind = EXPLORE_KIND_RANDOM_INPUT, .is_on = 1,
                                        .target = 1, .project = 2, .name = "shop"};
    explorebook_test_open_base(&fix_run, &fix_first, NULL);
    for (uint32_t idx = 2; idx <= EXPLOREBOOK_MAX_VERSIONS; idx++) {
        tgt.version = idx;
        tgt.good_version = idx;
        tgt.app_first = idx;
        CHECK(test, explorebook_test_target(&fix_run, &tgt) == EVTEST_OK);
    }
    tgt.version = EXPLOREBOOK_MAX_VERSIONS + 1;
    tgt.good_version = EXPLOREBOOK_MAX_VERSIONS + 1;
    tgt.app_first = EXPLOREBOOK_MAX_VERSIONS + 1;
    tgt.target = 2;
    tgt.name = "ghost";
    CHECK(test, explorebook_test_target(&fix_run, &tgt) == EVTEST_OK);
    CHECK(test, explorebook_find_version(explorebook_test_book(&fix_run), EXPLOREBOOK_MAX_VERSIONS + 1) == NULL);
    CHECK(test, explorebook_find_target(explorebook_test_book(&fix_run), 2) == NULL);
}

static void t_targets_full_leaves_no_ghost_version(ctest_t *test) {
    explorebook_test_switch_args stop = {.answer_to = 4, .person = 1, .is_on = 0, .caller = EXPLORE_CALLER_PERSON};
    explorebook_test_target_args tgt = fix_first;
    explorebook_test_open_base(&fix_run, &fix_first, NULL);
    for (stop.target = 2; stop.target <= EXPLOREBOOK_MAX_TARGETS; stop.target++) {
        CHECK(test, explorebook_test_switch(&fix_run, &stop) == EVTEST_OK);
    }
    tgt.version = 2;
    tgt.app_first = 2;
    tgt.target = EXPLOREBOOK_MAX_TARGETS + 1;
    CHECK(test, explorebook_test_target(&fix_run, &tgt) == EVTEST_OK);
    CHECK(test, explorebook_find_target(explorebook_test_book(&fix_run), EXPLOREBOOK_MAX_TARGETS + 1) == NULL);
    CHECK(test, explorebook_find_version(explorebook_test_book(&fix_run), 2) == NULL);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&fix_run, EXPLOREBOOK_BIND_REFUSED), 0);
    CHECK(test, explorebook_test_switch(&fix_run, &stop) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&fix_run, EXPLOREBOOK_BIND_REFUSED), 1);
    CHECK_EQ_U64(test, explorebook_test_book(&fix_run)->last_refused_reason, EXPLORE_REFUSED_VERSIONS_FULL);
}

static void assert_close_contradicts(ctest_t *test, const explorebook_test_closed_args *bad) {
    ev_head head;
    explore_refused refused;
    CHECK(test, explorebook_test_close_case(&fix_run, bad) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&fix_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&fix_run), bad->case_number) != NULL);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&fix_run), 9095)->has_open, 1);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&fix_run), 1));
}

static void t_mismatched_case_close_keeps_open_case(ctest_t *test) {
    explorebook_test_simple_case_args cargs = {.version = 1, .cause = 9095, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 1};
    open_fix_base();
    uint64_t open_seq = explorebook_test_open_simple_case(&fix_run, &cargs);
    CHECK(test, open_seq != 0);
    explorebook_test_closed_args bad = {.case_number = open_seq, .version = 1, .cause = 9096, .app_first = 1,
                                        .screens_first = 1, .target = 1, .project = 2,
                                        .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    assert_close_contradicts(test, &bad);
    CHECK(test, explorebook_find_cause(explorebook_test_book(&fix_run), 9096) == NULL);
    bad.cause = 9095;
    bad.version = 2;
    bad.target = 2;
    bad.project = 3;
    assert_close_contradicts(test, &bad);
    bad.version = 1;
    bad.target = 1;
    bad.project = 2;
    CHECK(test, explorebook_test_close_case(&fix_run, &bad) == EVTEST_OK);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&fix_run), open_seq) == NULL);
    CHECK(test, explorebook_target_is_on(explorebook_test_book(&fix_run), 1));
}

static void add_trial_targets(ctest_t *test) {
    explorebook_test_target_args ver3 = {.version = 3, .good_version = 12, .app_first = 3, .screens_first = 1,
                                         .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};
    explorebook_test_target_args ver4 = {.version = 4, .good_version = 13, .app_first = 4, .screens_first = 1,
                                         .target = 2, .project = 3, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "till"};
    open_fix_base();
    CHECK(test, explorebook_test_target(&fix_run, &ver3) == EVTEST_OK);
    CHECK(test, explorebook_test_target(&fix_run, &ver4) == EVTEST_OK);
}

static void t_rule_not_live_unfinished_checked_leaves_wait(ctest_t *test) {
    explorebook_test_switch_args pause_two = {.answer_to = 5, .target = 2, .person = 1, .is_on = 0,
                                              .caller = EXPLORE_CALLER_PERSON};
    explorebook_test_found_args find_one = {.version = 3, .cause = 9401, .rule_part = 77, .target = 1, .steps = 10,
                                            .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                            .rule_text = "trial_rule"};
    explorebook_test_found_args find_two = {.version = 4, .cause = 9402, .rule_part = 77, .target = 2, .steps = 10,
                                            .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                            .rule_text = "trial_rule"};
    add_trial_targets(test);
    uint64_t seq_one = explorebook_test_found(&fix_run, &find_one);
    explorebook_test_checked_args chk = {.find = seq_one, .cause = 9401, .steps = 4, .runs = 3, .came_back = 1,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 0, .digest_mark = 15,
                                         .list_bytes = 120};
    CHECK(test, explorebook_test_checked(&fix_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&fix_run), seq_one) == NULL);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&fix_run), 9401)->has_checked, 1);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&fix_run, EXPLOREBOOK_BIND_CASE_OPENED), 0);
    uint64_t seq_two = explorebook_test_found(&fix_run, &find_two);
    CHECK(test, explorebook_test_switch(&fix_run, &pause_two) == EVTEST_OK);
    chk.find = seq_two;
    chk.cause = 9402;
    CHECK(test, explorebook_test_checked(&fix_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&fix_run), seq_two) != NULL);
}

CTEST_SUITE("explorebook_fixes",
            {"deferred_sim_limit_on_found", t_deferred_sim_limit_on_found},
            {"deferred_sim_limit_on_found_again", t_deferred_sim_limit_on_found_again},
            {"versions_full_leaves_no_ghost_target", t_versions_full_leaves_no_ghost_target},
            {"targets_full_leaves_no_ghost_version", t_targets_full_leaves_no_ghost_version},
            {"mismatched_case_close_keeps_open_case", t_mismatched_case_close_keeps_open_case},
            {"rule_not_live_unfinished_checked_leaves_wait", t_rule_not_live_unfinished_checked_leaves_wait})
