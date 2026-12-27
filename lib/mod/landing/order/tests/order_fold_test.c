#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/order/src/order_part.h"

enum { ONE = 1, CHANGE = 5, LATEST = 7, SINCE = 100, START_S = 1798100000 };

static order_book book;
static const uint8_t tree[LANDING_DIGEST_BYTES] = {4};
static const uint8_t another_tree[LANDING_DIGEST_BYTES] = {9};

static ev_head head_at(uint64_t seq) {
    return (ev_head){.seq = seq, .time_us = (int64_t)START_S * 1000000};
}

static void begin(void) {
    landing_offered offered = {.change = CHANGE, .version = 2, .project = ONE};
    ev_head head = head_at(SINCE);
    memset(&book, 0, sizeof book);
    order_book_on_offered(&book, &head, &offered);
    book.lines[0] = (order_line){.project = ONE, .landing = LATEST, .since = SINCE};
}

static uint64_t tried_in(uint64_t wanted, uint32_t version, uint32_t on_landing, uint8_t steps) {
    landing_fitted fitted = {.wanted = wanted, .change = CHANGE, .version = version, .on_landing = on_landing,
                             .result = LANDING_FITTED_FITS, .steps = steps, .protected = LANDING_GUARD_NOBODY};
    ev_head head = head_at(SINCE + 50);
    begin();
    order_book_on_fitted(&book, &head, &fitted);
    return book.changes[0].tried;
}

static uint64_t tried_after(uint64_t wanted, uint32_t version, uint32_t on_landing) {
    return tried_in(wanted, version, on_landing, 1);
}

static void t_a_trial_of_several_changes_counts_for_none(ctest_t *test) {
    CHECK_EQ_U64(test, tried_in(SINCE + 1, 2, LATEST, 1), SINCE + 1);
    CHECK_EQ_U64(test, tried_in(SINCE + 1, 2, LATEST, 2), 0);
}

static void t_a_check_has_its_number_in_its_project(ctest_t *test) {
    static const landing_check_named rows[] = {{.key = 11, .check = 1, .project = ONE}, {.key = 11, .check = 2, .project = ONE + 1}};
    ev_head head = head_at(SINCE + 1);
    begin();
    order_book_on_check_named(&book, &head, &rows[0]);
    CHECK_EQ_U64(test, order_check_of(&book, 11, ONE + 1), 0);
    order_book_on_check_named(&book, &head, &rows[1]);
    CHECK_EQ_U64(test, order_check_of(&book, 11, ONE), 1);
    CHECK_EQ_U64(test, order_check_of(&book, 11, ONE + 1), 2);
}

static void t_only_a_trial_on_the_latest_of_now_counts(ctest_t *test) {
    CHECK_EQ_U64(test, tried_after(SINCE + 1, 2, LATEST), SINCE + 1);
    CHECK_EQ_U64(test, tried_after(SINCE, 2, LATEST), 0);
    CHECK_EQ_U64(test, tried_after(SINCE + 1, 2, LATEST - 1), 0);
    CHECK_EQ_U64(test, tried_after(SINCE + 1, 1, LATEST), 0);
}

static void t_a_word_about_an_old_version_changes_nothing(ctest_t *test) {
    ev_head head = head_at(SINCE + 1);
    static const landing_joined joined = {.change = CHANGE, .version = 1, .seat = 3};
    landing_held held = {.change = CHANGE, .version = 1, .why = LANDING_HELD_NO_FIT};
    landing_left left = {.change = CHANGE, .version = 1, .why = LANDING_LEFT_RED};
    begin();
    order_book_on_joined(&book, &head, &joined);
    order_book_on_held(&book, &head, &held);
    order_book_on_left(&book, &head, &left);
    CHECK_EQ_U64(test, book.changes[0].change, CHANGE);
    CHECK_EQ_U64(test, book.changes[0].seat, 0);
    CHECK_EQ_U64(test, book.changes[0].held, 0);
    left.version = 2;
    order_book_on_left(&book, &head, &left);
    CHECK_EQ_U64(test, book.changes[0].change, 0);
}

static void t_a_change_without_an_answer_has_no_seat(ctest_t *test) {
    static const landing_joined joined = {.change = CHANGE, .version = 2, .seat = 3};
    landing_held held = {.change = CHANGE, .version = 2, .why = LANDING_HELD_OWNER};
    ev_head head = head_at(SINCE + 1);
    begin();
    order_book_on_joined(&book, &head, &joined);
    order_book_on_held(&book, &head, &held);
    CHECK_EQ_U64(test, book.changes[0].seat, 3);
    held.why = LANDING_HELD_NO_ANSWER;
    order_book_on_held(&book, &head, &held);
    CHECK_EQ_U64(test, book.changes[0].seat, 0);
    CHECK_EQ_U64(test, book.lines[0].lost, 0);
}

