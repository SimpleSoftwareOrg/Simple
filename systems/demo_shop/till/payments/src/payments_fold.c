#include <string.h>

#include "systems/demo_shop/till/payments/src/payments_glue.h"

static uint32_t passed(uint8_t fresh, uint32_t missed) {
    if (fresh != 0u) return 1u;
    return missed < UINT32_MAX ? missed + 1u : UINT32_MAX;
}

static void count_item(payments_item *item, uint32_t missed) {
    uint32_t age = passed(item->fresh_age, missed);
    uint32_t wait = passed(item->fresh_wait, missed);
    item->age_s = item->age_s > UINT32_MAX - age ? UINT32_MAX : item->age_s + age;
    item->wait_s = item->wait_s > wait ? item->wait_s - wait : 0u;
    item->fresh_age = 0u;
    item->fresh_wait = 0u;
}

void payments_book_on_payment_opened(payments_book *state, const ev_head *head, const till_payment_opened *event) {
    uint32_t place = 0;
    (void)head;
    if (event->payment == 0u || event->order == 0u || event->cents == 0u || event->cents > TILL_CENTS_MAX) return;
    if (payments_place(state, event->payment) < PAYMENTS_MAX) return;
    while (place < PAYMENTS_MAX && state->items[place].payment != 0u) place++;
    if (place == PAYMENTS_MAX) return;
    state->items[place] = (payments_item){.payment = event->payment, .order = event->order, .cents = event->cents,
                                          .phase = PAYMENTS_PHASE_NEW, .fresh_age = 1u};
}

void payments_book_on_outcall_want(payments_book *state, const ev_head *head, const outcall_want *event) {
    uint32_t place = payments_place(state, event->call);
    payments_item *item;
    (void)head;
    if (event->service != TILL_SERVICE_PAY || place >= PAYMENTS_MAX) return;
    item = &state->items[place];
    if (event->operation == TILL_OPERATION_PAY && item->phase == PAYMENTS_PHASE_NEW) item->phase = PAYMENTS_PHASE_PAYING;
    if (event->operation == TILL_OPERATION_ASK && item->phase == PAYMENTS_PHASE_DOUBT) item->phase = PAYMENTS_PHASE_ASKING;
}

void payments_book_on_payment_unclear(payments_book *state, const ev_head *head, const till_payment_unclear *event) {
    uint32_t place = payments_place(state, event->payment);
    (void)head;
    if (place >= PAYMENTS_MAX) return;
    state->items[place].phase = PAYMENTS_PHASE_DOUBT;
    state->items[place].wait_s = PAYMENTS_ASK_WAIT_S;
    state->items[place].fresh_wait = 1u;
}

void payments_book_on_payment_ended(payments_book *state, const ev_head *head, const till_payment_ended *event) {
    uint32_t place = payments_place(state, event->payment);
    (void)head;
    if (place < PAYMENTS_MAX) memset(&state->items[place], 0, sizeof state->items[place]);
}

void payments_book_on_clock_tick(payments_book *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0u;
    for (uint32_t place = 0; place < PAYMENTS_MAX; place++) {
        if (state->items[place].payment != 0u) count_item(&state->items[place], event->missed);
    }
}

void payments_book_on_clock_wake(payments_book *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void payments_book_on_started(payments_book *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}
