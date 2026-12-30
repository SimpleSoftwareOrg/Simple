#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_shop/till/payments/src/payments_glue.h"

static payments_book book;
static payments_book before;

static void open_payment(uint32_t payment, uint32_t cents) {
    const till_payment_opened event = {.payment = payment, .order = 1u, .cents = cents};
    payments_book_on_payment_opened(&book, NULL, &event);
}

static void want(uint32_t payment, uint16_t operation) {
    const outcall_want event = {.call = payment, .service = TILL_SERVICE_PAY, .operation = operation};
    payments_book_on_outcall_want(&book, NULL, &event);
}

static void unclear(uint32_t payment) {
    const till_payment_unclear event = {.payment = payment, .outcome = OUTCALL_OUTCOME_LOST};
    payments_book_on_payment_unclear(&book, NULL, &event);
}

static void tick(uint32_t missed) {
    const clock_tick event = {.missed = missed};
    payments_book_on_clock_tick(&book, NULL, &event);
}

static void start_with_payment_7(void) {
    memset(&book, 0, sizeof book);
    open_payment(7u, 45u);
}

static void t_the_first_tick_counts_one_second(ctest_t *test) {
    start_with_payment_7();
    tick(100000u);
    CHECK_EQ_U64(test, book.items[0].age_s, 1);
    tick(587u);
    CHECK_EQ_U64(test, book.items[0].age_s, 589);
    tick(UINT32_MAX);
    CHECK_EQ_U64(test, book.items[0].age_s, UINT32_MAX);
    tick(0u);
    CHECK_EQ_U64(test, book.items[0].age_s, UINT32_MAX);
}

static void t_the_phases_follow_the_calls(ctest_t *test) {
    start_with_payment_7();
    want(7u, TILL_OPERATION_ASK);
    CHECK_EQ_U64(test, book.items[0].phase, PAYMENTS_PHASE_NEW);
    want(7u, TILL_OPERATION_PAY);
    CHECK_EQ_U64(test, book.items[0].phase, PAYMENTS_PHASE_PAYING);
    unclear(7u);
    CHECK_EQ_U64(test, book.items[0].phase, PAYMENTS_PHASE_DOUBT);
    want(7u, TILL_OPERATION_PAY);
    CHECK_EQ_U64(test, book.items[0].phase, PAYMENTS_PHASE_DOUBT);
    want(7u, TILL_OPERATION_ASK);
    CHECK_EQ_U64(test, book.items[0].phase, PAYMENTS_PHASE_ASKING);
}

static void t_a_doubt_waits_ten_ticks(ctest_t *test) {
    start_with_payment_7();
    want(7u, TILL_OPERATION_PAY);
    unclear(7u);
    tick(50u);
    CHECK_EQ_U64(test, book.items[0].wait_s, 9);
    CHECK_EQ_U64(test, payments_next_due(&book), PAYMENTS_NO_PLACE);
    tick(7u);
    CHECK_EQ_U64(test, book.items[0].wait_s, 1);
    tick(0u);
    CHECK_EQ_U64(test, book.items[0].wait_s, 0);
    CHECK_EQ_U64(test, payments_next_due(&book), 0);
}

static void t_the_smallest_number_is_next_and_eight_are_out(ctest_t *test) {
    memset(&book, 0, sizeof book);
    for (uint32_t payment = 20; payment > 0u; payment--) open_payment(payment, 1u);
    for (uint32_t payment = 1; payment <= PAYMENTS_OUT_MAX; payment++) {
        CHECK_EQ_U64(test, book.items[payments_next_due(&book)].payment, payment);
        want(payment, TILL_OPERATION_PAY);
    }
    CHECK_EQ_U64(test, payments_next_due(&book), PAYMENTS_NO_PLACE);
    unclear(3u);
    CHECK_EQ_U64(test, book.items[payments_next_due(&book)].payment, 9);
}

