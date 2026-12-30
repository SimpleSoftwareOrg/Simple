#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_shop/system/tests/shop_kit.h"

static void pay_45_of_a_cup(void) {
    shop_kit_open();
    (void)shop_kit_order();
    (void)shop_kit_add(1u, 10u);
    (void)shop_kit_pay(1u, 45u);
}

static uint16_t state_after(uint16_t status, uint8_t driver, uint8_t exchanged) {
    pay_45_of_a_cup();
    shop_kit_ticks(2);
    if (driver == 0u) shop_kit_answer(status);
    else shop_kit_driver(driver, exchanged);
    return shop_kit_state_of(1u, 1u);
}

static void t_the_request_to_pay(ctest_t *test) {
    const outcall_request *request = &shop_kit_look()->request;
    pay_45_of_a_cup();
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_count(TILL_OUTCALL_REQUEST), 0);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_count(TILL_OUTCALL_REQUEST), 1);
    CHECK_EQ_STR(test, shop_kit_look()->text,
                 "POSTpay.shop.invalid/paymentsapplication/x-www-form-urlencodedpayment=1&cents=45");
    CHECK_EQ_U64(test, request->method_bytes, 4);
    CHECK_EQ_U64(test, request->host_bytes, 16);
    CHECK_EQ_U64(test, request->path_bytes, 9);
    CHECK_EQ_U64(test, request->type_bytes, 33);
    CHECK_EQ_U64(test, request->body_bytes, 18);
    CHECK_EQ_U64(test, request->budget_ms, 10000);
    CHECK_EQ_U64(test, request->answer_max, 4096);
}

static void t_a_lost_answer_is_asked_for_and_not_paid_again(ctest_t *test) {
    CHECK_EQ_U64(test, state_after(0, 3, 1), TILL_PAYMENT_STATE_OPEN);
    shop_kit_ticks(10);
    CHECK_EQ_U64(test, shop_kit_look()->ask_requests, 0);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_look()->ask_requests, 1);
    CHECK_EQ_STR(test, shop_kit_look()->text, "GETpay.shop.invalid/payments/1");
    CHECK_EQ_U64(test, shop_kit_look()->request.type_bytes, 0);
    CHECK_EQ_U64(test, shop_kit_look()->request.body_bytes, 0);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_PAID);
    CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 1);
}

static void t_a_crash_with_a_payment_outside_is_asked_for(ctest_t *test) {
    pay_45_of_a_cup();
    shop_kit_ticks(2);
    shop_kit_start();
    CHECK_EQ_U64(test, shop_kit_count(TILL_PAYMENT_UNCLEAR), 1);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_OPEN);
    shop_kit_ticks(11);
    CHECK_EQ_U64(test, shop_kit_look()->ask_requests, 1);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_PAID);
    CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 1);
}

static void t_a_request_that_was_not_out_at_a_restart_is_sent_once(ctest_t *test) {
    for (uint32_t before = 0; before < 2u; before++) {
        pay_45_of_a_cup();
        shop_kit_ticks(before);
        CHECK_EQ_U64(test, shop_kit_count(TILL_OUTCALL_WANT), before);
        shop_kit_start();
        shop_kit_ticks(2);
        CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 1);
        shop_kit_ticks(100);
        CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 1);
        CHECK(test, shop_kit_look()->ask_requests > 0u);
    }
}

static void t_a_payment_without_an_end_keeps_the_clock_awake(ctest_t *test) {
    pay_45_of_a_cup();
    CHECK_EQ_U64(test, shop_kit_payments()->wake_s, 1);
    shop_kit_start();
    CHECK_EQ_U64(test, shop_kit_payments()->wake_s, 1);
    CHECK_EQ_U64(test, state_after(500, 0, 1), TILL_PAYMENT_STATE_OPEN);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_payments()->wake_s, 1);
}

static void t_each_answer_has_its_state(ctest_t *test) {
    CHECK_EQ_U64(test, state_after(200, 0, 1), TILL_PAYMENT_STATE_PAID);
    CHECK_EQ_U64(test, state_after(402, 0, 1), TILL_PAYMENT_STATE_REFUSED);
    CHECK_EQ_U64(test, shop_kit_look()->ended.why, TILL_WHY_SERVICE);
    CHECK_EQ_U64(test, state_after(404, 0, 1), TILL_PAYMENT_STATE_OPEN);
    CHECK_EQ_U64(test, state_after(500, 0, 1), TILL_PAYMENT_STATE_OPEN);
    CHECK_EQ_U64(test, state_after(0, 1, 0), TILL_PAYMENT_STATE_REFUSED);
    CHECK_EQ_U64(test, shop_kit_look()->ended.why, TILL_WHY_NOT_SENT);
    CHECK_EQ_U64(test, state_after(0, 9, 0), TILL_PAYMENT_STATE_OPEN);
}

static void t_a_question_that_was_not_sent_leaves_the_payment_open(ctest_t *test) {
    CHECK_EQ_U64(test, state_after(500, 0, 1), TILL_PAYMENT_STATE_OPEN);
    shop_kit_ticks(11);
    CHECK_EQ_U64(test, shop_kit_look()->ask_requests, 1);
    shop_kit_driver(1u, 0u);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_OPEN);
}

static void t_refused_money_can_be_paid_again(ctest_t *test) {
    CHECK_EQ_U64(test, state_after(402, 0, 1), TILL_PAYMENT_STATE_REFUSED);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1250u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_look()->answer.payment, 2);
}

