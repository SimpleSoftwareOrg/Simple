#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run refused_run;
static explorebook_book book_before;
static explorebook_book book_after;
static explore_judged_row full_rows[EXPLORE_JUDGED_MOST];

static const explorebook_test_target_args shop = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args till = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 1, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "till"};

static const explorebook_test_simple_case_args case_of_55 = {
    .version = 1, .cause = 800, .rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
    .runs = 3, .came_back = 3};

static void open_refused_base(void) {
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&refused_run, &shop, &till);
    explorebook_test_promote_rule(&refused_run, 1, &ref);
}

static void fill_the_rules(void) {
    explorebook_test_judged_args args = {.version = 1, .target = 1, .rows = full_rows, .count = EXPLORE_JUDGED_MOST - 1};
    for (uint32_t index = 0; index < EXPLORE_JUDGED_MOST - 1; index++) {
        full_rows[index] = (explore_judged_row){.rule_part = 1000 + index, .times = 1, .state = EXPLORE_RULE_LOOKED,
                                                .rule_family = EXPLORE_FAMILY_PLATFORM};
    }
    (void)explorebook_test_judged(&refused_run, &args);
}

static uint64_t send_find(uint64_t version, uint64_t cause, uint64_t rule_part) {
    explorebook_test_found_args args = {.version = version, .cause = cause, .rule_part = rule_part, .target = 1,
                                        .steps = 9, .rule_family = EXPLORE_FAMILY_PLATFORM, .way = EXPLORE_WAY_USED,
                                        .rule_text = "focus"};
    return explorebook_test_found(&refused_run, &args);
}

static void remember_the_book(void) {
    memcpy(&book_before, explorebook_test_book(&refused_run), sizeof book_before);
}

static void check_nothing_but_a_refusal(ctest_t *test, uint8_t reason) {
    ev_head head;
    explore_refused refused = {.reason = 0};
    memcpy(&book_after, explorebook_test_book(&refused_run), sizeof book_after);
    CHECK_EQ_U64(test, book_after.refused_count, book_before.refused_count + 1);
    CHECK(test, explorebook_test_last_refused(&refused_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, reason);
    book_after.refused_count = book_before.refused_count;
    book_after.last_refused_reason = book_before.last_refused_reason;
    CHECK(test, memcmp(&book_after, &book_before, sizeof book_after) == 0);
}

static void t_a_judged_of_a_strange_version_changes_nothing(ctest_t *test) {
    explore_judged_row row = {.rule_part = 60, .times = 5, .rule_family = EXPLORE_FAMILY_PLATFORM,
                              .state = EXPLORE_RULE_LOOKED};
    explorebook_test_judged_args args = {.version = 999, .target = 77, .rows = &row, .count = 1};
    open_refused_base();
    remember_the_book();
    CHECK(test, explorebook_test_judged(&refused_run, &args) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_VERSION_NOT_KNOWN);
    args.version = 1;
    remember_the_book();
    CHECK(test, explorebook_test_judged(&refused_run, &args) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_CONTRADICTS);
}

static void t_a_find_of_another_target_changes_nothing(ctest_t *test) {
    open_refused_base();
    remember_the_book();
    CHECK(test, send_find(2, 780, 55) != 0);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_CONTRADICTS);
}

static void t_a_find_without_a_place_for_its_rule_changes_nothing(ctest_t *test) {
    open_refused_base();
    fill_the_rules();
    remember_the_book();
    CHECK(test, send_find(1, 801, 9999) != 0);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_RULES_FULL);
}

static void t_words_without_a_place_for_their_rule_are_refused(ctest_t *test) {
    explorebook_test_named_args named = {.version = 1, .rule_part = 9999, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                         .rule_text = "focus", .sentence = "The focus comes back."};
    open_refused_base();
    fill_the_rules();
    remember_the_book();
    CHECK(test, explorebook_test_rule_named(&refused_run, &named) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_RULES_FULL);
}

static void t_words_told_with_a_version_of_another_target_are_refused(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 71, .target = 1, .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP};
    explorebook_test_named_args named = {.version = 2, .rule_part = 71, .target = 1, .rule_number = 3,
                                         .rule_family = EXPLORE_FAMILY_APP, .rule_text = "shop.payments",
                                         .sentence = "Payments never exceed the price."};
    open_refused_base();
    remember_the_book();
    CHECK(test, explorebook_test_rule_named(&refused_run, &named) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_CONTRADICTS);
    named.version = 1;
    uint64_t own_words = evtest_next_seq(&refused_run.kit.bench);
    CHECK(test, explorebook_test_rule_named(&refused_run, &named) == EVTEST_OK);
    const explorebook_rule_row *rule = explorebook_find_rule(explorebook_test_book(&refused_run), &ref);
    CHECK(test, rule != NULL && rule->named_seq == own_words);
}

static void t_a_case_closed_with_a_version_of_another_target_stays_open(ctest_t *test) {
    explorebook_test_closed_args args = {.version = 2, .cause = 800, .target = 1, .project = 2,
                                         .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    open_refused_base();
    args.case_number = explorebook_test_open_simple_case(&refused_run, &case_of_55);
    CHECK(test, args.case_number != 0);
    remember_the_book();
    CHECK(test, explorebook_test_close_case(&refused_run, &args) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_CONTRADICTS);
    args.version = 1;
    CHECK(test, explorebook_test_close_case(&refused_run, &args) == EVTEST_OK);
    CHECK(test, explorebook_find_open_case(explorebook_test_book(&refused_run), args.case_number) == NULL);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&refused_run), 800)->close_app_first, 1);
}

