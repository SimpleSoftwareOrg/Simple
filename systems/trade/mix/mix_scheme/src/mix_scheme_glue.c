#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

static void mix_scheme_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mix_scheme_on_call_asked(view, head, &event, out);
}

static void mix_scheme_book_thunk_scheme_set(void *state, const ev_head *head, const unsigned char *payload) {
    mix_scheme_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_scheme_book_on_scheme_set(state, head, &event, tail);
}

static void mix_scheme_book_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    mix_scheme_book_on_event_set(state, head, &event);
}

static void mix_scheme_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    mix_scheme_book_on_removed(state, head, &event);
}

static void mix_scheme_book_thunk_series(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    mix_scheme_book_on_series(state, head, &event);
}

static void mix_scheme_book_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_scheme_book_on_named(state, head, &event, tail);
}

static const ev_emit mix_scheme_call_asked_emits[] = {
    {.kind = MIX_SCHEME_SET, .most = 1, .entry = &mix_scheme_set_entry},
    {.kind = MIX_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mix_scheme_handlers[] = {
    {.kind = MIX_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = mix_scheme_thunk_call_asked,
     .emits = mix_scheme_call_asked_emits,
     .emit_count = sizeof mix_scheme_call_asked_emits / sizeof mix_scheme_call_asked_emits[0]},
};

static const ev_fold mix_scheme_book_folds[] = {
    {.kind = MIX_SCHEME_SET, .least = sizeof(mix_scheme_set), .entry = &mix_scheme_set_entry, .fold = mix_scheme_book_thunk_scheme_set},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = mix_scheme_book_thunk_event_set},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = mix_scheme_book_thunk_removed},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .fold = mix_scheme_book_thunk_series},
    {.kind = TRADE_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .fold = mix_scheme_book_thunk_named},
};

static const ev_selector mix_scheme_selectors[] = {
    {.name = "mix.schemes", .offset = offsetof(mix_scheme_state, book), .bytes = sizeof(mix_scheme_book),
     .folds = mix_scheme_book_folds, .fold_count = sizeof mix_scheme_book_folds / sizeof mix_scheme_book_folds[0]},
};

static const ev_read mix_scheme_reads[] = {
    {.selector = "mix.schemes", .bytes = sizeof(mix_scheme_book)},
    {.selector = "mix.book", .bytes = sizeof(mix_sales_book)},
};

const ev_module mix_scheme_module = {
    .name = "mix.scheme",
    .handlers = mix_scheme_handlers,
    .handler_count = sizeof mix_scheme_handlers / sizeof mix_scheme_handlers[0],
    .reads = mix_scheme_reads,
    .read_count = sizeof mix_scheme_reads / sizeof mix_scheme_reads[0],
    .selectors = mix_scheme_selectors,
    .selector_count = sizeof mix_scheme_selectors / sizeof mix_scheme_selectors[0],
    .state_bytes = sizeof(mix_scheme_state),
    .scratch_bytes = sizeof(mix_scheme_scratch),
};

const mix_scheme_book *mix_scheme_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mix_scheme_book));
}

const mix_sales_book *mix_scheme_read_sales(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mix_sales_book));
}

unsigned char *mix_scheme_emit_scheme_set(ev_out *out, const mix_scheme_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_SCHEME_SET, MIX_SCHEME_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *mix_scheme_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