static void t_limits_of_an_order(ctest_t *test) {
    shop_kit_open();
    CHECK_EQ_U64(test, shop_kit_order(), 1);
    for (uint32_t line = 1; line <= 20u; line++) CHECK_EQ_U64(test, shop_kit_add(1u, 12u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_add(1u, 12u), TILL_OUTCOME_LINES_FULL);
    CHECK_EQ_U64(test, shop_kit_look()->answer.price_cents, 99800);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 99801u), TILL_OUTCOME_TOO_MUCH);
    CHECK_EQ_U64(test, shop_kit_pay(1u, UINT32_MAX), TILL_OUTCOME_TOO_MUCH);
    for (uint32_t payment = 1; payment <= 8u; payment++) CHECK_EQ_U64(test, shop_kit_pay(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1u), TILL_OUTCOME_PAYMENTS_FULL);
}

static void t_asks_that_make_no_sense(ctest_t *test) {
    const till_ask none = {.request = 9u, .act = 0u};
    const till_ask seven = {.request = UINT32_MAX, .act = 7u, .order = 5u, .line = 6u, .payment = 8u};
    shop_kit_open();
    CHECK_EQ_U64(test, shop_kit_ask(&none), TILL_OUTCOME_BAD_ASK);
    CHECK_EQ_U64(test, shop_kit_ask(&seven), TILL_OUTCOME_BAD_ASK);
    CHECK_EQ_U64(test, shop_kit_look()->answer.request, UINT32_MAX);
    CHECK_EQ_U64(test, shop_kit_look()->answer.order, 5);
    CHECK_EQ_U64(test, shop_kit_add(0u, 1u), TILL_OUTCOME_NO_ORDER);
    CHECK_EQ_U64(test, shop_kit_order(), 1);
    CHECK_EQ_U64(test, shop_kit_add(1u, 0u), TILL_OUTCOME_BAD_ASK);
    CHECK_EQ_U64(test, shop_kit_add(1u, 13u), TILL_OUTCOME_BAD_ASK);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 0u), TILL_OUTCOME_BAD_ASK);
    CHECK_EQ_U64(test, shop_kit_remove(1u, 1u), TILL_OUTCOME_NO_LINE);
}

static void t_a_line_number_is_not_used_again(ctest_t *test) {
    shop_kit_open();
    (void)shop_kit_order();
    (void)shop_kit_add(1u, 1u);
    CHECK_EQ_U64(test, shop_kit_remove(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_add(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_look()->answer.line, 2);
}

static void t_the_last_numbers_are_refused(ctest_t *test) {
    const till_order_opened order = {.order = UINT32_MAX};
    const till_line_added line = {.order = UINT32_MAX, .line = UINT32_MAX, .good = 1u};
    const till_payment_opened payment = {.payment = UINT32_MAX, .order = UINT32_MAX, .cents = 1u};
    shop_kit_open();
    shop_kit_fold(TILL_ORDER_OPENED, &order, sizeof order);
    shop_kit_fold(TILL_LINE_ADDED, &line, sizeof line);
    shop_kit_fold(TILL_PAYMENT_OPENED, &payment, sizeof payment);
    CHECK_EQ_U64(test, shop_kit_order(), 0);
    CHECK_EQ_U64(test, shop_kit_look()->answer.outcome, TILL_OUTCOME_NO_NUMBERS);
    CHECK_EQ_U64(test, shop_kit_add(UINT32_MAX, 1u), TILL_OUTCOME_NO_NUMBERS);
    CHECK_EQ_U64(test, shop_kit_pay(UINT32_MAX, 1u), TILL_OUTCOME_NO_NUMBERS);
}

static void t_96_payments_without_an_answer_end_in_two_ticks(ctest_t *test) {
    shop_kit_open();
    for (uint32_t order = 1; order <= 12u; order++) {
        (void)shop_kit_order();
        (void)shop_kit_add(order, 12u);
        for (uint32_t payment = 0; payment < 8u; payment++) CHECK_EQ_U64(test, shop_kit_pay(order, 1u), TILL_OUTCOME_DONE);
    }
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_count(TILL_OUTCALL_WANT), 8);
    shop_kit_ticks(588);
    CHECK_EQ_U64(test, shop_kit_count(TILL_PAYMENT_ENDED), 0);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_count(TILL_PAYMENT_ENDED), 64);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_count(TILL_PAYMENT_ENDED), 96);
    CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 9);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_UNKNOWN);
    CHECK_EQ_U64(test, shop_kit_state_of(12u, 96u), TILL_PAYMENT_STATE_REFUSED);
}

CTEST_SUITE("shop_flow",
            {"the_request_to_pay", t_the_request_to_pay},
            {"a_lost_answer_is_asked_for_and_not_paid_again", t_a_lost_answer_is_asked_for_and_not_paid_again},
            {"a_crash_with_a_payment_outside_is_asked_for", t_a_crash_with_a_payment_outside_is_asked_for},
            {"a_request_that_was_not_out_at_a_restart_is_sent_once",
             t_a_request_that_was_not_out_at_a_restart_is_sent_once},
            {"a_payment_without_an_end_keeps_the_clock_awake", t_a_payment_without_an_end_keeps_the_clock_awake},
            {"each_answer_has_its_state", t_each_answer_has_its_state},
            {"a_question_that_was_not_sent_leaves_the_payment_open", t_a_question_that_was_not_sent_leaves_the_payment_open},
            {"refused_money_can_be_paid_again", t_refused_money_can_be_paid_again},
            {"limits_of_an_order", t_limits_of_an_order},
            {"asks_that_make_no_sense", t_asks_that_make_no_sense},
            {"a_line_number_is_not_used_again", t_a_line_number_is_not_used_again},
            {"the_last_numbers_are_refused", t_the_last_numbers_are_refused},
            {"96_payments_without_an_answer_end_in_two_ticks", t_96_payments_without_an_answer_end_in_two_ticks})
