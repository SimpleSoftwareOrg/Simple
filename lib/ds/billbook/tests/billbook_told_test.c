#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/billbook/tests/billbook_kit.h"

static void begin_paying(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_paying(), 1);
}

static void t_a_receipt_with_time_and_both_numbers_ends_the_bill(ctest_t *test) {
    const billbook_head *head = NULL;
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_state(1), 255);
    head = billbook_printed(&billbook_kit_book, 1);
    CHECK_EQ_U64(test, head->receipt, 900);
    CHECK_EQ_U64(test, head->fiscal_device, 10000001);
    CHECK_EQ_I64(test, head->turnover_cents, 500);
    CHECK_EQ_I64(test, head->printed_s, 1000000);
    CHECK_EQ_I64(test, billbook_kit_book.sums.paid_cents[BILLBOOK_CARD], 500);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 500);
    CHECK_EQ_U64(test, billbook_kit_book.sums.printed, 1);
}

static void t_the_same_receipt_told_twice_counts_once(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_REPEATED);
    CHECK_EQ_I64(test, billbook_kit_close(1, 0), BILLBOOK_SETTLED);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_SETTLED);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 500);
    CHECK_EQ_U64(test, billbook_kit_book.sums.printed, 1);
}

static void t_a_print_time_without_a_number_is_not_paid(ctest_t *test) {
    billbook_step step = {0};
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 0), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_NO_NUMBER);
    step = billbook_kit_receipt(1, 1, 900);
    step.fiscal_device = 0;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_REPEATED);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_SETTLED);
    CHECK_EQ_U64(test, billbook_unclear(&billbook_kit_book), 1);
    CHECK_EQ_U64(test, billbook_kit_book.sums.printed, 0);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_unclear(&billbook_kit_book), 0);
}

static void t_a_bill_that_was_not_known_is_paid_when_the_receipt_is_found(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_NOT_KNOWN);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_SETTLED);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_LOCKED);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
}

static void t_only_a_clear_end_allows_a_second_attempt(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_NOT_SENT), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_SETTLED);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_SETTLED);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 1)->attempt, 2);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_SETTLED);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_CLOSING);
}

static void t_an_attempt_or_problem_outside_the_list_is_refused(ctest_t *test) {
    billbook_step step = {0};
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 2, BILLBOOK_REFUSED), BILLBOOK_BAD_ATTEMPT);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 0, BILLBOOK_REFUSED), BILLBOOK_BAD_ATTEMPT);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, 0), BILLBOOK_BAD_PROBLEM);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, 4), BILLBOOK_BAD_PROBLEM);
    step = billbook_kit_receipt(1, 2, 900);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_ATTEMPT);
    step = billbook_kit_receipt(1, 0, 900);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_ATTEMPT);
    CHECK_EQ_I64(test, billbook_kit_trouble(2, 1, BILLBOOK_REFUSED), BILLBOOK_NO_BILL);
}

static void t_a_receipt_from_before_the_press_does_not_count(ctest_t *test) {
    billbook_step step = {0};
    begin_paying(test);
    step = billbook_kit_receipt(1, 1, 900);
    step.printed_s = 0;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_NO_PRINT_TIME);
    step.printed_s = 1000000 - 61;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_PRINTED_BEFORE);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_CLOSING);
    step.printed_s = 1000000 - 60;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
}

static void t_a_receipt_of_another_sum_is_a_dispute(ctest_t *test) {
    billbook_step step = {0};
    begin_paying(test);
    step = billbook_kit_receipt(1, 1, 900);
    step.cents = 501;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_IN_DISPUTE);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_REPEATED);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_DISPUTED);
    CHECK_EQ_U64(test, billbook_unclear(&billbook_kit_book), 1);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_SETTLED);
    CHECK_EQ_U64(test, billbook_kit_book.sums.printed, 0);
}

static void t_a_receipt_after_a_refusal_is_a_dispute(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_IN_DISPUTE);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_LOCKED);
}

static void t_a_receipt_of_an_older_attempt_is_a_dispute_and_the_next_stops_the_till(ctest_t *test) {
    billbook_step step = {0};
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_IN_DISPUTE);
    step = billbook_kit_receipt(1, 2, 901);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_SECOND_RECEIPT);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_REPEATED);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_REPEATED);
    CHECK_EQ_U64(test, billbook_kit_book.sums.second_receipts, 1);
    CHECK_EQ_U64(test, billbook_kit_book.stopped_by, 1);
}

static void t_a_refusal_after_a_print_time_is_a_dispute(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 0), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_IN_DISPUTE);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_IN_DISPUTE);
    CHECK_EQ_U64(test, billbook_kit_book.sums.second_receipts, 0);
}