static void wants_commit(uint64_t seq) {
    landing_fit_wanted wanted = {.changes = 1, .what = LANDING_FIT_COMMITS};
    landing_fit_row row = {.change = CHANGE, .version = 2};
    ev_head head = head_at(seq);
    ev_bytes tail = {.bytes = (const unsigned char *)&row, .len = sizeof row};
    order_book_on_fit_wanted(&book, &head, &wanted, tail);
}

static void begin_commit(void) {
    begin();
    book.lines[0].now = (order_try){.change = CHANGE, .version = 2, .stage = ORDER_COMMITS};
    memcpy(book.lines[0].now.tree, tree, sizeof tree);
    wants_commit(SINCE + 10);
}

static void t_a_commit_that_is_wanted_twice_is_a_failure(ctest_t *test) {
    begin_commit();
    CHECK_EQ_U64(test, book.lines[0].now.out, 1);
    CHECK_EQ_U64(test, book.lines[0].now.failures, 0);
    wants_commit(SINCE + 20);
    CHECK_EQ_U64(test, book.lines[0].now.failures, 1);
    CHECK_EQ_U64(test, book.lines[0].now.wanted, SINCE + 20);
}

static uint32_t stage_after(uint8_t result, const uint8_t *made) {
    landing_fitted fitted = {.wanted = SINCE + 10, .change = CHANGE, .version = 2, .on_landing = LATEST, .result = result, .steps = 1};
    ev_head head = head_at(SINCE + 11);
    begin_commit();
    memcpy(fitted.tree, made, sizeof fitted.tree);
    order_book_on_fitted(&book, &head, &fitted);
    return book.lines[0].now.stage;
}

static void t_only_the_proven_tree_gets_its_commit(ctest_t *test) {
    CHECK_EQ_U64(test, stage_after(LANDING_FITTED_FITS, tree), ORDER_HOSTED);
    CHECK_EQ_U64(test, stage_after(LANDING_FITTED_FITS, another_tree), ORDER_COMMITS);
    CHECK_EQ_U64(test, book.lines[0].now.failures, 1);
    CHECK_EQ_U64(test, stage_after(LANDING_FITTED_NOT_KNOWN, tree), ORDER_COMMITS);
    CHECK_EQ_U64(test, book.lines[0].now.failures, 1);
}

static void t_the_oldest_name_makes_room(ctest_t *test) {
    ev_head head = head_at(SINCE);
    begin();
    for (uint32_t check = 1; check <= ORDER_CHECKS; check++) {
        landing_check_named named = {.key = 1000 + check, .check = check == 1 ? 9000 : check, .project = ONE};
        order_book_on_check_named(&book, &head, &named);
    }
    landing_check_named one_more = {.key = 5, .check = 9001, .project = ONE};
    order_book_on_check_named(&book, &head, &one_more);
    CHECK_EQ_U64(test, order_check_of(&book, 1001, ONE), 9000);
    CHECK_EQ_U64(test, order_check_of(&book, 1002, ONE), 0);
    CHECK_EQ_U64(test, order_check_of(&book, 1003, ONE), 3);
    CHECK_EQ_U64(test, order_check_of(&book, 5, ONE), 9001);
    CHECK_EQ_U64(test, book.newest_check, 9001);
}

static uint32_t failures_after(uint8_t why) {
    landing_asked asked = {.build = 3, .change = CHANGE, .version = 2, .project = ONE, .form = LANDING_FORM_LIST,
                           .use = LANDING_USE_LATEST, .why = why};
    ev_head head = head_at(SINCE + 1);
    begin();
    book.lines[0].now = (order_try){.change = CHANGE, .version = 2, .stage = ORDER_LISTS, .failures = 2};
    order_book_on_asked(&book, &head, &asked, (ev_bytes){0});
    return book.lines[0].now.failures;
}

static void t_a_new_beginning_forgets_the_failures(ctest_t *test) {
    CHECK_EQ_U64(test, failures_after(LANDING_ASKS_ALONE), 0);
    CHECK_EQ_U64(test, failures_after(LANDING_ASKS_AGAIN), 2);
}

static void begin_build(void) {
    begin();
    book.lines[0].now = (order_try){.change = CHANGE, .version = 2, .stage = ORDER_BUILDS, .build = 3, .out = 1, .failures = 1, .moves = 1};
    book.lines[0].lost = 1;
}

