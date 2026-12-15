#include "ctest/ctest.h"
#include "tools/parity/new/tests/icashfake.h"

enum { LATE_S = 240, LEAST_APART_S = 300 };

static const char words[] = "waiting: iCash didn't answer; checking whether the item is there before sending it again";
static const char category_words[] =
    "waiting: iCash didn't answer; checking whether the category is there before sending it again";

static void check_calm(ctest_t *test, const icashfake_story *story, uint32_t sends) {
    CHECK_EQ_I64(test, icashfake_run(story, 0), PARITY_NEW_OK);
    CHECK(test, icashfake_change_answered() && icashfake_reads_answered());
    CHECK_EQ_U64(test, icashfake_sent(), sends);
    CHECK(test, icashfake_shown_once() && icashfake_nothing_waits() && icashfake_listed_between_sends());
    CHECK(test, sends < 2 || icashfake_sends_apart_s() >= LEAST_APART_S);
}

static void t_an_answered_add_is_never_said_to_wait_for_a_check(ctest_t *test) {
    check_calm(test, &(icashfake_story){.change = ICASHFAKE_ITEM_ADD, .first = ICASHFAKE_ANSWERED}, 1);
    CHECK(test, !icashfake_said(words));
}

static void t_a_product_listed_late_is_sent_once(ctest_t *test) {
    icashfake_story story = {.change = ICASHFAKE_ITEM_ADD, .first = ICASHFAKE_LANDED_UNANSWERED, .listed_after_s = LATE_S};
    check_calm(test, &story, 1);
    CHECK(test, icashfake_said(words));
}

static void t_a_category_listed_late_is_sent_once(ctest_t *test) {
    icashfake_story story = {.change = ICASHFAKE_GROUP_ADD, .first = ICASHFAKE_LANDED_UNANSWERED, .listed_after_s = LATE_S};
    check_calm(test, &story, 1);
    CHECK(test, icashfake_said(category_words));
}

static void t_a_lost_add_is_sent_again_after_two_listings(ctest_t *test) {
    check_calm(test, &(icashfake_story){.change = ICASHFAKE_ITEM_ADD, .first = ICASHFAKE_LOST_UNANSWERED}, 2);
    check_calm(test, &(icashfake_story){.change = ICASHFAKE_GROUP_ADD, .first = ICASHFAKE_LOST_UNANSWERED}, 2);
}

static void t_sync_now_does_not_shorten_the_wait(ctest_t *test) {
    icashfake_story story = {.change = ICASHFAKE_ITEM_ADD, .first = ICASHFAKE_LOST_UNANSWERED, .sync_now = true};
    check_calm(test, &story, 2);
    story.change = ICASHFAKE_GROUP_ADD;
    check_calm(test, &story, 2);
}

static const char what_to_do[] = "| not confirmed by iCash: look there; if it is missing, ask for it again";

static void check_stopped(ctest_t *test, icashfake_change change, const char *raised) {
    CHECK_EQ_I64(test, icashfake_run(&(icashfake_story){.change = change, .first = ICASHFAKE_LOST_TWICE}, 0), PARITY_NEW_OK);
    CHECK_EQ_U64(test, icashfake_sent(), 2);
    CHECK(test, icashfake_stopped() && icashfake_listed_between_sends());
    CHECK(test, icashfake_said(what_to_do) && icashfake_said(raised));
    CHECK(test, icashfake_said("failed: iCash didn't answer twice; check iCash, then change it again"));
}

static void t_an_add_lost_twice_stops_with_one_notification(ctest_t *test) {
    check_stopped(test, ICASHFAKE_ITEM_ADD, "| for product change 1 | night - | amount - | Mojito |");
    check_stopped(test, ICASHFAKE_GROUP_ADD, "| for category change 1 | night - | amount - | Shots |");
}

static void check_the_next_goes_on(ctest_t *test, icashfake_change change) {
    icashfake_story story = {.change = change, .first = ICASHFAKE_LOST_TWICE, .behind = true};
    CHECK_EQ_I64(test, icashfake_run(&story, 0), PARITY_NEW_OK);
    CHECK(test, icashfake_change_answered() && icashfake_reads_answered());
    CHECK_EQ_U64(test, icashfake_sent(), 3);
    CHECK(test, icashfake_stopped() && icashfake_behind_shown() && !icashfake_shown_once());
    CHECK_EQ_I64(test, icashfake_start_again(), PARITY_NEW_OK);
    CHECK_EQ_U64(test, icashfake_sent(), 3);
    CHECK(test, icashfake_stopped() && icashfake_behind_shown() && !icashfake_shown_once());
}

static void t_after_the_stop_the_next_add_goes_and_a_restart_sends_nothing_again(ctest_t *test) {
    check_the_next_goes_on(test, ICASHFAKE_ITEM_ADD);
    check_the_next_goes_on(test, ICASHFAKE_GROUP_ADD);
}

CTEST_SUITE("new_icash_wait",
            {"an_answered_add_is_never_said_to_wait_for_a_check", t_an_answered_add_is_never_said_to_wait_for_a_check},
            {"a_product_listed_late_is_sent_once", t_a_product_listed_late_is_sent_once},
            {"a_category_listed_late_is_sent_once", t_a_category_listed_late_is_sent_once},
            {"a_lost_add_is_sent_again_after_two_listings", t_a_lost_add_is_sent_again_after_two_listings},
            {"sync_now_does_not_shorten_the_wait", t_sync_now_does_not_shorten_the_wait},
            {"an_add_lost_twice_stops_with_one_notification", t_an_add_lost_twice_stops_with_one_notification},
            {"after_the_stop_the_next_add_goes_and_a_restart_sends_nothing_again",
             t_after_the_stop_the_next_add_goes_and_a_restart_sends_nothing_again})
