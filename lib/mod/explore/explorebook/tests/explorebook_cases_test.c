#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run case_run;
static explorebook_test_opened_out opened_out;

static const explorebook_test_target_args shop_target = {
    .version = 1, .good_version = 40, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args till_target = {
    .version = 2, .good_version = 38, .app_first = 2, .screens_first = 1, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "till"};

static void open_shop_and_till(void) {
    explorebook_rule_ref app_ref = {.rule_part = 71, .target = 1, .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP};
    explorebook_rule_ref plat_ref = {.rule_part = 55, .target = 1, .rule_number = 0,
                                     .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&case_run, &shop_target, &till_target);
    explorebook_test_promote_rule(&case_run, 1, &app_ref);
    explorebook_test_promote_rule(&case_run, 1, &plat_ref);
}

static uint64_t open_plat_case(uint64_t version, uint64_t cause) {
    explorebook_test_simple_case_args args = {.version = version, .cause = cause, .rule_part = 55, .target = 1,
                                              .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3,
                                              .came_back = 3};
    return explorebook_test_open_simple_case(&case_run, &args);
}

static void t_a_find_without_its_recheck_opens_nothing(ctest_t *test) {
    explorebook_list_reason reason = EXPLOREBOOK_LIST_FULL;
    explorebook_list_ask ask = {.version = 1, .cause = 9001, .target = 1};
    ev_head head;
    explore_refused refused;
    open_shop_and_till();
    CHECK(test, explorebook_would_list(explorebook_test_book(&case_run), &ask, &reason));
    explorebook_test_found_args find_args = {.version = 1, .cause = 9001, .rule_part = 71, .target = 1, .steps = 214,
                                             .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP,
                                             .way = EXPLORE_WAY_USED, .rule_text = "shop.payments"};
    uint64_t first = explorebook_test_found(&case_run, &find_args);
    uint64_t second = explorebook_test_found(&case_run, &find_args);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_OPENED), 0);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&case_run), first) != NULL);
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&case_run), second) == NULL);
    CHECK(test, !explorebook_would_list(explorebook_test_book(&case_run), &ask, &reason));
    CHECK_EQ_U64(test, reason, EXPLOREBOOK_LIST_ALREADY_WAITING);
    explorebook_test_checked_args chk = {.find = first, .cause = 9001, .steps = 4, .runs = 3, .came_back = 3,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 12,
                                         .list_bytes = 480};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_OPENED), 1);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    CHECK_EQ_U64(test, opened_out.opened.find, first);
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&case_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_FIND_NOT_LISTED);
}

static void check_proof_fields(ctest_t *test, uint64_t find_seq) {
    uint8_t wanted[EXPLORE_DIGEST_BYTES];
    explorebook_test_fill_digest(wanted, 42);
    CHECK(test, explore_case_opened_sound(&opened_out.opened));
    CHECK_EQ_U64(test, opened_out.opened.find, find_seq);
    CHECK_EQ_U64(test, opened_out.opened.version, 1);
    CHECK_EQ_U64(test, opened_out.opened.good_version, 40);
    CHECK_EQ_U64(test, opened_out.opened.target, 1);
    CHECK_EQ_U64(test, opened_out.opened.project, 2);
    CHECK_EQ_U64(test, opened_out.opened.steps_before, 214);
    CHECK_EQ_U64(test, opened_out.opened.steps, 4);
    CHECK_EQ_U64(test, opened_out.opened.list_bytes, 480);
    CHECK_EQ_U64(test, opened_out.opened.about, EXPLORE_ABOUT_PRODUCT);
    CHECK_EQ_U64(test, opened_out.opened.rule_number, 3);
    CHECK_EQ_MEM(test, opened_out.opened.list_digest, EXPLORE_DIGEST_BYTES, wanted, EXPLORE_DIGEST_BYTES);
    CHECK_EQ_MEM(test, opened_out.tail, opened_out.opened.name_bytes, "shop", 4);
    CHECK_EQ_MEM(test, opened_out.tail + opened_out.opened.name_bytes, opened_out.opened.rule_bytes, "shop.payments", 13);
}

