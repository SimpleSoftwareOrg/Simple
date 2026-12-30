#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_shop/till/orders/src/orders_glue.h"

static orders_book book;
static orders_book before;

static void open_order(uint32_t order, uint32_t forgets) {
    const till_order_opened event = {.order = order, .forgets = forgets};
    orders_book_on_order_opened(&book, NULL, &event);
}

static void add_line(uint32_t order, uint32_t line, uint16_t good) {
    const till_line_added event = {.order = order, .line = line, .good = good};
    orders_book_on_line_added(&book, NULL, &event);
}

static void remove_line(uint32_t order, uint32_t line) {
    const till_line_removed event = {.order = order, .line = line};
    orders_book_on_line_removed(&book, NULL, &event);
}

static void open_payment(uint32_t order, uint32_t payment, uint32_t cents) {
    const till_payment_opened event = {.payment = payment, .order = order, .cents = cents};
    orders_book_on_payment_opened(&book, NULL, &event);
}

static void end_payment(uint32_t order, uint32_t payment, uint16_t result) {
    const till_payment_ended event = {.payment = payment, .order = order, .cents = 1u, .result = result, .why = 1u};
    orders_book_on_payment_ended(&book, NULL, &event);
}

static void give_back(uint32_t order, uint32_t payment) {
    const till_money_back event = {.payment = payment, .order = order, .cents = 1u};
    orders_book_on_money_back(&book, NULL, &event);
}

static bool same_as_before(void) {
    return memcmp(&book, &before, sizeof book) == 0;
}

static void start_with_one_order(void) {
    memset(&book, 0, sizeof book);
    open_order(1u, 0u);
}

static void t_the_goods_have_their_prices(ctest_t *test) {
    static const uint32_t cents[TILL_GOODS] = {45, 120, 260, 289, 320, 375, 540, 610, 799, 1250, 1899, 4990};
    for (uint32_t good = 1; good <= TILL_GOODS; good++) CHECK_EQ_U64(test, orders_good_at(good)->cents, cents[good - 1u]);
    CHECK_EQ_STR(test, orders_good_at(1u)->name, "apple");
    CHECK_EQ_STR(test, orders_good_at(12u)->name, "lamp");
    CHECK(test, orders_good_at(0u) == NULL);
    CHECK(test, orders_good_at(13u) == NULL);
    CHECK(test, orders_good_at(UINT32_MAX) == NULL);
}

static void t_lines_make_the_price(ctest_t *test) {
    start_with_one_order();
    CHECK_EQ_U64(test, orders_price(orders_find(&book, 1u)), 0);
    add_line(1u, 1u, 10u);
    add_line(1u, 2u, 1u);
    add_line(1u, 3u, 4u);
    CHECK_EQ_U64(test, orders_price(orders_find(&book, 1u)), 1584);
    remove_line(1u, 2u);
    CHECK_EQ_U64(test, orders_price(orders_find(&book, 1u)), 1539);
    CHECK_EQ_U64(test, orders_find(&book, 1u)->line_count, 2);
    CHECK_EQ_U64(test, orders_find(&book, 1u)->last_line, 3);
    CHECK_EQ_U64(test, orders_find(&book, 1u)->lines[1].number, 3);
}

static void t_the_dearest_order_is_99800_cents(ctest_t *test) {
    start_with_one_order();
    for (uint32_t line = 1; line <= 21u; line++) add_line(1u, line, 12u);
    CHECK_EQ_U64(test, orders_find(&book, 1u)->line_count, 20);
    CHECK_EQ_U64(test, orders_price(orders_find(&book, 1u)), 99800);
}

static void t_only_open_paid_and_unknown_money_is_held(ctest_t *test) {
    start_with_one_order();
    open_payment(1u, 1u, 1u);
    open_payment(1u, 2u, 10u);
    open_payment(1u, 3u, 100u);
    open_payment(1u, 4u, 1000u);
    CHECK_EQ_U64(test, orders_held(orders_find(&book, 1u)), 1111);
    end_payment(1u, 1u, TILL_PAYMENT_STATE_PAID);
    end_payment(1u, 2u, TILL_PAYMENT_STATE_REFUSED);
    end_payment(1u, 3u, TILL_PAYMENT_STATE_UNKNOWN);
    CHECK_EQ_U64(test, orders_held(orders_find(&book, 1u)), 1101);
    give_back(1u, 1u);
    CHECK_EQ_U64(test, orders_held(orders_find(&book, 1u)), 1100);
}

