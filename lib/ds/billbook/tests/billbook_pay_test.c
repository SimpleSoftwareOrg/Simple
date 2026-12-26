#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/billbook/tests/billbook_kit.h"

static void begin_with_12_euros(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 1200, 1), BILLBOOK_DONE);
}

static void t_the_steps_and_ways_have_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, BILLBOOK_OPEN, 1);
    CHECK_EQ_I64(test, BILLBOOK_LINE, 2);
    CHECK_EQ_I64(test, BILLBOOK_TAKE_BACK, 3);
    CHECK_EQ_I64(test, BILLBOOK_TIP, 4);
    CHECK_EQ_I64(test, BILLBOOK_PAY, 5);
    CHECK_EQ_I64(test, BILLBOOK_CLOSED, 6);
    CHECK_EQ_I64(test, BILLBOOK_TROUBLE, 7);
    CHECK_EQ_I64(test, BILLBOOK_BOOKED, 8);
    CHECK_EQ_I64(test, BILLBOOK_CARD, 1);
    CHECK_EQ_I64(test, BILLBOOK_CASH, 2);
    CHECK_EQ_I64(test, BILLBOOK_NOTHING, 3);
    CHECK_EQ_U64(test, sizeof(billbook), 304264);
}

static void t_the_reasons_troubles_moments_and_states_have_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, BILLBOOK_UNDONE, 0);
    CHECK_EQ_I64(test, BILLBOOK_WRONG_ENTRY, 1);
    CHECK_EQ_I64(test, BILLBOOK_CHANGED_MIND, 2);
    CHECK_EQ_I64(test, BILLBOOK_NOT_SENT, 1);
    CHECK_EQ_I64(test, BILLBOOK_REFUSED, 2);
    CHECK_EQ_I64(test, BILLBOOK_UNKNOWN, 3);
    CHECK_EQ_I64(test, BILLBOOK_UNSET, 0);
    CHECK_EQ_I64(test, BILLBOOK_AT_FIRST_LINE, 1);
    CHECK_EQ_I64(test, BILLBOOK_AT_PAYMENT, 2);
    CHECK_EQ_I64(test, BILLBOOK_FILLING, 0);
    CHECK_EQ_I64(test, BILLBOOK_CLOSING, 1);
    CHECK_EQ_I64(test, BILLBOOK_NOT_KNOWN, 2);
    CHECK_EQ_I64(test, BILLBOOK_NO_NUMBER, 3);
    CHECK_EQ_I64(test, BILLBOOK_DISPUTED, 4);
}

static void t_a_payment_locks_the_bill_and_keeps_the_sum(ctest_t *test) {
    billbook_step step = {0};
    const billbook_bill *bill = NULL;
    begin_with_12_euros(test);
    step = billbook_kit_payment(1, BILLBOOK_CASH);
    step.given_cents = 2000;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    bill = billbook_find(&billbook_kit_book, 1);
    CHECK_EQ_U64(test, bill->state, BILLBOOK_CLOSING);
    CHECK_EQ_U64(test, bill->attempt, 1);
    CHECK_EQ_I64(test, bill->due_cents, 1200);
    CHECK_EQ_I64(test, bill->given_cents, 2000);
    CHECK_EQ_U64(test, bill->paid_by, 7);
    CHECK_EQ_I64(test, bill->paid_s, 1000000);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 0);
}

static void t_a_payment_needs_the_version_seen(ctest_t *test) {
    billbook_step step = {0};
    begin_with_12_euros(test);
    step = billbook_kit_payment(1, BILLBOOK_CARD);
    CHECK_EQ_I64(test, billbook_kit_give(1, BILLSUM_HOUSE), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_VERSION_OLD);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CARD), BILLBOOK_DONE);
}

static void t_a_payment_of_another_sum_is_refused(ctest_t *test) {
    billbook_step step = {0};
    begin_with_12_euros(test);
    step = billbook_kit_payment(1, BILLBOOK_CARD);
    step.cents = 1199;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_SUM_DIFFERS);
    step = billbook_kit_payment(1, BILLBOOK_CARD);
    step.cents = 1201;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_SUM_DIFFERS);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_FILLING);
}

static billbook_answer pay_giving(uint8_t way, int64_t given_cents) {
    billbook_step step = billbook_kit_payment(1, way);
    step.given_cents = given_cents;
    return billbook_kit_apply(&step);
}

static void t_the_money_given_covers_the_sum_and_belongs_to_cash(ctest_t *test) {
    begin_with_12_euros(test);
    CHECK_EQ_I64(test, pay_giving(BILLBOOK_CASH, 1199), BILLBOOK_BAD_GIVEN);
    CHECK_EQ_I64(test, pay_giving(BILLBOOK_CASH, -1), BILLBOOK_BAD_GIVEN);
    CHECK_EQ_I64(test, pay_giving(BILLBOOK_CARD, 1200), BILLBOOK_BAD_GIVEN);
    CHECK_EQ_I64(test, pay_giving(BILLBOOK_CASH, 1200), BILLBOOK_DONE);
}

