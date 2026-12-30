#include <stddef.h>
#include <string.h>

#include "systems/demo_shop/till/orders/src/orders_glue.h"

static orders_order *order_of(orders_book *state, uint32_t number) {
    uint32_t place = orders_index(state, number);
    return place < ORDERS_MAX ? &state->orders[place] : NULL;
}

static orders_payment *payment_of(orders_book *state, uint32_t number, uint32_t payment) {
    orders_order *order = order_of(state, number);
    if (order == NULL) return NULL;
    for (uint32_t place = 0; place < order->payment_count && place < ORDERS_PAYMENTS_MAX; place++) {
        if (order->payments[place].number == payment) return &order->payments[place];
    }
    return NULL;
}

static orders_order *room_for(orders_book *state, uint32_t forgets) {
    if (forgets != 0u) return order_of(state, forgets);
    for (uint32_t place = 0; place < ORDERS_MAX; place++) {
        if (state->orders[place].number == 0u) return &state->orders[place];
    }
    return NULL;
}

void orders_book_on_order_opened(orders_book *state, const ev_head *head, const till_order_opened *event) {
    orders_order *order;
    (void)head;
    if (event->order == 0u || order_of(state, event->order) != NULL) return;
    order = room_for(state, event->forgets);
    if (order == NULL) return;
    memset(order, 0, sizeof *order);
    order->number = event->order;
    if (event->order > state->last_order) state->last_order = event->order;
}

void orders_book_on_line_added(orders_book *state, const ev_head *head, const till_line_added *event) {
    orders_order *order = order_of(state, event->order);
    (void)head;
    if (order == NULL || order->line_count >= ORDERS_LINES_MAX) return;
    if (event->line == 0u || orders_good_at(event->good) == NULL) return;
    order->lines[order->line_count] = (orders_line){.number = event->line, .good = event->good};
    order->line_count++;
    if (event->line > order->last_line) order->last_line = event->line;
}

void orders_book_on_line_removed(orders_book *state, const ev_head *head, const till_line_removed *event) {
    orders_order *order = order_of(state, event->order);
    uint32_t count;
    (void)head;
    if (order == NULL || order->line_count > ORDERS_LINES_MAX) return;
    count = order->line_count;
    for (uint32_t place = 0; place < count; place++) {
        if (order->lines[place].number != event->line) continue;
        memmove(&order->lines[place], &order->lines[place + 1u], (count - place - 1u) * sizeof order->lines[0]);
        memset(&order->lines[count - 1u], 0, sizeof order->lines[0]);
        order->line_count--;
        return;
    }
}

void orders_book_on_payment_opened(orders_book *state, const ev_head *head, const till_payment_opened *event) {
    orders_order *order = order_of(state, event->order);
    (void)head;
    if (order == NULL || order->payment_count >= ORDERS_PAYMENTS_MAX) return;
    if (event->payment == 0u || event->cents == 0u || event->cents > TILL_CENTS_MAX) return;
    order->payments[order->payment_count] = (orders_payment){.number = event->payment, .cents = event->cents,
                                                             .state = TILL_PAYMENT_STATE_OPEN};
    order->payment_count++;
    if (event->payment > state->last_payment) state->last_payment = event->payment;
}

void orders_book_on_payment_ended(orders_book *state, const ev_head *head, const till_payment_ended *event) {
    orders_payment *payment = payment_of(state, event->order, event->payment);
    (void)head;
    if (payment == NULL || payment->state != TILL_PAYMENT_STATE_OPEN) return;
    if (event->result < TILL_PAYMENT_STATE_PAID || event->result > TILL_PAYMENT_STATE_UNKNOWN) return;
    payment->state = event->result;
}

void orders_book_on_money_back(orders_book *state, const ev_head *head, const till_money_back *event) {
    orders_payment *payment = payment_of(state, event->order, event->payment);
    (void)head;
    if (payment != NULL && payment->state == TILL_PAYMENT_STATE_PAID) payment->state = TILL_PAYMENT_STATE_BACK;
}

void orders_book_on_order_closed(orders_book *state, const ev_head *head, const till_order_closed *event) {
    orders_order *order = order_of(state, event->order);
    (void)head;
    if (order != NULL) order->is_closed = 1u;
}