static void t_a_case_carries_its_proof(ctest_t *test) {
    open_shop_and_till();
    explorebook_test_found_args find_args = {.version = 1, .cause = 9002, .rule_part = 71, .target = 1, .steps = 214,
                                             .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP,
                                             .way = EXPLORE_WAY_USED, .rule_text = "shop.payments"};
    uint64_t find_seq = explorebook_test_found(&case_run, &find_args);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = 9002, .steps = 4, .runs = 3, .came_back = 3,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 42,
                                         .list_bytes = 480};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    check_proof_fields(test, find_seq);
}

static void t_r6_two_of_three_is_a_case_about_the_simulation_and_pauses_the_target(ctest_t *test) {
    ev_head head;
    explore_paused paused;
    open_shop_and_till();
    explorebook_test_found_args find_args = {.version = 2, .cause = 9010, .rule_part = 55, .target = 2, .steps = 33,
                                             .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                             .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    uint64_t find_seq = explorebook_test_found(&case_run, &find_args);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = 9011, .steps = 33, .runs = 3, .came_back = 2,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 19,
                                         .list_bytes = 450};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    CHECK_EQ_U64(test, opened_out.opened.about, EXPLORE_ABOUT_SIMULATION);
    CHECK_EQ_U64(test, opened_out.opened.cause, 9011);
    CHECK(test, explorebook_test_last_paused(&case_run, &head, &paused));
    CHECK_EQ_U64(test, paused.why, EXPLORE_PAUSE_SIMULATION);
    CHECK_EQ_U64(test, paused.is_on, 1);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&case_run), 2));
    CHECK(test, explorebook_target_is_on(explorebook_test_book(&case_run), 1));
    explorebook_test_closed_args close_args = {.case_number = opened_out.head.seq, .version = 2, .cause = 9011,
                                               .app_first = 2, .screens_first = 1, .target = 2, .project = 3,
                                               .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    CHECK(test, explorebook_test_last_paused(&case_run, &head, &paused));
    CHECK_EQ_U64(test, paused.is_on, 0);
    CHECK(test, explorebook_target_is_on(explorebook_test_book(&case_run), 2));
}

static void t_r7_a_hundred_finds_of_one_cause_are_one_case_and_two_notes(ctest_t *test) {
    explorebook_test_found_event event_out;
    explore_case_seen seen;
    explorebook_test_again_args again = {.version = 1, .target = 1, .cause = 9020, .times = 900};
    open_shop_and_till();
    CHECK(test, open_plat_case(1, 9020) != 0);
    explorebook_test_found_args find_args = {.version = 1, .cause = 9020, .rule_part = 55, .target = 1, .steps = 10,
                                             .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                             .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    for (uint32_t idx = 2; idx <= 100; idx++) CHECK(test, explorebook_test_found(&case_run, &find_args) != 0);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_OPENED), 1);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_SEEN), 2);
    event_out = (explorebook_test_found_event){.slot = EXPLOREBOOK_BIND_CASE_SEEN, .occurrence = 0};
    CHECK(test, explorebook_test_find_slot(&case_run, &event_out));
    memcpy(&seen, event_out.payload, sizeof seen);
    CHECK_EQ_U64(test, seen.times, 10);
    event_out.occurrence = 1;
    CHECK(test, explorebook_test_find_slot(&case_run, &event_out));
    memcpy(&seen, event_out.payload, sizeof seen);
    CHECK_EQ_U64(test, seen.times, 100);
    CHECK(test, explorebook_test_found_again(&case_run, &again) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_SEEN), 3);
    CHECK(test, explorebook_test_last_case_seen(&case_run, &event_out.head, &seen));
    CHECK_EQ_U64(test, seen.times, 1000);
}

