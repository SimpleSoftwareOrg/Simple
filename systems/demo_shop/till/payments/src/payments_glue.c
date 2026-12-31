#include <stddef.h>
#include <string.h>

#include "systems/demo_shop/till/payments/src/payments_glue.h"

static void payments_thunk_payment_opened(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    till_payment_opened event;
    memcpy(&event, payload, sizeof event);
    payments_on_payment_opened(view, head, &event, out);
}

static void payments_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    payments_on_clock_tick(view, head, &event, out);
}

static void payments_thunk_outcall_go(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    payments_on_outcall_go(view, head, &event, out);
}

static void payments_thunk_outcall_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    payments_on_outcall_answered(view, head, &event, out);
}

static void payments_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    payments_on_outcall_done(view, head, &event, out);
}

static void payments_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    payments_on_started(view, head, &event, out);
}

static void payments_book_thunk_payment_opened(void *state, const ev_head *head, const unsigned char *payload) {
    till_payment_opened event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_payment_opened(state, head, &event);
}

static void payments_book_thunk_outcall_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_outcall_want(state, head, &event);
}

static void payments_book_thunk_payment_unclear(void *state, const ev_head *head, const unsigned char *payload) {
    till_payment_unclear event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_payment_unclear(state, head, &event);
}

static void payments_book_thunk_payment_ended(void *state, const ev_head *head, const unsigned char *payload) {
    till_payment_ended event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_payment_ended(state, head, &event);
}

static void payments_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_clock_tick(state, head, &event);
}

static void payments_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_clock_wake(state, head, &event);
}

static void payments_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    payments_book_on_started(state, head, &event);
}

static const ev_emit payments_payment_opened_emits[] = {
    {.kind = TILL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit payments_clock_tick_emits[] = {
    {.kind = TILL_PAYMENT_ENDED, .most = PAYMENTS_TICK_ENDS, .entry = &till_payment_ended_entry},
    {.kind = TILL_OUTCALL_WANT, .most = PAYMENTS_OUT_MAX, .entry = &outcall_want_entry},
    {.kind = TILL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit payments_outcall_go_emits[] = {
    {.kind = TILL_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = TILL_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit payments_outcall_answered_emits[] = {
    {.kind = TILL_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit payments_outcall_done_emits[] = {
    {.kind = TILL_PAYMENT_ENDED, .most = 1, .entry = &till_payment_ended_entry},
    {.kind = TILL_PAYMENT_UNCLEAR, .most = 1, .entry = &till_payment_unclear_entry},
};

static const ev_emit payments_started_emits[] = {
    {.kind = TILL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler payments_handlers[] = {
    {.kind = TILL_PAYMENT_OPENED, .least = sizeof(till_payment_opened), .entry = &till_payment_opened_entry,
     .handle = payments_thunk_payment_opened, .emits = payments_payment_opened_emits,
     .emit_count = sizeof payments_payment_opened_emits / sizeof payments_payment_opened_emits[0]},
    {.kind = TILL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = payments_thunk_clock_tick, .emits = payments_clock_tick_emits,
     .emit_count = sizeof payments_clock_tick_emits / sizeof payments_clock_tick_emits[0]},
    {.kind = TILL_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = payments_thunk_outcall_go, .emits = payments_outcall_go_emits,
     .emit_count = sizeof payments_outcall_go_emits / sizeof payments_outcall_go_emits[0]},
    {.kind = TILL_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = payments_thunk_outcall_answered, .emits = payments_outcall_answered_emits,
     .emit_count = sizeof payments_outcall_answered_emits / sizeof payments_outcall_answered_emits[0]},
    {.kind = TILL_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = payments_thunk_outcall_done, .emits = payments_outcall_done_emits,
     .emit_count = sizeof payments_outcall_done_emits / sizeof payments_outcall_done_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = payments_thunk_started, .emits = payments_started_emits,
     .emit_count = sizeof payments_started_emits / sizeof payments_started_emits[0]},
};

static const ev_fold payments_book_folds[] = {
    {.kind = TILL_PAYMENT_OPENED, .least = sizeof(till_payment_opened), .entry = &till_payment_opened_entry,
     .fold = payments_book_thunk_payment_opened},
    {.kind = TILL_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = payments_book_thunk_outcall_want},
    {.kind = TILL_PAYMENT_UNCLEAR, .least = sizeof(till_payment_unclear), .entry = &till_payment_unclear_entry,
     .fold = payments_book_thunk_payment_unclear},
    {.kind = TILL_PAYMENT_ENDED, .least = sizeof(till_payment_ended), .entry = &till_payment_ended_entry,
     .fold = payments_book_thunk_payment_ended},
    {.kind = TILL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = payments_book_thunk_clock_tick},
    {.kind = TILL_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = payments_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = payments_book_thunk_started},
};

static const ev_selector payments_selectors[] = {
    {.name = "till.payments", .offset = offsetof(payments_state, book), .bytes = sizeof(payments_book),
     .folds = payments_book_folds, .fold_count = sizeof payments_book_folds / sizeof payments_book_folds[0]},
};

static const ev_read payments_reads[] = {
    {.selector = "till.payments", .bytes = sizeof(payments_book)},
};

const ev_module payments_module = {
    .name = "till.payments",
    .handlers = payments_handlers,
    .handler_count = sizeof payments_handlers / sizeof payments_handlers[0],
    .reads = payments_reads,
    .read_count = sizeof payments_reads / sizeof payments_reads[0],
    .selectors = payments_selectors,
    .selector_count = sizeof payments_selectors / sizeof payments_selectors[0],
    .state_bytes = sizeof(payments_state),
    .scratch_bytes = sizeof(payments_book),
};

const payments_book *payments_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(payments_book));
}

bool payments_emit_payment_ended(ev_out *out, const till_payment_ended *event) {
    unsigned char *payload = ev_reserve(out, TILL_PAYMENT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void payments_emit_payment_ended_alone(ev_out *out, const till_payment_ended *event) {
    unsigned char *payload = ev_reserve(out, TILL_PAYMENT_ENDED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool payments_emit_outcall_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, TILL_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *payments_emit_outcall_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TILL_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

void payments_emit_outcall_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, TILL_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void payments_emit_payment_unclear(ev_out *out, const till_payment_unclear *event) {
    unsigned char *payload = ev_reserve(out, TILL_PAYMENT_UNCLEAR, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}
