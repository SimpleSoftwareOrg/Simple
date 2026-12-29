#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

enum { BILL = 900, SECOND_US = 1000000, UNKNOWN = 99 };

static const uint64_t january_us = UINT64_C(1) * KIT_JANUARY * SECOND_US;

static void refused(ctest_t *test, pursebook_rc answer, pursebook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, pursebook_kit_unchanged());
}

static uint64_t used_in_january(void) {
    return pursebook_kit_look_at(KIT_KEY, KIT_JANUARY).used;
}

static void t_a_bill_counts_once_and_needs_no_run(ctest_t *test) {
    CHECK(test, pursebook_kit_family(5000, KIT_LIMIT) != NULL);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL, 30), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL - 1, 200), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_OTHER, BILL, 4), PURSEBOOK_APPLIED);
    pursebook_kit_remember();
    refused(test, pursebook_kit_note(KIT_KEY, BILL, 30), PURSEBOOK_REPEATED);
    refused(test, pursebook_kit_note(KIT_KEY, BILL - 1, 5), PURSEBOOK_REPEATED);
    refused(test, pursebook_kit_note(KIT_KEY, 0, 5), PURSEBOOK_INCOMPLETE);
    refused(test, pursebook_kit_note(UNKNOWN, BILL + 1, 5), PURSEBOOK_NO_SUCH_PURSE);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 230);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).used, 4);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).used, 234);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).reserved, 0);
}

static void t_a_bill_can_close_its_purse_and_those_beside_it(ctest_t *test) {
    CHECK(test, pursebook_kit_family(KIT_LIMIT, 800) != NULL);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL, 800), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_OTHER, BILL + 1, 201), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).state, PURSEBOOK_PARENT_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_PARENT_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL + 2, 1), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL, KIT_LIMIT + 1), PURSEBOOK_APPLIED_AND_CLOSED);
}

static void t_the_largest_bill_closes_beside_a_reservation(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, BILL, UINT64_MAX), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
    (void)pursebook_kit_note(KIT_KEY, BILL + 1, 5);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, UINT64_MAX);
}

static void t_a_bill_for_december_noted_in_january_counts_in_december(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_note_at(BILL, 100, january_us, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 100);
    CHECK_EQ_U64(test, pursebook_kit_note_at(BILL + 1, 200, january_us, KIT_JANUARY + 5), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, used_in_january(), 0);
    (void)pursebook_kit_note_at(BILL + 2, 7, january_us + 1u, KIT_JANUARY + 5);
    CHECK_EQ_U64(test, used_in_january(), 7);
    (void)pursebook_kit_note_at(BILL + 3, 400, 1, KIT_JANUARY + 5);
    CHECK_EQ_U64(test, used_in_january(), 7);
    pursebook_kit_remember();
    refused(test, pursebook_kit_note_at(BILL + 1, 200, 0, KIT_JANUARY + 5), PURSEBOOK_REPEATED);
}

static void t_a_bill_whose_time_is_not_over_counts_when_it_is_noted(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_note_at(BILL, 100, january_us + UINT64_C(365) * KIT_DAY_S * SECOND_US, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 100);
    CHECK_EQ_U64(test, used_in_january(), 0);
    (void)pursebook_kit_note_at(BILL + 1, 30, 0, KIT_JANUARY);
    (void)pursebook_kit_note_at(BILL + 2, 5, UINT64_MAX, KIT_JANUARY);
    CHECK_EQ_U64(test, used_in_january(), 35);
}

static void t_a_once_purse_counts_every_bill(ctest_t *test) {
    pursebook *book = pursebook_kit_begin();
    (void)pursebook_name(book, KIT_ABOVE, 0);
    (void)pursebook_name(book, KIT_KEY, KIT_ABOVE);
    (void)pursebook_kit_say(KIT_ABOVE, KIT_LIMIT, PURSEBOOK_ONCE, KIT_NOW);
    (void)pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, KIT_NOW);
    (void)pursebook_kit_note_at(BILL, 100, january_us, KIT_JANUARY);
    (void)pursebook_kit_note_at(BILL + 1, 20, 0, KIT_JANUARY);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).used, 120);
    CHECK_EQ_U64(test, used_in_january(), 20);
}

static void t_64_bills_are_kept_and_older_numbers_are_refused(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    for (uint64_t number = PURSEBOOK_BILL_ROWS + 1; number > 1; number--) {
        CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, number * 2, 1), PURSEBOOK_APPLIED);
    }
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, 2, 1), PURSEBOOK_APPLIED);
    pursebook_kit_remember();
    refused(test, pursebook_kit_note(KIT_KEY, 1, 1), PURSEBOOK_BILL_TOO_OLD);
    refused(test, pursebook_kit_note(KIT_KEY, 2, 1), PURSEBOOK_BILL_TOO_OLD);
    refused(test, pursebook_kit_note(KIT_KEY, 4, 1), PURSEBOOK_REPEATED);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, 5, 1), PURSEBOOK_APPLIED);
    pursebook_kit_remember();
    refused(test, pursebook_kit_note(KIT_KEY, 3, 1), PURSEBOOK_BILL_TOO_OLD);
    refused(test, pursebook_kit_note(KIT_KEY, 4, 1), PURSEBOOK_BILL_TOO_OLD);
    refused(test, pursebook_kit_note(KIT_KEY, 5, 1), PURSEBOOK_REPEATED);
    (void)pursebook_kit_note(KIT_KEY, 200, 1);
    (void)pursebook_kit_note(KIT_KEY, 201, 1);
    CHECK_EQ_U64(test, pursebook_kit_note(KIT_KEY, 7, 1), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, PURSEBOOK_BILL_ROWS + 5);
}

CTEST_SUITE("pursebook_bill",
            {"a_bill_counts_once_and_needs_no_run", t_a_bill_counts_once_and_needs_no_run},
            {"a_bill_can_close_its_purse_and_those_beside_it", t_a_bill_can_close_its_purse_and_those_beside_it},
            {"the_largest_bill_closes_beside_a_reservation", t_the_largest_bill_closes_beside_a_reservation},
            {"a_bill_for_december_noted_in_january_counts_in_december",
             t_a_bill_for_december_noted_in_january_counts_in_december},
            {"a_bill_whose_time_is_not_over_counts_when_it_is_noted", t_a_bill_whose_time_is_not_over_counts_when_it_is_noted},
            {"a_once_purse_counts_every_bill", t_a_once_purse_counts_every_bill},
            {"64_bills_are_kept_and_older_numbers_are_refused", t_64_bills_are_kept_and_older_numbers_are_refused})