static void t_a_find_that_the_full_list_refuses_leaves_no_cause(ctest_t *test) {
    explorebook_test_again_args again = {.version = 1, .cause = 4000, .target = 1, .times = 9};
    open_refused_base();
    for (uint64_t cause = 1000; cause < 1000 + EXPLOREBOOK_MAX_WAITS; cause++) CHECK(test, send_find(1, cause, 55) != 0);
    remember_the_book();
    CHECK(test, send_find(1, 4000, 55) != 0);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_LIST_FULL);
    remember_the_book();
    CHECK(test, explorebook_test_found_again(&refused_run, &again) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_NEEDS_FOLDER);
}

static uint64_t close_the_case(ctest_t *test) {
    explorebook_test_closed_args args = {.version = 1, .cause = 800, .app_first = 1, .screens_first = 1, .target = 1,
                                         .project = 2, .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    args.case_number = explorebook_test_open_simple_case(&refused_run, &case_of_55);
    CHECK(test, args.case_number != 0);
    CHECK(test, explorebook_test_close_case(&refused_run, &args) == EVTEST_OK);
    return args.case_number;
}

static void t_found_again_of_a_closed_cause_needs_a_folder_in_a_newer_version(ctest_t *test) {
    explorebook_test_target_args newer = shop;
    explorebook_test_again_args again = {.version = 1, .cause = 800, .target = 1, .times = 4};
    newer.version = 3;
    newer.app_first = 3;
    open_refused_base();
    CHECK(test, close_the_case(test) != 0);
    CHECK(test, explorebook_test_target(&refused_run, &newer) == EVTEST_OK);
    CHECK(test, explorebook_test_found_again(&refused_run, &again) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&refused_run, EXPLOREBOOK_BIND_REFUSED), 0);
    CHECK_EQ_U64(test, explorebook_find_cause(explorebook_test_book(&refused_run), 800)->count, 5);
    again.version = 3;
    remember_the_book();
    CHECK(test, explorebook_test_found_again(&refused_run, &again) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_NEEDS_FOLDER);
}

static void t_a_rule_nobody_saw_can_be_said_live(ctest_t *test) {
    ev_head head;
    explore_rule_changed changed = {.state = 0};
    explorebook_test_said_args said = {.rule_part = 61, .person = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                       .say = EXPLORE_SAY_TRIAL, .caller = EXPLORE_CALLER_PERSON};
    open_refused_base();
    remember_the_book();
    CHECK(test, explorebook_test_rule_said(&refused_run, &said) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_IS_SO_ALREADY);
    said.say = EXPLORE_SAY_LIVE;
    CHECK(test, explorebook_test_rule_said(&refused_run, &said) == EVTEST_OK);
    CHECK(test, explorebook_test_last_rule_changed(&refused_run, &head, &changed));
    CHECK_EQ_U64(test, changed.rule_part, 61);
    CHECK_EQ_U64(test, changed.state, EXPLORE_STATE_LIVE);
    CHECK_EQ_U64(test, changed.state_before, EXPLORE_STATE_TRIAL);
    fill_the_rules();
    said.rule_part = 9999;
    remember_the_book();
    CHECK(test, explorebook_test_rule_said(&refused_run, &said) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_RULES_FULL);
}

static void t_a_case_of_another_rule_is_not_closed_by_a_wrong_rule(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 56, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_said_args said = {.rule_part = 56, .person = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                       .say = EXPLORE_SAY_OFF, .caller = EXPLORE_CALLER_PERSON, .with_reason = 1};
    open_refused_base();
    explorebook_test_promote_rule(&refused_run, 1, &ref);
    said.case_number = explorebook_test_open_simple_case(&refused_run, &case_of_55);
    remember_the_book();
    CHECK(test, explorebook_test_rule_said(&refused_run, &said) == EVTEST_OK);
    check_nothing_but_a_refusal(test, EXPLORE_REFUSED_CONTRADICTS);
}

CTEST_SUITE("explorebook_refused",
            {"a_judged_of_a_strange_version_changes_nothing", t_a_judged_of_a_strange_version_changes_nothing},
            {"a_find_of_another_target_changes_nothing", t_a_find_of_another_target_changes_nothing},
            {"a_find_without_a_place_for_its_rule_changes_nothing",
             t_a_find_without_a_place_for_its_rule_changes_nothing},
            {"words_without_a_place_for_their_rule_are_refused", t_words_without_a_place_for_their_rule_are_refused},
            {"words_told_with_a_version_of_another_target_are_refused",
             t_words_told_with_a_version_of_another_target_are_refused},
            {"a_case_closed_with_a_version_of_another_target_stays_open",
             t_a_case_closed_with_a_version_of_another_target_stays_open},
            {"a_find_that_the_full_list_refuses_leaves_no_cause", t_a_find_that_the_full_list_refuses_leaves_no_cause},
            {"found_again_of_a_closed_cause_needs_a_folder_in_a_newer_version",
             t_found_again_of_a_closed_cause_needs_a_folder_in_a_newer_version},
            {"a_rule_nobody_saw_can_be_said_live", t_a_rule_nobody_saw_can_be_said_live},
            {"a_case_of_another_rule_is_not_closed_by_a_wrong_rule",
             t_a_case_of_another_rule_is_not_closed_by_a_wrong_rule})