static void t_stored_records_out_of_range_change_nothing(ctest_t *test) {
    const till_payment_ended ended = {.payment = 8u};
    const outcall_want other = {.call = 7u, .service = 2u, .operation = TILL_OPERATION_PAY};
    start_with_payment_7();
    before = book;
    open_payment(0u, 1u);
    open_payment(8u, 0u);
    open_payment(8u, TILL_CENTS_MAX + 1u);
    open_payment(7u, 99u);
    want(8u, TILL_OPERATION_PAY);
    want(7u, UINT16_MAX);
    unclear(0u);
    unclear(8u);
    payments_book_on_payment_ended(&book, NULL, &ended);
    payments_book_on_outcall_want(&book, NULL, &other);
    CHECK_EQ_MEM(test, &book, sizeof book, &before, sizeof before);
}

static void t_place_513_is_not_there(ctest_t *test) {
    memset(&book, 0, sizeof book);
    for (uint32_t payment = 1; payment <= PAYMENTS_MAX; payment++) open_payment(payment, 1u);
    before = book;
    open_payment(PAYMENTS_MAX + 1u, 1u);
    CHECK_EQ_MEM(test, &book, sizeof book, &before, sizeof before);
}

static void t_a_wake_is_needed_while_a_payment_is_open(ctest_t *test) {
    const till_payment_ended ended = {.payment = 7u};
    start_with_payment_7();
    CHECK_EQ_U64(test, payments_need(&book).seconds, 1);
    payments_book_on_payment_ended(&book, NULL, &ended);
    CHECK_EQ_U64(test, payments_need(&book).seconds, 0);
}

static uint64_t outcome(uint8_t driver, uint16_t status, uint8_t exchanged) {
    const outcall_answered event = {.go_seq = 5u, .retry_after_s = 3600u, .status = status, .outcome = driver,
                                    .exchanged = exchanged};
    outcall_result result = payments_result_of(&event);
    return result.go_seq == 5u && result.retry_after_s == 0u ? result.outcome : UINT64_MAX;
}

static void t_a_status_says_paid_refused_or_unclear(ctest_t *test) {
    CHECK_EQ_U64(test, outcome(0, 200, 1), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, outcome(0, 201, 1), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, outcome(0, 402, 1), OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, outcome(0, 0, 1), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, outcome(0, 199, 1), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, outcome(0, 202, 1), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, outcome(0, 401, 1), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, outcome(0, 404, 1), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, outcome(0, 599, 1), OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_only_a_call_surely_not_made_counts_as_not_sent(ctest_t *test) {
    for (uint8_t driver = 1; driver <= 8u; driver++) {
        CHECK_EQ_U64(test, outcome(driver, 0, 0), OUTCALL_OUTCOME_UNREACHABLE);
        CHECK_EQ_U64(test, outcome(driver, 0, 1), OUTCALL_OUTCOME_UNKNOWN);
    }
    CHECK_EQ_U64(test, outcome(9, 0, 0), OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, outcome(9, 0, 1), OUTCALL_OUTCOME_UNKNOWN);
}

CTEST_SUITE("payments_fold",
            {"the_first_tick_counts_one_second", t_the_first_tick_counts_one_second},
            {"the_phases_follow_the_calls", t_the_phases_follow_the_calls},
            {"a_doubt_waits_ten_ticks", t_a_doubt_waits_ten_ticks},
            {"the_smallest_number_is_next_and_eight_are_out", t_the_smallest_number_is_next_and_eight_are_out},
            {"stored_records_out_of_range_change_nothing", t_stored_records_out_of_range_change_nothing},
            {"place_513_is_not_there", t_place_513_is_not_there},
            {"a_wake_is_needed_while_a_payment_is_open", t_a_wake_is_needed_while_a_payment_is_open},
            {"a_status_says_paid_refused_or_unclear", t_a_status_says_paid_refused_or_unclear},
            {"only_a_call_surely_not_made_counts_as_not_sent", t_only_a_call_surely_not_made_counts_as_not_sent})