static void t_an_ended_payment_does_not_end_again(ctest_t *test) {
    start_with_one_order();
    open_payment(1u, 1u, 45u);
    give_back(1u, 1u);
    CHECK_EQ_U64(test, orders_find(&book, 1u)->payments[0].state, TILL_PAYMENT_STATE_OPEN);
    end_payment(1u, 1u, TILL_PAYMENT_STATE_REFUSED);
    before = book;
    end_payment(1u, 1u, TILL_PAYMENT_STATE_PAID);
    give_back(1u, 1u);
    CHECK(test, same_as_before());
}

static void t_stored_records_out_of_range_change_nothing(ctest_t *test) {
    start_with_one_order();
    open_payment(1u, 1u, 45u);
    before = book;
    open_order(0u, 0u);
    open_order(1u, 0u);
    open_order(9u, 8u);
    add_line(2u, 1u, 1u);
    add_line(1u, 0u, 1u);
    add_line(1u, 1u, 0u);
    add_line(1u, 1u, 13u);
    remove_line(1u, 1u);
    open_payment(1u, 0u, 45u);
    open_payment(1u, 2u, 0u);
    open_payment(1u, 2u, TILL_CENTS_MAX + 1u);
    end_payment(1u, 1u, 0u);
    end_payment(1u, 1u, TILL_PAYMENT_STATE_BACK);
    end_payment(1u, 1u, UINT16_MAX);
    end_payment(1u, UINT32_MAX, TILL_PAYMENT_STATE_PAID);
    CHECK(test, same_as_before());
}

static void t_full_tables_take_no_more(ctest_t *test) {
    memset(&book, 0, sizeof book);
    for (uint32_t order = 1; order <= ORDERS_MAX; order++) open_order(order, 0u);
    for (uint32_t payment = 1; payment <= ORDERS_PAYMENTS_MAX; payment++) open_payment(1u, payment, TILL_CENTS_MAX);
    CHECK_EQ_U64(test, orders_held(orders_find(&book, 1u)), 8000000);
    before = book;
    open_order(65u, 0u);
    open_payment(1u, 9u, 1u);
    CHECK(test, same_as_before());
    open_order(65u, 64u);
    CHECK(test, orders_find(&book, 64u) == NULL);
    CHECK(test, orders_find(&book, 65u) != NULL);
}

static void t_the_last_numbers_stay_the_largest(ctest_t *test) {
    start_with_one_order();
    open_order(UINT32_MAX, 0u);
    open_order(5u, 0u);
    open_payment(5u, UINT32_MAX, 1u);
    open_payment(5u, 7u, 1u);
    add_line(5u, UINT32_MAX, 1u);
    add_line(5u, 3u, 1u);
    CHECK_EQ_U64(test, book.last_order, UINT32_MAX);
    CHECK_EQ_U64(test, book.last_payment, UINT32_MAX);
    CHECK_EQ_U64(test, orders_find(&book, 5u)->last_line, UINT32_MAX);
}

CTEST_SUITE("orders_fold",
            {"the_goods_have_their_prices", t_the_goods_have_their_prices},
            {"lines_make_the_price", t_lines_make_the_price},
            {"the_dearest_order_is_99800_cents", t_the_dearest_order_is_99800_cents},
            {"only_open_paid_and_unknown_money_is_held", t_only_open_paid_and_unknown_money_is_held},
            {"an_ended_payment_does_not_end_again", t_an_ended_payment_does_not_end_again},
            {"stored_records_out_of_range_change_nothing", t_stored_records_out_of_range_change_nothing},
            {"full_tables_take_no_more", t_full_tables_take_no_more},
            {"the_last_numbers_stay_the_largest", t_the_last_numbers_stay_the_largest})
