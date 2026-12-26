#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/src/explorebook_part.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run memory_run;
static explorebook_test_opened_out memory_opened;

typedef enum { WAITING_THEN_FOUND = 0, CHECKED_THEN_FOUND, CHECKED_THEN_FOUND_AGAIN, FOUND_WAYS } found_way;

static evtest_rc tell_version(uint64_t version, bool is_on, bool live) {
    explorebook_test_target_args args = {.version = version, .good_version = version, .app_first = version,
                                         .screens_first = 1, .target = 1, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = is_on ? 1 : 0, .live = live ? 1 : 0,
                                         .name = "shop"};
    if (!is_on) args.rank = EXPLORE_RANK_REST;
    return explorebook_test_target(&memory_run, &args);
}

static uint64_t send_find(uint64_t version, uint64_t cause, uint64_t rule_part) {
    explorebook_test_found_args args = {.version = version, .cause = cause, .rule_part = rule_part, .target = 1,
                                        .steps = 9, .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                        .rule_text = "focus"};
    return explorebook_test_found(&memory_run, &args);
}

static evtest_rc send_checked(uint64_t find, uint64_t cause, uint8_t came_back) {
    explorebook_test_checked_args args = {.find = find, .cause = cause, .steps = 3, .runs = 3, .came_back = came_back,
                                          .end = EXPLORE_END_ALL_RUNS, .finished = 1};
    return explorebook_test_checked(&memory_run, &args);
}

static evtest_rc send_again(uint64_t version, uint64_t cause, uint32_t times) {
    explorebook_test_again_args args = {.version = version, .cause = cause, .target = 1, .times = times};
    return explorebook_test_found_again(&memory_run, &args);
}

static void judge_a_thousand(uint64_t version, uint64_t rule_part) {
    explorebook_rule_ref ref = {.rule_part = rule_part, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_promote_rule(&memory_run, version, &ref);
}

static const explorebook_rule_row *rule_of(uint64_t rule_part) {
    explorebook_rule_ref ref = {.rule_part = rule_part, .rule_family = EXPLORE_FAMILY_PLATFORM};
    return explorebook_find_rule(explorebook_test_book(&memory_run), &ref);
}

static void open_memory_base(void) {
    explorebook_test_open_base(&memory_run, NULL, NULL);
    (void)tell_version(1, true, true);
    judge_a_thousand(1, 55);
}

static void find_in_two_versions(ctest_t *test, found_way way) {
    open_memory_base();
    CHECK(test, tell_version(2, true, false) == EVTEST_OK);
    CHECK(test, tell_version(3, true, false) == EVTEST_OK);
    uint64_t find = send_find(2, 700, 90);
    if (way != WAITING_THEN_FOUND) CHECK(test, send_checked(find, 700, 3) == EVTEST_OK);
    if (way == CHECKED_THEN_FOUND_AGAIN) CHECK(test, send_again(3, 700, 5) == EVTEST_OK);
    else CHECK(test, send_find(3, 700, 90) != 0);
}

static void t_r8_every_version_with_a_find_of_a_rule_on_trial_counts(ctest_t *test) {
    ev_head head;
    explore_rule_changed changed = {.find = 0};
    for (found_way way = WAITING_THEN_FOUND; way < FOUND_WAYS; way++) {
        find_in_two_versions(test, way);
        CHECK(test, tell_version(3, true, true) == EVTEST_OK);
        CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_WAITS);
        CHECK(test, explorebook_test_last_rule_changed(&memory_run, &head, &changed));
        CHECK(test, changed.find != 0);
        judge_a_thousand(3, 90);
        CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_WAITS);
    }
}

static void t_r8_the_person_is_shown_the_find_of_the_live_version(ctest_t *test) {
    ev_head head;
    explore_rule_changed changed = {.find = 0};
    open_memory_base();
    CHECK(test, tell_version(2, true, false) == EVTEST_OK);
    CHECK(test, tell_version(3, true, false) == EVTEST_OK);
    uint64_t find = send_find(2, 700, 90);
    CHECK(test, send_find(3, 701, 90) != 0);
    CHECK(test, tell_version(2, true, true) == EVTEST_OK);
    CHECK(test, explorebook_test_last_rule_changed(&memory_run, &head, &changed));
    CHECK_EQ_U64(test, changed.find, find);
}

static void t_r8_a_find_for_a_full_list_speaks_against_its_rule(ctest_t *test) {
    open_memory_base();
    CHECK(test, tell_version(2, true, false) == EVTEST_OK);
    for (uint64_t cause = 1000; cause < 1000 + EXPLOREBOOK_MAX_WAITS; cause++) CHECK(test, send_find(1, cause, 55) != 0);
    CHECK(test, send_find(2, 700, 90) != 0);
    CHECK(test, explorebook_find_cause(explorebook_test_book(&memory_run), 700) == NULL);
    CHECK(test, tell_version(2, true, true) == EVTEST_OK);
    CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_WAITS);
}

