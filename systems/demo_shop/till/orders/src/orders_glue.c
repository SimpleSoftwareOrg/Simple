#include <stddef.h>
#include <string.h>

#include "systems/demo_shop/till/orders/src/orders_glue.h"

static void orders_thunk_ask(const ev_view *view, const ev_head *head, const unsigned char *payload,
                             ev_out *out) {
    till_ask event;
    memcpy(&event, payload, sizeof event);
    orders_on_ask(view, head, &event, out);
}

static void orders_book_thunk_order_opened(void *state, const ev_head *head, const unsigned char *payload) {
    till_order_opened event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_order_opened(state, head, &event);
}

static void orders_book_thunk_line_added(void *state, const ev_head *head, const unsigned char *payload) {
    till_line_added event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_line_added(state, head, &event);
}

static void orders_book_thunk_line_removed(void *state, const ev_head *head, const unsigned char *payload) {
    till_line_removed event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_line_removed(state, head, &event);
}

static void orders_book_thunk_payment_opened(void *state, const ev_head *head, const unsigned char *payload) {
    till_payment_opened event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_payment_opened(state, head, &event);
}

static void orders_book_thunk_payment_ended(void *state, const ev_head *head, const unsigned char *payload) {
    till_payment_ended event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_payment_ended(state, head, &event);
}

static void orders_book_thunk_money_back(void *state, const ev_head *head, const unsigned char *payload) {
    till_money_back event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_money_back(state, head, &event);
}

static void orders_book_thunk_order_closed(void *state, const ev_head *head, const unsigned char *payload) {
    till_order_closed event;
    memcpy(&event, payload, sizeof event);
    orders_book_on_order_closed(state, head, &event);
}

static const ev_emit orders_ask_emits[] = {
    {.kind = TILL_ORDER_OPENED, .most = 1, .entry = &till_order_opened_entry},
    {.kind = TILL_LINE_ADDED, .most = 1, .entry = &till_line_added_entry},
    {.kind = TILL_LINE_REMOVED, .most = 1, .entry = &till_line_removed_entry},
    {.kind = TILL_PAYMENT_OPENED, .most = 1, .entry = &till_payment_opened_entry},
    {.kind = TILL_MONEY_BACK, .most = 1, .entry = &till_money_back_entry},
    {.kind = TILL_ORDER_CLOSED, .most = 1, .entry = &till_order_closed_entry},
    {.kind = TILL_ANSWER, .most = 1, .entry = &till_answer_entry},
};

static const ev_handler orders_handlers[] = {
    {.kind = TILL_ASK, .least = sizeof(till_ask), .entry = &till_ask_entry,
     .handle = orders_thunk_ask, .emits = orders_ask_emits,
     .emit_count = sizeof orders_ask_emits / sizeof orders_ask_emits[0]},
};

static const ev_fold orders_book_folds[] = {
    {.kind = TILL_ORDER_OPENED, .least = sizeof(till_order_opened), .entry = &till_order_opened_entry,
     .fold = orders_book_thunk_order_opened},
    {.kind = TILL_LINE_ADDED, .least = sizeof(till_line_added), .entry = &till_line_added_entry,
     .fold = orders_book_thunk_line_added},
    {.kind = TILL_LINE_REMOVED, .least = sizeof(till_line_removed), .entry = &till_line_removed_entry,
     .fold = orders_book_thunk_line_removed},
    {.kind = TILL_PAYMENT_OPENED, .least = sizeof(till_payment_opened), .entry = &till_payment_opened_entry,
     .fold = orders_book_thunk_payment_opened},
    {.kind = TILL_PAYMENT_ENDED, .least = sizeof(till_payment_ended), .entry = &till_payment_ended_entry,
     .fold = orders_book_thunk_payment_ended},
    {.kind = TILL_MONEY_BACK, .least = sizeof(till_money_back), .entry = &till_money_back_entry,
     .fold = orders_book_thunk_money_back},
    {.kind = TILL_ORDER_CLOSED, .least = sizeof(till_order_closed), .entry = &till_order_closed_entry,
     .fold = orders_book_thunk_order_closed},
};

static const ev_selector orders_selectors[] = {
    {.name = "till.orders", .offset = offsetof(orders_state, book), .bytes = sizeof(orders_book),
     .folds = orders_book_folds, .fold_count = sizeof orders_book_folds / sizeof orders_book_folds[0]},
};

static const ev_read orders_reads[] = {
    {.selector = "till.orders", .bytes = sizeof(orders_book)},
};

const ev_module orders_module = {
    .name = "till.orders",
    .handlers = orders_handlers,
    .handler_count = sizeof orders_handlers / sizeof orders_handlers[0],
    .reads = orders_reads,
    .read_count = sizeof orders_reads / sizeof orders_reads[0],
    .selectors = orders_selectors,
    .selector_count = sizeof orders_selectors / sizeof orders_selectors[0],
    .state_bytes = sizeof(orders_state),
};

const orders_book *orders_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(orders_book));
}

bool orders_emit_order_opened(ev_out *out, const till_order_opened *event) {
    unsigned char *payload = ev_reserve(out, TILL_ORDER_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_line_added(ev_out *out, const till_line_added *event) {
    unsigned char *payload = ev_reserve(out, TILL_LINE_ADDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_line_removed(ev_out *out, const till_line_removed *event) {
    unsigned char *payload = ev_reserve(out, TILL_LINE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_payment_opened(ev_out *out, const till_payment_opened *event) {
    unsigned char *payload = ev_reserve(out, TILL_PAYMENT_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_money_back(ev_out *out, const till_money_back *event) {
    unsigned char *payload = ev_reserve(out, TILL_MONEY_BACK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_order_closed(ev_out *out, const till_order_closed *event) {
    unsigned char *payload = ev_reserve(out, TILL_ORDER_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool orders_emit_answer(ev_out *out, const till_answer *event) {
    unsigned char *payload = ev_reserve(out, TILL_ANSWER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
