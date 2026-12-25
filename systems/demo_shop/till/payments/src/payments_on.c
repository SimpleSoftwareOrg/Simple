#include <stddef.h>
#include <string.h>

#include "systems/demo_shop/till/payments/src/payments_glue.h"

void payments_on_payment_opened(const ev_view *view, const ev_head *head, const till_payment_opened *event, ev_out *out) {
    const payments_book *before = payments_read_book(view);
    payments_book *after = payments_begin(view, out);
    if (before == NULL || after == NULL) return;
    payments_book_on_payment_opened(after, head, event);
    (void)clockwake_after_step(out, TILL_CLOCK_WAKE, payments_need(after), before->wake_s);
}

static bool end_late(payments_book *after, const ev_head *head, ev_out *out) {
    uint32_t ends = 0;
    for (uint32_t place = 0; place < PAYMENTS_MAX && ends < PAYMENTS_TICK_ENDS; place++) {
        const payments_item *item = &after->items[place];
        till_payment_ended ended = {.payment = item->payment, .order = item->order, .cents = item->cents,
                                    .result = TILL_PAYMENT_STATE_UNKNOWN, .why = TILL_WHY_TIME};
        if (item->payment == 0u || item->age_s < PAYMENTS_LIMIT_S) continue;
        if (item->phase == PAYMENTS_PHASE_NEW) {
            ended.result = TILL_PAYMENT_STATE_REFUSED;
            ended.why = TILL_WHY_NOT_SENT;
        }
        if (!payments_emit_payment_ended(out, &ended)) return false;
        payments_book_on_payment_ended(after, head, &ended);
        ends++;
    }
    return true;
}

static bool send_due(payments_book *after, const ev_head *head, ev_out *out) {
    for (uint32_t sent = 0; sent < PAYMENTS_OUT_MAX; sent++) {
        uint32_t place = payments_next_due(after);
        outcall_want want = {.service = TILL_SERVICE_PAY, .operation = TILL_OPERATION_ASK,
                             .budget_ms = PAYMENTS_BUDGET_MS, .attempts_max = 1u};
        payments_arg arg = {.order = 0u};
        if (place >= PAYMENTS_MAX) return true;
        want.call = after->items[place].payment;
        if (after->items[place].phase == PAYMENTS_PHASE_NEW) want.operation = TILL_OPERATION_PAY;
        arg.order = after->items[place].order;
        arg.cents = after->items[place].cents;
        memcpy(want.arg, &arg, sizeof want.arg);
        if (!payments_emit_outcall_want(out, &want)) return false;
        payments_book_on_outcall_want(after, head, &want);
    }
    return true;
}

void payments_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    payments_book *after = payments_begin(view, out);
    if (after == NULL) return;
    payments_book_on_clock_tick(after, head, event);
    if (!end_late(after, head, out) || !send_due(after, head, out)) return;
    (void)clockwake_after_tick(out, TILL_CLOCK_WAKE, payments_need(after), event);
}

void payments_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const payments_book *book = payments_read_book(view);
    outcall_result unsent = {.go_seq = head->seq, .outcome = OUTCALL_OUTCOME_UNREACHABLE};
    uint32_t place;
    if (book == NULL || event->service != TILL_SERVICE_PAY) return;
    place = payments_place(book, event->call);
    if (place >= PAYMENTS_MAX || !payments_waits_for(&book->items[place], event->operation)) {
        (void)payments_emit_outcall_result(out, &unsent);
        return;
    }
    (void)payments_send_request(out, head, event, &book->items[place]);
}

void payments_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    outcall_result result = payments_result_of(event);
    (void)view;
    (void)head;
    (void)payments_emit_outcall_result(out, &result);
}

static bool never_sent(const outcall_done *event) {
    if (event->operation != TILL_OPERATION_PAY) return false;
    if (event->outcome == OUTCALL_OUTCOME_UNREACHABLE) return true;
    return event->outcome == OUTCALL_OUTCOME_LIMITED && event->attempts == 0u;
}

static bool settles(const outcall_done *event, till_payment_ended *ended) {
    ended->why = TILL_WHY_SERVICE;
    ended->result = TILL_PAYMENT_STATE_REFUSED;
    if (event->outcome == OUTCALL_OUTCOME_OK) ended->result = TILL_PAYMENT_STATE_PAID;
    if (never_sent(event)) ended->why = TILL_WHY_NOT_SENT;
    return event->outcome == OUTCALL_OUTCOME_OK || event->outcome == OUTCALL_OUTCOME_REFUSED || never_sent(event);
}

void payments_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const payments_book *book = payments_read_book(view);
    till_payment_unclear unclear = {.payment = event->call, .outcome = event->outcome};
    till_payment_ended ended = {.payment = event->call};
    uint32_t place;
    (void)head;
    if (book == NULL || event->service != TILL_SERVICE_PAY) return;
    place = payments_place(book, event->call);
    if (place >= PAYMENTS_MAX || !payments_waits_for(&book->items[place], event->operation)) return;
    ended.order = book->items[place].order;
    ended.cents = book->items[place].cents;
    if (settles(event, &ended)) {
        (void)payments_emit_payment_ended(out, &ended);
        return;
    }
    if (unclear.outcome > OUTCALL_OUTCOME_MAX) unclear.outcome = OUTCALL_OUTCOME_UNKNOWN;
    (void)payments_emit_payment_unclear(out, &unclear);
}

void payments_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const payments_book *book = payments_read_book(view);
    (void)head;
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_start(out, TILL_CLOCK_WAKE, payments_need(book));
}