static void t_r8_a_person_who_starts_the_trial_again_forgets_the_finds(ctest_t *test) {
    explorebook_test_said_args said = {.rule_part = 90, .person = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                       .say = EXPLORE_SAY_TRIAL, .caller = EXPLORE_CALLER_PERSON};
    find_in_two_versions(test, WAITING_THEN_FOUND);
    CHECK(test, send_find(3, 701, 90) != 0);
    CHECK(test, tell_version(2, true, true) == EVTEST_OK);
    CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_WAITS);
    CHECK(test, explorebook_test_rule_said(&memory_run, &said) == EVTEST_OK);
    CHECK(test, tell_version(3, true, true) == EVTEST_OK);
    CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_TRIAL);
    judge_a_thousand(3, 90);
    CHECK_EQ_U64(test, rule_of(90)->state, EXPLORE_STATE_LIVE);
}

static void t_the_rule_of_the_find_goes_to_a_person(ctest_t *test) {
    ev_head head;
    explore_rule_changed changed = {.find = 0};
    open_memory_base();
    CHECK(test, tell_version(3, true, false) == EVTEST_OK);
    CHECK(test, send_find(3, 710, 71) != 0);
    uint64_t find = send_find(1, 710, 72);
    CHECK(test, find != 0);
    CHECK_EQ_U64(test, rule_of(71)->state, EXPLORE_STATE_TRIAL);
    CHECK_EQ_U64(test, rule_of(72)->state, EXPLORE_STATE_WAITS);
    CHECK(test, explorebook_test_last_rule_changed(&memory_run, &head, &changed));
    CHECK_EQ_U64(test, changed.rule_part, 72);
    CHECK_EQ_U64(test, changed.find, find);
}

static explore_paused pause_at(ctest_t *test, uint32_t occurrence) {
    explore_paused paused = {.why = 0};
    explorebook_test_found_event event = {.slot = EXPLOREBOOK_BIND_PAUSED, .occurrence = occurrence};
    bool is_there = explorebook_test_find_slot(&memory_run, &event);
    CHECK(test, is_there);
    if (is_there) memcpy(&paused, event.payload, sizeof paused);
    return paused;
}

static void t_a_pause_carries_the_number_of_its_case(ctest_t *test) {
    explorebook_test_limit_args one = {.answer_to = 1, .limit = 1, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    open_memory_base();
    CHECK(test, explorebook_test_limit(&memory_run, &one) == EVTEST_OK);
    uint32_t before = explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_PAUSED);
    CHECK(test, send_checked(send_find(1, 790, 55), 790, 1) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&memory_run, &memory_opened));
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_PAUSED), before + 2);
    explore_paused first = pause_at(test, before);
    explore_paused second = pause_at(test, before + 1);
    CHECK_EQ_U64(test, first.why, EXPLORE_PAUSE_SIMULATION);
    CHECK_EQ_U64(test, first.case_number, memory_opened.head.seq);
    CHECK_EQ_U64(test, second.why, EXPLORE_PAUSE_LIMIT);
    CHECK_EQ_U64(test, second.case_number, 0);
    CHECK_EQ_U64(test, second.cases, 1);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&memory_run), first.case_number) != NULL);
}

static void t_a_case_that_comes_back_counts_from_its_own_finds(ctest_t *test) {
    ev_head head;
    explore_case_seen seen = {.times = 0};
    explorebook_test_closed_args args = {.version = 1, .cause = 720, .app_first = 1, .screens_first = 1, .target = 1,
                                         .project = 2, .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    open_memory_base();
    CHECK(test, send_checked(send_find(1, 720, 55), 720, 3) == EVTEST_OK);
    CHECK(test, explorebook_test_last_opened(&memory_run, &memory_opened));
    CHECK(test, send_again(1, 720, 11) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_CASE_SEEN), 1);
    args.case_number = memory_opened.head.seq;
    CHECK(test, explorebook_test_close_case(&memory_run, &args) == EVTEST_OK);
    CHECK(test, tell_version(3, true, false) == EVTEST_OK);
    CHECK(test, send_checked(send_find(3, 720, 55), 720, 3) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_CASE_OPENED), 2);
    CHECK(test, send_again(3, 720, 8) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_CASE_SEEN), 1);
    CHECK(test, send_again(3, 720, 1) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_CASE_SEEN), 2);
    CHECK(test, explorebook_test_last_case_seen(&memory_run, &head, &seen));
    CHECK_EQ_U64(test, seen.times, 10);
}

static bool knows_version(uint64_t version) {
    return explorebook_find_version(explorebook_test_book(&memory_run), version) != NULL;
}