static void t_a_cause_that_returns_names_its_old_case(ctest_t *test) {
    explorebook_test_target_args ver3 = {.version = 3, .good_version = 44, .app_first = 3, .screens_first = 1,
                                         .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};
    explorebook_test_target_args ver4 = {.version = 4, .good_version = 45, .app_first = 3, .screens_first = 2,
                                         .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};
    open_shop_and_till();
    uint64_t first_case = open_plat_case(1, 9030);
    CHECK(test, explorebook_test_target(&case_run, &ver3) == EVTEST_OK);
    explorebook_test_closed_args close_args = {.case_number = first_case, .version = 3, .cause = 9030,
                                               .app_first = 3, .screens_first = 1, .good_version = 44,
                                               .target = 1, .project = 2, .how = EXPLORE_HOW_REPAIRED,
                                               .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    CHECK(test, explorebook_test_target(&case_run, &ver4) == EVTEST_OK);
    CHECK(test, open_plat_case(4, 9030) != 0);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    CHECK_EQ_U64(test, opened_out.opened.before, first_case);
    CHECK_EQ_U64(test, opened_out.opened.version, 4);
}

static void t_a_late_find_on_an_old_version_opens_nothing(ctest_t *test) {
    explorebook_list_reason reason = EXPLOREBOOK_LIST_YES;
    explorebook_list_ask ask = {.version = 12, .cause = 9040, .target = 1};
    explorebook_test_target_args ver11 = {.version = 11, .good_version = 51, .app_first = 11, .screens_first = 8,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .name = "shop"};
    explorebook_test_target_args ver12 = {.version = 12, .good_version = 45, .app_first = 4, .screens_first = 12,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_LIVE,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};
    explorebook_test_target_args ver13 = {.version = 13, .good_version = 40, .app_first = 0, .screens_first = 12,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_LIVE,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};
    open_shop_and_till();
    (void)explorebook_test_target(&case_run, &ver11);
    (void)explorebook_test_target(&case_run, &ver12);
    (void)explorebook_test_target(&case_run, &ver13);
    uint64_t first_case = open_plat_case(1, 9040);
    explorebook_test_closed_args close_args = {.case_number = first_case, .version = 11, .cause = 9040,
                                               .app_first = 11, .screens_first = 8, .good_version = 51,
                                               .target = 1, .project = 2, .how = EXPLORE_HOW_REPAIRED,
                                               .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    CHECK(test, !explorebook_would_list(explorebook_test_book(&case_run), &ask, &reason));
    CHECK_EQ_U64(test, reason, EXPLOREBOOK_LIST_QUIET);
    CHECK(test, open_plat_case(12, 9040) == 0);
    CHECK(test, open_plat_case(13, 9040) == 0);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&case_run), 9040)->count, 3);
}

static void t_right_stays_quiet_for_app_only(ctest_t *test) {
    explorebook_test_target_args ver11 = {.version = 11, .good_version = 51, .app_first = 11, .screens_first = 8,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .name = "shop"};
    explorebook_test_target_args ver14 = {.version = 14, .good_version = 51, .app_first = 11, .screens_first = 14,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .name = "shop"};
    explorebook_test_target_args ver15 = {.version = 15, .good_version = 52, .app_first = 12, .screens_first = 14,
                                          .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                          .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .name = "shop"};
    open_shop_and_till();
    (void)explorebook_test_target(&case_run, &ver11);
    (void)explorebook_test_target(&case_run, &ver14);
    (void)explorebook_test_target(&case_run, &ver15);
    uint64_t first_case = open_plat_case(11, 9050);
    explorebook_test_closed_args close_args = {.case_number = first_case, .version = 11, .cause = 9050,
                                               .app_first = 11, .screens_first = 8, .said = 150,
                                               .target = 1, .project = 2, .person = 5,
                                               .how = EXPLORE_HOW_RIGHT, .quiet = EXPLORE_QUIET_UNTIL_NEWER_APP};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    CHECK(test, open_plat_case(14, 9050) == 0);
    CHECK(test, open_plat_case(15, 9050) != 0);
}

