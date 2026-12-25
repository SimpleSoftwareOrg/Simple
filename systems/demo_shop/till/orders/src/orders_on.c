#include <stddef.h>

#include "systems/demo_shop/till/orders/src/orders_glue.h"

typedef uint16_t (*orders_act_fn)(orders_case *subject);

static uint32_t next_of(uint32_t last) {
    return last < UINT32_MAX ? last + 1u : 0u;
}

static uint16_t open_order(orders_case *subject) {
    till_order_opened opened = {.order = next_of(subject->book->last_order)};
    uint32_t place = orders_place(subject->book);
    if (opened.order == 0u) return TILL_OUTCOME_NO_NUMBERS;
    if (place >= ORDERS_MAX) return TILL_OUTCOME_SHOP_FULL;
    opened.forgets = subject->book->orders[place].number;
    subject->answer.order = opened.order;
    (void)orders_emit_order_opened(subject->out, &opened);
    return TILL_OUTCOME_DONE;
}

static uint16_t add_line(orders_case *subject) {
    const orders_good *good = orders_good_at(subject->ask->good);
    till_line_added added = {.order = subject->order->number, .line = next_of(subject->order->last_line),
                             .good = subject->ask->good};
    if (good == NULL) return TILL_OUTCOME_BAD_ASK;
    if (subject->order->line_count >= ORDERS_LINES_MAX) return TILL_OUTCOME_LINES_FULL;
    if (added.line == 0u) return TILL_OUTCOME_NO_NUMBERS;
    subject->answer.line = added.line;
    subject->price += good->cents;
    (void)orders_emit_line_added(subject->out, &added);
    return TILL_OUTCOME_DONE;
}

static uint16_t remove_line(orders_case *subject) {
    const orders_line *line = orders_find_line(subject->order, subject->ask->line);
    till_line_removed removed = {.order = subject->order->number, .line = subject->ask->line};
    const orders_good *good;
    uint32_t rest;
    if (line == NULL) return TILL_OUTCOME_NO_LINE;
    good = orders_good_at(line->good);
    rest = good == NULL ? subject->price : subject->price - good->cents;
    if (rest < subject->held) return TILL_OUTCOME_BELOW_HELD;
    subject->price = rest;
    (void)orders_emit_line_removed(subject->out, &removed);
    return TILL_OUTCOME_DONE;
}

static uint16_t pay(orders_case *subject) {
    till_payment_opened opened = {.payment = next_of(subject->book->last_payment), .order = subject->order->number,
                                  .cents = subject->ask->cents};
    uint32_t rest = subject->price > subject->held ? subject->price - subject->held : 0u;
    if (opened.cents == 0u) return TILL_OUTCOME_BAD_ASK;
    if (opened.cents > rest) return TILL_OUTCOME_TOO_MUCH;
    if (subject->order->payment_count >= ORDERS_PAYMENTS_MAX) return TILL_OUTCOME_PAYMENTS_FULL;
    if (opened.payment == 0u) return TILL_OUTCOME_NO_NUMBERS;
    subject->answer.payment = opened.payment;
    subject->held += opened.cents;
    (void)orders_emit_payment_opened(subject->out, &opened);
    return TILL_OUTCOME_DONE;
}

static uint16_t give_back(orders_case *subject) {
    const orders_payment *payment = orders_find_payment(subject->order, subject->ask->payment);
    till_money_back back = {.payment = subject->ask->payment, .order = subject->order->number};
    if (payment == NULL) return TILL_OUTCOME_NO_PAYMENT;
    if (payment->state == TILL_PAYMENT_STATE_BACK) return TILL_OUTCOME_BACK_ALREADY;
    if (payment->state != TILL_PAYMENT_STATE_PAID) return TILL_OUTCOME_NOT_PAID;
    back.cents = payment->cents;
    subject->held -= payment->cents;
    (void)orders_emit_money_back(subject->out, &back);
    return TILL_OUTCOME_DONE;
}

static uint16_t close_order(orders_case *subject) {
    till_order_closed closed = {.order = subject->order->number};
    if (orders_payment_waits(subject->order)) return TILL_OUTCOME_PAYMENT_OPEN;
    (void)orders_emit_order_closed(subject->out, &closed);
    return TILL_OUTCOME_DONE;
}

static const orders_act_fn acts[] = {
    [TILL_ACT_OPEN] = open_order, [TILL_ACT_ADD] = add_line,   [TILL_ACT_REMOVE] = remove_line,
    [TILL_ACT_PAY] = pay,         [TILL_ACT_BACK] = give_back, [TILL_ACT_CLOSE] = close_order};

static uint16_t judge(orders_case *subject) {
    uint16_t act = subject->ask->act;
    if (act < TILL_ACT_OPEN || act > TILL_ACT_CLOSE) return TILL_OUTCOME_BAD_ASK;
    if (act == TILL_ACT_OPEN) return open_order(subject);
    subject->order = orders_find(subject->book, subject->ask->order);
    if (subject->order == NULL) return TILL_OUTCOME_NO_ORDER;
    subject->price = orders_price(subject->order);
    subject->held = orders_held(subject->order);
    if (subject->order->is_closed != 0u) return TILL_OUTCOME_CLOSED;
    return acts[act](subject);
}

void orders_on_ask(const ev_view *view, const ev_head *head, const till_ask *event, ev_out *out) {
    orders_case subject = {.book = orders_read_book(view), .ask = event, .out = out,
                           .answer = {.request = event->request, .order = event->order, .line = event->line,
                                      .payment = event->payment, .act = event->act}};
    (void)head;
    if (subject.book == NULL) return;
    subject.answer.outcome = judge(&subject);
    subject.answer.price_cents = subject.price;
    subject.answer.held_cents = subject.held;
    (void)orders_emit_answer(out, &subject.answer);
}
