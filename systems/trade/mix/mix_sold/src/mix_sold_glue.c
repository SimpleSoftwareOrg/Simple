#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

static void mix_sold_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    mix_sold_on_tick(view, head, &event, out);
}

static void mix_sold_thunk_lines(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mix_put_receipt_lines event;
    memcpy(&event, payload, sizeof event);
    mix_sold_on_lines(view, head, &event, out);
}

static void mix_sold_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    mix_sold_on_started(view, head, &event, out);
}

static void mix_sold_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    mix_sold_on_step_refused(view, head, &event, out);
}

static void mix_sold_book_thunk_lines(void *state, const ev_head *head, const unsigned char *payload) {
    mix_put_receipt_lines event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_sold_book_on_lines(state, head, &event, tail);
}

static void mix_sold_book_thunk_night_sold(void *state, const ev_head *head, const unsigned char *payload) {
    mix_night_sold event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_sold_book_on_night_sold(state, head, &event, tail);
}

static void mix_sold_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    mix_sold_book_on_started(state, head, &event);
}

static void mix_sold_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    mix_sold_book_on_clock_tick(state, head, &event);
}

static void mix_sold_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    mix_sold_book_on_clock_wake(state, head, &event);
}

static const ev_emit mix_sold_tick_emits[] = {
    {.kind = MIX_NIGHT_SOLD, .most = 1, .entry = &mix_night_sold_entry},
    {.kind = MIX_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit mix_sold_wake_emits[] = {
    {.kind = MIX_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler mix_sold_handlers[] = {
    {.kind = MIX_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = mix_sold_thunk_tick,
     .emits = mix_sold_tick_emits, .emit_count = sizeof mix_sold_tick_emits / sizeof mix_sold_tick_emits[0]},
    {.kind = MIX_PUT_RECEIPT_LINES, .least = sizeof(mix_put_receipt_lines), .entry = &mix_put_receipt_lines_entry,
     .handle = mix_sold_thunk_lines, .emits = mix_sold_wake_emits,
     .emit_count = sizeof mix_sold_wake_emits / sizeof mix_sold_wake_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = mix_sold_thunk_started,
     .emits = mix_sold_wake_emits, .emit_count = sizeof mix_sold_wake_emits / sizeof mix_sold_wake_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = mix_sold_thunk_step_refused, .emits = mix_sold_wake_emits,
     .emit_count = sizeof mix_sold_wake_emits / sizeof mix_sold_wake_emits[0]},
};

static const ev_fold mix_sold_book_folds[] = {
    {.kind = MIX_PUT_RECEIPT_LINES, .least = sizeof(mix_put_receipt_lines), .entry = &mix_put_receipt_lines_entry,
     .fold = mix_sold_book_thunk_lines},
    {.kind = MIX_NIGHT_SOLD, .least = sizeof(mix_night_sold), .entry = &mix_night_sold_entry, .fold = mix_sold_book_thunk_night_sold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = mix_sold_book_thunk_started},
    {.kind = MIX_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = mix_sold_book_thunk_clock_tick},
    {.kind = MIX_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = mix_sold_book_thunk_clock_wake},
};

static const ev_selector mix_sold_selectors[] = {
    {.name = "mix.sold", .offset = offsetof(mix_sold_state, book), .bytes = sizeof(mix_sold_book),
     .folds = mix_sold_book_folds, .fold_count = sizeof mix_sold_book_folds / sizeof mix_sold_book_folds[0]},
};

static const ev_read mix_sold_reads[] = {
    {.selector = "mix.sold", .bytes = sizeof(mix_sold_book)},
    {.selector = "mix.book", .bytes = sizeof(mix_sales_book)},
};

const ev_module mix_sold_module = {
    .name = "mix.sold",
    .handlers = mix_sold_handlers,
    .handler_count = sizeof mix_sold_handlers / sizeof mix_sold_handlers[0],
    .reads = mix_sold_reads,
    .read_count = sizeof mix_sold_reads / sizeof mix_sold_reads[0],
    .selectors = mix_sold_selectors,
    .selector_count = sizeof mix_sold_selectors / sizeof mix_sold_selectors[0],
    .state_bytes = sizeof(mix_sold_state),
    .scratch_bytes = sizeof(mix_sold_scratch),
};

const mix_sold_book *mix_sold_read_sold(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mix_sold_book));
}

const mix_sales_book *mix_sold_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mix_sales_book));
}

unsigned char *mix_sold_emit_night_sold(ev_out *out, const mix_night_sold *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_NIGHT_SOLD, MIX_NIGHT_SOLD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