static void name_three_versions(ctest_t *test) {
    for (uint64_t version = 2; version <= 4; version++) CHECK(test, tell_version(version, true, false) == EVTEST_OK);
    CHECK(test, send_find(2, 802, 55) != 0);
    CHECK(test, send_checked(send_find(3, 803, 90), 803, 3) == EVTEST_OK);
    CHECK(test, send_checked(send_find(4, 804, 55), 804, 3) == EVTEST_OK);
}

static void t_a_version_that_nothing_names_gives_its_place(ctest_t *test) {
    open_memory_base();
    name_three_versions(test);
    for (uint64_t version = 2; version <= EXPLOREBOOK_MAX_VERSIONS; version++) {
        CHECK(test, tell_version(version, false, false) == EVTEST_OK);
    }
    CHECK(test, knows_version(5));
    CHECK(test, tell_version(EXPLOREBOOK_MAX_VERSIONS + 1, true, true) == EVTEST_OK);
    CHECK(test, knows_version(EXPLOREBOOK_MAX_VERSIONS + 1));
    CHECK(test, !knows_version(5));
    for (uint64_t version = 1; version <= 4; version++) CHECK(test, knows_version(version));
    CHECK(test, send_find(EXPLOREBOOK_MAX_VERSIONS + 1, 805, 55) != 0);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&memory_run, EXPLOREBOOK_BIND_REFUSED), 0);
}

static bool knows_target(uint32_t target) {
    return explorebook_find_target(explorebook_test_book(&memory_run), target) != NULL;
}

static evtest_rc tell_target(uint32_t target, bool is_on) {
    explorebook_test_target_args args = {.version = target, .good_version = target, .app_first = target,
                                         .screens_first = 1, .target = target, .project = 2, .rank = EXPLORE_RANK_NEW,
                                         .kind = EXPLORE_KIND_EXPLORER, .is_on = is_on ? 1 : 0, .name = "shop"};
    if (!is_on) args.rank = EXPLORE_RANK_REST;
    return explorebook_test_target(&memory_run, &args);
}

static void fill_the_targets(ctest_t *test) {
    explorebook_test_switch_args stop = {.answer_to = 4, .target = 2, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_switch(&memory_run, &stop) == EVTEST_OK);
    for (uint32_t target = 2; target <= EXPLOREBOOK_MAX_TARGETS; target++) {
        CHECK(test, tell_target(target, false) == EVTEST_OK);
    }
}

static void t_a_target_without_a_version_on_gives_its_place(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 55, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explore_judged_row row = {.rule_part = 55, .times = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                              .state = EXPLORE_RULE_LOOKED};
    explorebook_test_judged_args judged = {.version = 3, .target = 3, .rows = &row, .count = 1};
    open_memory_base();
    fill_the_targets(test);
    CHECK(test, explorebook_test_judged(&memory_run, &judged) == EVTEST_OK);
    CHECK(test, tell_target(EXPLOREBOOK_MAX_TARGETS + 1, true) == EVTEST_OK);
    const explorebook_book *book = explorebook_test_book(&memory_run);
    CHECK(test, knows_target(EXPLOREBOOK_MAX_TARGETS + 1) && knows_target(1) && knows_target(2));
    CHECK(test, !knows_target(3) && !knows_version(3));
    uint32_t slot = explorebook_target_index(book, EXPLOREBOOK_MAX_TARGETS + 1);
    CHECK_EQ_U64(test, explorebook_get_coverage(book, slot, explorebook_rule_index(book, &ref)), 0);
}

CTEST_SUITE("explorebook_memory",
            {"r8_every_version_with_a_find_of_a_rule_on_trial_counts",
             t_r8_every_version_with_a_find_of_a_rule_on_trial_counts},
            {"r8_the_person_is_shown_the_find_of_the_live_version",
             t_r8_the_person_is_shown_the_find_of_the_live_version},
            {"r8_a_find_for_a_full_list_speaks_against_its_rule",
             t_r8_a_find_for_a_full_list_speaks_against_its_rule},
            {"r8_a_person_who_starts_the_trial_again_forgets_the_finds",
             t_r8_a_person_who_starts_the_trial_again_forgets_the_finds},
            {"the_rule_of_the_find_goes_to_a_person", t_the_rule_of_the_find_goes_to_a_person},
            {"a_pause_carries_the_number_of_its_case", t_a_pause_carries_the_number_of_its_case},
            {"a_case_that_comes_back_counts_from_its_own_finds", t_a_case_that_comes_back_counts_from_its_own_finds},
            {"a_version_that_nothing_names_gives_its_place", t_a_version_that_nothing_names_gives_its_place},
            {"a_target_without_a_version_on_gives_its_place", t_a_target_without_a_version_on_gives_its_place})
