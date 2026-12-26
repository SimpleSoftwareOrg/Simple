#include <stddef.h>
#include <string.h>

#include "systems/resilience/watch/outside/src/outside_part.h"

static void outside_thunk_outside_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    resilience_outside_seen event;
    memcpy(&event, payload, sizeof event);
    outside_on_outside_seen(view, head, &event, out);
}

static void outside_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    outside_on_tick(view, head, &event, out);
}

static void outside_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    outside_on_started(view, head, &event, out);
}

static void outside_book_thunk_outside_seen(void *state, const ev_head *head, const unsigned char *payload) {
    resilience_outside_seen event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_outside_seen(state, head, &event);
}

static void outside_book_thunk_warned(void *state, const ev_head *head, const unsigned char *payload) {
    resilience_warned event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_warned(state, head, &event);
}

static void outside_book_thunk_over(void *state, const ev_head *head, const unsigned char *payload) {
    resilience_over event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_over(state, head, &event);
}

static void outside_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_started(state, head, &event);
}

static void outside_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_clock_tick(state, head, &event);
}

static void outside_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    outside_book_on_clock_wake(state, head, &event);
}

static const ev_emit outside_seen_emits[] = {
    {.kind = RESILIENCE_WATCH_WARNED, .most = OUTSIDE_PER_OUTSIDE_SEEN, .entry = &resilience_warned_entry},
    {.kind = RESILIENCE_WATCH_OVER, .most = OUTSIDE_PER_OUTSIDE_SEEN, .entry = &resilience_over_entry},
    {.kind = RESILIENCE_WATCH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit outside_tick_emits[] = {
    {.kind = RESILIENCE_WATCH_WARNED, .most = OUTSIDE_PER_TICK, .entry = &resilience_warned_entry},
    {.kind = RESILIENCE_WATCH_OVER, .most = OUTSIDE_PER_TICK, .entry = &resilience_over_entry},
    {.kind = RESILIENCE_WATCH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit outside_started_emits[] = {
    {.kind = RESILIENCE_WATCH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler outside_handlers[] = {
    {.kind = RESILIENCE_WATCH_OUTSIDE_SEEN, .least = sizeof(resilience_outside_seen), .entry = &resilience_outside_seen_entry,
     .handle = outside_thunk_outside_seen, .emits = outside_seen_emits,
     .emit_count = sizeof outside_seen_emits / sizeof outside_seen_emits[0]},
    {.kind = RESILIENCE_WATCH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = outside_thunk_tick,
     .emits = outside_tick_emits, .emit_count = sizeof outside_tick_emits / sizeof outside_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = outside_thunk_started,
     .emits = outside_started_emits, .emit_count = sizeof outside_started_emits / sizeof outside_started_emits[0]},
};

static const ev_fold outside_book_folds[] = {
    {.kind = RESILIENCE_WATCH_OUTSIDE_SEEN, .least = sizeof(resilience_outside_seen), .entry = &resilience_outside_seen_entry,
     .fold = outside_book_thunk_outside_seen},
    {.kind = RESILIENCE_WATCH_WARNED, .least = sizeof(resilience_warned), .entry = &resilience_warned_entry,
     .fold = outside_book_thunk_warned},
    {.kind = RESILIENCE_WATCH_OVER, .least = sizeof(resilience_over), .entry = &resilience_over_entry,
     .fold = outside_book_thunk_over},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = outside_book_thunk_started},
    {.kind = RESILIENCE_WATCH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = outside_book_thunk_clock_tick},
    {.kind = RESILIENCE_WATCH_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = outside_book_thunk_clock_wake},
};

static const ev_selector outside_selectors[] = {
    {.name = "resilience.outside", .offset = offsetof(outside_state, book), .bytes = sizeof(outside_book),
     .folds = outside_book_folds, .fold_count = sizeof outside_book_folds / sizeof outside_book_folds[0]},
};

static const ev_read outside_reads[] = {
    {.selector = "resilience.outside", .bytes = sizeof(outside_book)},
};

const ev_module outside_module = {
    .name = "resilience.outside",
    .handlers = outside_handlers,
    .handler_count = sizeof outside_handlers / sizeof outside_handlers[0],
    .reads = outside_reads,
    .read_count = sizeof outside_reads / sizeof outside_reads[0],
    .selectors = outside_selectors,
    .selector_count = sizeof outside_selectors / sizeof outside_selectors[0],
    .slots = NULL,
    .slot_count = 0,
    .state_bytes = sizeof(outside_state),
    .scratch_bytes = sizeof(outside_scratch),
};

const outside_book *outside_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(outside_book));
}

bool outside_emit_warned(ev_out *out, const resilience_warned *event) {
    unsigned char *payload = ev_reserve(out, RESILIENCE_WATCH_WARNED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool outside_emit_over(ev_out *out, const resilience_over *event) {
    unsigned char *payload = ev_reserve(out, RESILIENCE_WATCH_OVER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