static void t_checked_simulation_stays_quiet_when_repaired(ctest_t *test) {
    open_shop_and_till();
    explorebook_test_found_args find1 = {.version = 1, .cause = 9060, .rule_part = 55, .target = 1, .steps = 20,
                                         .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                         .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    uint64_t seq1 = explorebook_test_found(&case_run, &find1);
    explorebook_test_checked_args chk = {.find = seq1, .cause = 9061, .steps = 20, .runs = 3, .came_back = 1,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 3,
                                         .list_bytes = 300};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    explorebook_test_closed_args close_args = {.case_number = opened_out.head.seq, .version = 1, .cause = 9061,
                                               .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
                                               .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    chk.find = explorebook_test_found(&case_run, &find1);
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_OPENED), 1);
    CHECK(test, explorebook_target_is_on(explorebook_test_book(&case_run), 1));
}

static void t_r7_counts_before_open_are_kept(ctest_t *test) {
    ev_head head;
    explore_case_seen seen;
    explorebook_test_found_args find_args = {.version = 1, .cause = 9080, .rule_part = 55, .target = 1, .steps = 12,
                                             .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                             .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    explorebook_test_again_args four = {.version = 1, .target = 1, .cause = 9080, .times = 4};
    explorebook_test_again_args seven = {.version = 1, .target = 1, .cause = 9080, .times = 7};
    open_shop_and_till();
    uint64_t find_seq = explorebook_test_found(&case_run, &find_args);
    CHECK(test, explorebook_test_found_again(&case_run, &four) == EVTEST_OK);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = 9080, .steps = 3, .runs = 3, .came_back = 3,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 6,
                                         .list_bytes = 200};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_found_again(&case_run, &seven) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&case_run), 9080)->count, 12);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&case_run, EXPLOREBOOK_BIND_CASE_SEEN), 1);
    CHECK(test, explorebook_test_last_case_seen(&case_run, &head, &seen));
    CHECK_EQ_U64(test, seen.times, 12);
}

static void check_other_cause_closed_not_wedged(ctest_t *test) {
    explorebook_list_reason reason = EXPLOREBOOK_LIST_FULL;
    explorebook_list_ask ask = {.version = 3, .cause = 9061, .target = 1};
    explorebook_test_target_args ver3 = {.version = 3, .good_version = 44, .app_first = 3, .screens_first = 1,
                                         .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};
    explorebook_test_found_args find1 = {.version = 1, .cause = 9060, .rule_part = 55, .target = 1, .steps = 20,
                                         .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                         .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    uint64_t seq1 = explorebook_test_found(&case_run, &find1);
    explorebook_test_checked_args chk = {.find = seq1, .cause = 9061, .steps = 20, .runs = 3, .came_back = 1,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 3,
                                         .list_bytes = 300};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    explorebook_test_closed_args close_args = {.case_number = opened_out.head.seq, .version = 1, .cause = 9061,
                                               .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
                                               .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&case_run, &close_args) == EVTEST_OK);
    chk.find = explorebook_test_found(&case_run, &find1);
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&case_run), 9061)->has_checked, 0);
    CHECK(test, explorebook_test_target(&case_run, &ver3) == EVTEST_OK);
    CHECK(test, explorebook_would_list(explorebook_test_book(&case_run), &ask, &reason));
    CHECK(test, open_plat_case(3, 9061) != 0);
}

