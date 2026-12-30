#include <stddef.h>

#include "systems/demo_shop/till/orders/src/orders_glue.h"

static const orders_good goods[TILL_GOODS] = {
    {"apple", 45}, {"pencil", 120}, {"soap", 260}, {"butter", 289}, {"bread", 320}, {"notebook", 375},
    {"tea", 540}, {"candle", 610}, {"honey", 799}, {"cup", 1250}, {"towel", 1899}, {"lamp", 4990}};

const orders_good *orders_good_at(uint32_t good) {
    if (good < 1u || good > TILL_GOODS) return NULL;
    return &goods[good - 1u];
}

uint32_t orders_index(const orders_book *book, uint32_t number) {
    if (number == 0u) return ORDERS_NO_PLACE;
    for (uint32_t place = 0; place < ORDERS_MAX; place++) {
        if (book->orders[place].number == number) return place;
    }
    return ORDERS_NO_PLACE;
}

const orders_order *orders_find(const orders_book *book, uint32_t number) {
    uint32_t place = orders_index(book, number);
    return place < ORDERS_MAX ? &book->orders[place] : NULL;
}

uint32_t orders_place(const orders_book *book) {
    uint32_t oldest = ORDERS_NO_PLACE;
    for (uint32_t place = 0; place < ORDERS_MAX; place++) {
        const orders_order *order = &book->orders[place];
        if (order->number == 0u) return place;
        if (order->is_closed == 0u) continue;
        if (oldest == ORDERS_NO_PLACE || order->number < book->orders[oldest].number) oldest = place;
    }
    return oldest;
}

uint32_t orders_price(const orders_order *order) {
    uint32_t price = 0;
    for (uint32_t place = 0; place < order->line_count && place < ORDERS_LINES_MAX; place++) {
        const orders_good *good = orders_good_at(order->lines[place].good);
        if (good != NULL) price += good->cents;
    }
    return price;
}

static bool holds_money(const orders_payment *payment) {
    return payment->state != TILL_PAYMENT_STATE_REFUSED && payment->state != TILL_PAYMENT_STATE_BACK;
}

uint32_t orders_held(const orders_order *order) {
    uint32_t held = 0;
    for (uint32_t place = 0; place < order->payment_count && place < ORDERS_PAYMENTS_MAX; place++) {
        if (holds_money(&order->payments[place])) held += order->payments[place].cents;
    }
    return held;
}

const orders_line *orders_find_line(const orders_order *order, uint32_t line) {
    for (uint32_t place = 0; place < order->line_count && place < ORDERS_LINES_MAX; place++) {
        if (order->lines[place].number == line) return &order->lines[place];
    }
    return NULL;
}

const orders_payment *orders_find_payment(const orders_order *order, uint32_t payment) {
    for (uint32_t place = 0; place < order->payment_count && place < ORDERS_PAYMENTS_MAX; place++) {
        if (order->payments[place].number == payment) return &order->payments[place];
    }
    return NULL;
}

bool orders_payment_waits(const orders_order *order) {
    for (uint32_t place = 0; place < order->payment_count && place < ORDERS_PAYMENTS_MAX; place++) {
        if (order->payments[place].state == TILL_PAYMENT_STATE_OPEN) return true;
    }
    return false;
}