static void t_one_receipt_never_pays_two_bills(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_paying(), 2);
    CHECK_EQ_I64(test, billbook_kit_close(2, 900), BILLBOOK_IN_DISPUTE);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 500);
}

static void t_a_second_receipt_stops_every_payment_until_somebody_clears_it(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_close(1, 901), BILLBOOK_SECOND_RECEIPT);
    CHECK_EQ_I64(test, billbook_kit_close(1, 901), BILLBOOK_REPEATED);
    CHECK_EQ_U64(test, billbook_kit_open(), 2);
    CHECK_EQ_I64(test, billbook_kit_sell(2, 100, 1), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(2, BILLBOOK_CASH), BILLBOOK_STOPPED);
    billbook_kit_book.stopped_by = 0;
    CHECK_EQ_I64(test, billbook_kit_pay(2, BILLBOOK_CASH), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 500);
}

static billbook_answer booked(uint32_t bill) {
    billbook_step step = billbook_kit_step(BILLBOOK_BOOKED, bill);
    return billbook_kit_apply(&step);
}

static void t_1024_printed_bills_wait_and_a_booked_one_makes_room(ctest_t *test) {
    uint32_t wrong = 0;
    billbook_step step = {0};
    billbook_kit_begin();
    for (uint32_t bill = 1; bill <= 1024; bill++) {
        wrong += billbook_kit_paying() != bill;
        wrong += billbook_kit_close(bill, bill) != BILLBOOK_DONE;
    }
    CHECK_EQ_U64(test, wrong, 0);
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BOOK_FULL);
    CHECK_EQ_I64(test, booked(5), BILLBOOK_DONE);
    CHECK_EQ_I64(test, booked(5), BILLBOOK_GONE);
    CHECK_EQ_U64(test, billbook_kit_paying(), 1025);
    CHECK_EQ_I64(test, billbook_kit_close(1025, 1025), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_printed(&billbook_kit_book, 1024)->receipt, 1024);
    CHECK_EQ_U64(test, billbook_kit_book.sums.booked, 1);
}

static void t_a_bill_is_booked_only_after_its_receipt(ctest_t *test) {
    begin_paying(test);
    CHECK_EQ_I64(test, booked(1), BILLBOOK_NOT_PRINTED);
    CHECK_EQ_I64(test, booked(2), BILLBOOK_NO_BILL);
    CHECK_EQ_I64(test, billbook_kit_close(1, 900), BILLBOOK_DONE);
    CHECK_EQ_I64(test, booked(1), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 500);
}

CTEST_SUITE("billbook_told",
            {"a_receipt_with_time_and_both_numbers_ends_the_bill", t_a_receipt_with_time_and_both_numbers_ends_the_bill},
            {"the_same_receipt_told_twice_counts_once", t_the_same_receipt_told_twice_counts_once},
            {"a_print_time_without_a_number_is_not_paid", t_a_print_time_without_a_number_is_not_paid},
            {"a_bill_that_was_not_known_is_paid_when_the_receipt_is_found",
             t_a_bill_that_was_not_known_is_paid_when_the_receipt_is_found},
            {"only_a_clear_end_allows_a_second_attempt", t_only_a_clear_end_allows_a_second_attempt},
            {"an_attempt_or_problem_outside_the_list_is_refused", t_an_attempt_or_problem_outside_the_list_is_refused},
            {"a_receipt_from_before_the_press_does_not_count", t_a_receipt_from_before_the_press_does_not_count},
            {"a_receipt_of_another_sum_is_a_dispute", t_a_receipt_of_another_sum_is_a_dispute},
            {"a_receipt_after_a_refusal_is_a_dispute", t_a_receipt_after_a_refusal_is_a_dispute},
            {"a_receipt_of_an_older_attempt_is_a_dispute_and_the_next_stops_the_till",
             t_a_receipt_of_an_older_attempt_is_a_dispute_and_the_next_stops_the_till},
            {"a_refusal_after_a_print_time_is_a_dispute", t_a_refusal_after_a_print_time_is_a_dispute},
            {"one_receipt_never_pays_two_bills", t_one_receipt_never_pays_two_bills},
            {"a_second_receipt_stops_every_payment_until_somebody_clears_it",
             t_a_second_receipt_stops_every_payment_until_somebody_clears_it},
            {"1024_printed_bills_wait_and_a_booked_one_makes_room", t_1024_printed_bills_wait_and_a_booked_one_makes_room},
            {"a_bill_is_booked_only_after_its_receipt", t_a_bill_is_booked_only_after_its_receipt})