static void t_a_way_outside_the_list_is_refused(ctest_t *test) {
    begin_with_12_euros(test);
    CHECK_EQ_I64(test, billbook_kit_pay(1, 0), BILLBOOK_BAD_WAY);
    CHECK_EQ_I64(test, billbook_kit_pay(1, 4), BILLBOOK_BAD_WAY);
}

static void t_without_a_set_moment_of_opening_nothing_is_paid(ctest_t *test) {
    begin_with_12_euros(test);
    billbook_kit_book.moment = 0;
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_MOMENT_UNSET);
    billbook_kit_book.moment = 3;
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_MOMENT_UNSET);
    billbook_kit_book.moment = 1;
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_DONE);
}

static void t_an_empty_bill_and_a_tip_alone_are_not_paid(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_NOTHING_TO_PAY);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_NOTHING), BILLBOOK_NOTHING_TO_PAY);
    step = billbook_kit_step(BILLBOOK_TIP, 1);
    step.cents = 100;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CARD), BILLBOOK_NOTHING_TO_PAY);
}

static void t_a_bill_of_free_drinks_ends_without_the_till(ctest_t *test) {
    billbook_kit_begin();
    billbook_kit_book.moment = 0;
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_give(1, BILLSUM_STAFF), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_give(1, BILLSUM_SPILLED), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_NOTHING), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_book.sums.without_payment, 1);
    CHECK_EQ_U64(test, billbook_kit_book.sums.pieces[BILLSUM_STAFF], 1);
    CHECK_EQ_U64(test, billbook_kit_book.sums.pieces[BILLSUM_SPILLED], 1);
    CHECK_EQ_I64(test, billbook_kit_book.sums.turnover_cents, 0);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 100, 1), BILLBOOK_GONE);
}

static void t_a_bill_with_a_sum_never_ends_without_payment(ctest_t *test) {
    begin_with_12_euros(test);
    CHECK_EQ_I64(test, billbook_kit_give(1, BILLSUM_HOUSE), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_NOTHING), BILLBOOK_SUM_DIFFERS);
    CHECK_EQ_U64(test, billbook_kit_state(1), BILLBOOK_FILLING);
}

static void t_at_two_unclear_bills_nothing_more_is_paid(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_paying(), 1);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_UNKNOWN), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_kit_paying(), 2);
    CHECK_EQ_I64(test, billbook_kit_trouble(2, 1, BILLBOOK_UNKNOWN), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_unclear(&billbook_kit_book), 2);
    CHECK_EQ_U64(test, billbook_kit_open(), 3);
    CHECK_EQ_I64(test, billbook_kit_sell(3, 100, 1), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(3, BILLBOOK_CASH), BILLBOOK_TWO_UNCLEAR);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_NOT_SENT), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_pay(3, BILLBOOK_CASH), BILLBOOK_DONE);
}

static void t_a_bill_has_99_attempts(ctest_t *test) {
    begin_with_12_euros(test);
    for (uint16_t attempt = 1; attempt <= 99; attempt++) {
        CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CARD), BILLBOOK_DONE);
        CHECK_EQ_I64(test, billbook_kit_trouble(1, attempt, BILLBOOK_REFUSED), BILLBOOK_DONE);
    }
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CARD), BILLBOOK_NO_ATTEMPT_LEFT);
}

CTEST_SUITE("billbook_pay", {"the_steps_and_ways_have_these_numbers", t_the_steps_and_ways_have_these_numbers},
            {"the_reasons_troubles_moments_and_states_have_these_numbers", t_the_reasons_troubles_moments_and_states_have_these_numbers},
            {"a_payment_locks_the_bill_and_keeps_the_sum", t_a_payment_locks_the_bill_and_keeps_the_sum},
            {"a_payment_needs_the_version_seen", t_a_payment_needs_the_version_seen},
            {"a_payment_of_another_sum_is_refused", t_a_payment_of_another_sum_is_refused},
            {"the_money_given_covers_the_sum_and_belongs_to_cash", t_the_money_given_covers_the_sum_and_belongs_to_cash},
            {"a_way_outside_the_list_is_refused", t_a_way_outside_the_list_is_refused},
            {"without_a_set_moment_of_opening_nothing_is_paid", t_without_a_set_moment_of_opening_nothing_is_paid},
            {"an_empty_bill_and_a_tip_alone_are_not_paid", t_an_empty_bill_and_a_tip_alone_are_not_paid},
            {"a_bill_of_free_drinks_ends_without_the_till", t_a_bill_of_free_drinks_ends_without_the_till},
            {"a_bill_with_a_sum_never_ends_without_payment", t_a_bill_with_a_sum_never_ends_without_payment},
            {"at_two_unclear_bills_nothing_more_is_paid", t_at_two_unclear_bills_nothing_more_is_paid},
            {"a_bill_has_99_attempts", t_a_bill_has_99_attempts})