static void t_an_answer_that_came_late_ends_nothing(ctest_t *test) {
    landing_told told = {.build = 3, .project = ONE, .verdict = LANDING_VERDICT_GREEN, .late = 1};
    ev_head head = head_at(SINCE + 1);
    begin_build();
    order_book_on_told(&book, &head, &told);
    CHECK_EQ_U64(test, book.lines[0].now.stage, ORDER_BUILDS);
    CHECK_EQ_U64(test, book.lines[0].now.out, 1);
    told.late = 0;
    order_book_on_told(&book, &head, &told);
    CHECK_EQ_U64(test, book.lines[0].now.stage, ORDER_COMMITS);
}

static void t_an_open_door_forgives_what_rests(ctest_t *test) {
    landing_door door = {.project = ONE, .reason = LANDING_REASON_STOPPED, .state = LANDING_DOOR_ENDS};
    ev_head head = head_at(SINCE + 1);
    begin_build();
    book.lines[0].lost = 1;
    order_book_on_door(&book, &head, &door);
    CHECK_EQ_U64(test, book.lines[0].lost, 1);
    door.wish = 5;
    door.person = 4;
    order_book_on_door(&book, &head, &door);
    CHECK_EQ_U64(test, book.lines[0].lost, 0);
    CHECK_EQ_U64(test, book.lines[0].now.failures == 1 && book.lines[0].now.moves == 1, true);
    book.lines[0].now.out = 0;
    order_book_on_door(&book, &head, &door);
    CHECK_EQ_U64(test, book.lines[0].now.failures == 0 && book.lines[0].now.moves == 0, true);
}

static void lands(uint64_t opened) {
    landing_landed landed = {.opened = opened, .landing = LATEST + 1, .project = ONE, .changes = 1};
    ev_head head = head_at(SINCE + 90);
    begin_build();
    book.lines[0].now.wanted = SINCE + 80;
    order_book_on_landed(&book, &head, &landed);
}

static void t_only_what_was_opened_is_gone(ctest_t *test) {
    lands(SINCE + 80);
    CHECK_EQ_U64(test, book.changes[0].change, 0);
    CHECK_EQ_U64(test, book.lines[0].lost, 0);
    CHECK_EQ_U64(test, book.lines[0].landing == LATEST + 1 && book.lines[0].since == SINCE + 90, true);
    lands(SINCE + 70);
    CHECK_EQ_U64(test, book.changes[0].change, CHANGE);
}

static bool enters_a_try(landing_asked asked, uint32_t text_bytes) {
    static const unsigned char text[LANDING_QUESTION_BYTES_MOST + 1] = {'t'};
    ev_head head = head_at(SINCE + 10);
    ev_bytes tail = {.bytes = text, .len = text_bytes};
    begin();
    asked.project = ONE;
    asked.form = LANDING_FORM_GREEN;
    asked.build = 3;
    order_book_on_asked(&book, &head, &asked, tail);
    return book.lines[0].now.build != 0;
}

static void t_only_a_question_for_latest_enters_a_try(ctest_t *test) {
    landing_asked asked = {.use = LANDING_USE_LATEST, .change = CHANGE};
    CHECK_EQ_U64(test, enters_a_try(asked, LANDING_QUESTION_BYTES_MOST), true);
    CHECK_EQ_U64(test, enters_a_try(asked, LANDING_QUESTION_BYTES_MOST + 1), false);
    asked.use = LANDING_USE_LATEST + 1;
    CHECK_EQ_U64(test, enters_a_try(asked, 1), false);
    asked = (landing_asked){.use = LANDING_USE_LATEST};
    CHECK_EQ_U64(test, enters_a_try(asked, 1), false);
}

CTEST_SUITE("order_fold", {"only_a_trial_on_the_latest_of_now_counts", t_only_a_trial_on_the_latest_of_now_counts},
            {"a_trial_of_several_changes_counts_for_none", t_a_trial_of_several_changes_counts_for_none},
            {"a_check_has_its_number_in_its_project", t_a_check_has_its_number_in_its_project},
            {"a_word_about_an_old_version_changes_nothing", t_a_word_about_an_old_version_changes_nothing},
            {"a_change_without_an_answer_has_no_seat", t_a_change_without_an_answer_has_no_seat},
            {"a_commit_that_is_wanted_twice_is_a_failure", t_a_commit_that_is_wanted_twice_is_a_failure},
            {"only_the_proven_tree_gets_its_commit", t_only_the_proven_tree_gets_its_commit},
            {"the_oldest_name_makes_room", t_the_oldest_name_makes_room},
            {"a_new_beginning_forgets_the_failures", t_a_new_beginning_forgets_the_failures},
            {"an_answer_that_came_late_ends_nothing", t_an_answer_that_came_late_ends_nothing},
            {"an_open_door_forgives_what_rests", t_an_open_door_forgives_what_rests},
            {"only_what_was_opened_is_gone", t_only_what_was_opened_is_gone},
            {"only_a_question_for_latest_enters_a_try", t_only_a_question_for_latest_enters_a_try})
