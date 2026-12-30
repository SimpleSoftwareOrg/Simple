#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/demo_shop/system/tests/shop_kit.h"

static orders_book before;

static void open_shop_with_cup_and_apple(ctest_t *test) {
    shop_kit_open();
    CHECK_EQ_U64(test, shop_kit_order(), 1);
    CHECK_EQ_U64(test, shop_kit_add(1u, 10u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_add(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_look()->answer.price_cents, 1295);
}

static void t_r1_payments_never_exceed_the_price(ctest_t *test) {
    open_shop_with_cup_and_apple(test);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1296u), TILL_OUTCOME_TOO_MUCH);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1295u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1u), TILL_OUTCOME_TOO_MUCH);
    shop_kit_ticks(2);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1u), TILL_OUTCOME_TOO_MUCH);
    CHECK_EQ_U64(test, shop_kit_remove(1u, 2u), TILL_OUTCOME_BELOW_HELD);
    CHECK_EQ_U64(test, shop_kit_look()->answer.price_cents, 1295);
    CHECK_EQ_U64(test, shop_kit_look()->answer.held_cents, 1295);
    CHECK_EQ_U64(test, shop_kit_back(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_remove(1u, 2u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_look()->answer.price_cents, 1250);
}

static void t_r2_an_order_with_an_open_payment_stays_open(ctest_t *test) {
    open_shop_with_cup_and_apple(test);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 45u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_close(1u), TILL_OUTCOME_PAYMENT_OPEN);
    shop_kit_ticks(2);
    CHECK_EQ_U64(test, shop_kit_close(1u), TILL_OUTCOME_PAYMENT_OPEN);
    CHECK_EQ_U64(test, orders_find(shop_kit_orders(), 1u)->is_closed, 0);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_close(1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, orders_find(shop_kit_orders(), 1u)->is_closed, 1);
}

static void t_r3_a_closed_order_never_changes(ctest_t *test) {
    open_shop_with_cup_and_apple(test);
    shop_kit_paid(1u, 45u);
    CHECK_EQ_U64(test, shop_kit_close(1u), TILL_OUTCOME_DONE);
    before = *shop_kit_orders();
    CHECK_EQ_U64(test, shop_kit_add(1u, 1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_U64(test, shop_kit_remove(1u, 1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_U64(test, shop_kit_back(1u, 1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_U64(test, shop_kit_close(1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_MEM(test, shop_kit_orders(), sizeof before, &before, sizeof before);
}

static void t_r4_money_goes_back_once(ctest_t *test) {
    open_shop_with_cup_and_apple(test);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 45u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_back(1u, 1u), TILL_OUTCOME_NOT_PAID);
    shop_kit_ticks(2);
    shop_kit_answer(200);
    CHECK_EQ_U64(test, shop_kit_back(1u, 1u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_look()->answer.held_cents, 0);
    CHECK_EQ_U64(test, shop_kit_back(1u, 1u), TILL_OUTCOME_BACK_ALREADY);
    CHECK_EQ_U64(test, shop_kit_back(1u, 2u), TILL_OUTCOME_NO_PAYMENT);
    CHECK_EQ_U64(test, shop_kit_count(TILL_MONEY_BACK), 1);
}

static void t_r5_a_payment_without_an_answer_ends_as_unknown(ctest_t *test) {
    open_shop_with_cup_and_apple(test);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 45u), TILL_OUTCOME_DONE);
    shop_kit_ticks(589);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_OPEN);
    shop_kit_tick(0);
    CHECK_EQ_U64(test, shop_kit_state_of(1u, 1u), TILL_PAYMENT_STATE_UNKNOWN);
    CHECK_EQ_U64(test, shop_kit_look()->ended.why, TILL_WHY_TIME);
    CHECK_EQ_U64(test, shop_kit_pay(1u, 1295u), TILL_OUTCOME_TOO_MUCH);
    CHECK_EQ_U64(test, shop_kit_look()->answer.held_cents, 45);
    shop_kit_ticks(40);
    CHECK_EQ_U64(test, shop_kit_look()->pay_requests, 1);
    CHECK_EQ_U64(test, shop_kit_look()->ask_requests, 13);
    CHECK_EQ_U64(test, shop_kit_count(TILL_PAYMENT_ENDED), 1);
}

static void t_the_65th_order_is_refused(ctest_t *test) {
    shop_kit_open();
    for (uint32_t order = 1; order <= 64u; order++) CHECK_EQ_U64(test, shop_kit_order(), order);
    CHECK_EQ_U64(test, shop_kit_order(), 0);
    CHECK_EQ_U64(test, shop_kit_look()->answer.outcome, TILL_OUTCOME_SHOP_FULL);
    CHECK_EQ_U64(test, shop_kit_close(7u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_close(3u), TILL_OUTCOME_DONE);
    CHECK_EQ_U64(test, shop_kit_order(), 65);
    CHECK_EQ_U64(test, shop_kit_add(3u, 1u), TILL_OUTCOME_NO_ORDER);
    CHECK_EQ_U64(test, shop_kit_add(7u, 1u), TILL_OUTCOME_CLOSED);
    CHECK_EQ_U64(test, shop_kit_order(), 66);
    CHECK_EQ_U64(test, shop_kit_add(7u, 1u), TILL_OUTCOME_NO_ORDER);
    CHECK_EQ_U64(test, shop_kit_order(), 0);
    CHECK_EQ_U64(test, shop_kit_add(1u, 1u), TILL_OUTCOME_DONE);
}

CTEST_SUITE("shop_rules",
            {"r1_payments_never_exceed_the_price", t_r1_payments_never_exceed_the_price},
            {"r2_an_order_with_an_open_payment_stays_open", t_r2_an_order_with_an_open_payment_stays_open},
            {"r3_a_closed_order_never_changes", t_r3_a_closed_order_never_changes},
            {"r4_money_goes_back_once", t_r4_money_goes_back_once},
            {"r5_a_payment_without_an_answer_ends_as_unknown", t_r5_a_payment_without_an_answer_ends_as_unknown},
            {"the_65th_order_is_refused", t_the_65th_order_is_refused})