static void check_other_cause_open_and_waiting(ctest_t *test) {
    CHECK(test, open_plat_case(1, 9071) != 0);
    explorebook_test_found_args other_tgt = {.version = 2, .cause = 9070, .rule_part = 55, .target = 2, .steps = 15,
                                             .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                             .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    uint64_t seq_other = explorebook_test_found(&case_run, &other_tgt);
    explorebook_test_checked_args chk_open = {.find = seq_other, .cause = 9071, .steps = 5, .runs = 3, .came_back = 1,
                                              .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 4,
                                              .list_bytes = 90};
    CHECK(test, explorebook_test_checked(&case_run, &chk_open) == EVTEST_OK);
    const explorebook_cause_row *open_row = explorebook_find_cause(explorebook_test_book(&case_run), 9071);
    CHECK_EQ_U64(test, open_row->target, 1);
    CHECK_EQ_U64(test, open_row->last_find_version, 1);
    CHECK_EQ_U64(test, open_row->has_checked, 0);
    explorebook_test_found_args waiting = {.version = 2, .cause = 9201, .rule_part = 55, .target = 2, .steps = 20,
                                           .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                           .way = EXPLORE_WAY_USED, .rule_text = "wait_two"};
    explorebook_test_found_args cross = {.version = 1, .cause = 9200, .rule_part = 55, .target = 1, .steps = 15,
                                         .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                         .way = EXPLORE_WAY_USED, .rule_text = "wait_one"};
    CHECK(test, explorebook_test_found(&case_run, &waiting) != 0);
    chk_open.find = explorebook_test_found(&case_run, &cross);
    chk_open.cause = 9201;
    CHECK(test, explorebook_test_checked(&case_run, &chk_open) == EVTEST_OK);
    const explorebook_cause_row *wait_row = explorebook_find_cause(explorebook_test_book(&case_run), 9201);
    CHECK(test, !(wait_row->has_open != 0 && wait_row->has_wait != 0));
}

static void t_second_found_keeps_first_wait_metadata(ctest_t *test) {
    explorebook_test_found_args first_args = {.version = 1, .cause = 9092, .rule_part = 55, .target = 1, .steps = 214,
                                              .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                              .way = EXPLORE_WAY_USED, .rule_text = "first_rule"};
    explorebook_test_found_args second_args = {.version = 2, .cause = 9092, .rule_part = 55, .target = 2, .steps = 999,
                                               .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                               .way = EXPLORE_WAY_USED, .rule_text = "second_rule"};
    open_shop_and_till();
    uint64_t first = explorebook_test_found(&case_run, &first_args);
    uint64_t second = explorebook_test_found(&case_run, &second_args);
    CHECK(test, first != 0 && second != 0 && second != first);
    explorebook_test_checked_args chk = {.find = first, .cause = 9092, .steps = 4, .runs = 3, .came_back = 3,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 12,
                                         .list_bytes = 480};
    CHECK(test, explorebook_test_checked(&case_run, &chk) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&case_run, &opened_out));
    CHECK_EQ_U64(test, opened_out.opened.find, first);
    CHECK_EQ_U64(test, opened_out.opened.version, 1);
    CHECK_EQ_U64(test, opened_out.opened.target, 1);
    CHECK_EQ_U64(test, opened_out.opened.steps_before, 214);
    CHECK_EQ_MEM(test, opened_out.tail + opened_out.opened.name_bytes, opened_out.opened.rule_bytes, "first_rule", 10);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&case_run), 9092)->count, 2);
}

static void t_checked_other_cause_guards_existing_states(ctest_t *test) {
    open_shop_and_till();
    check_other_cause_closed_not_wedged(test);
    check_other_cause_open_and_waiting(test);
}

CTEST_SUITE("explorebook_cases",
            {"a_find_without_its_recheck_opens_nothing", t_a_find_without_its_recheck_opens_nothing},
            {"a_case_carries_its_proof", t_a_case_carries_its_proof},
            {"r6_two_of_three_is_simulation_and_pauses_target",
             t_r6_two_of_three_is_a_case_about_the_simulation_and_pauses_the_target},
            {"r7_a_hundred_finds_of_one_cause_are_one_case_and_two_notes",
             t_r7_a_hundred_finds_of_one_cause_are_one_case_and_two_notes},
            {"r7_counts_before_open_are_kept", t_r7_counts_before_open_are_kept},
            {"a_cause_that_returns_names_its_old_case", t_a_cause_that_returns_names_its_old_case},
            {"a_late_find_on_an_old_version_opens_nothing", t_a_late_find_on_an_old_version_opens_nothing},
            {"right_stays_quiet_for_app_only", t_right_stays_quiet_for_app_only},
            {"checked_simulation_stays_quiet_when_repaired", t_checked_simulation_stays_quiet_when_repaired},
            {"checked_other_cause_guards_existing_states", t_checked_other_cause_guards_existing_states},
            {"second_found_keeps_first_wait_metadata", t_second_found_keeps_first_wait_metadata})
