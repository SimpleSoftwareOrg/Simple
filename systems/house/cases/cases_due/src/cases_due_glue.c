#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_due/src/cases_due_glue.h"

static void cases_due_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    cases_due_on_tick(view, head, &event, out);
}

static void cases_due_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    cases_due_book_on_tick(state, head, &event);
}

static void cases_due_book_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    cases_due_book_on_raise(state, head, &event);
}

static const ev_entry *const cases_due_slots[] = {
    &notify_raise_entry,
};

static const ev_emit cases_due_tick_emits[] = {
    {.kind = CASES_DUE_SLOT_NOTIFY_RAISE, .most = 3, .entry = &notify_raise_entry},
    {.kind = CASES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler cases_due_handlers[] = {
    {.kind = CASES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = cases_due_thunk_tick,
     .emits = cases_due_tick_emits, .emit_count = sizeof cases_due_tick_emits / sizeof cases_due_tick_emits[0]},
};

static const ev_fold cases_due_book_folds[] = {
    {.kind = CASES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = cases_due_book_thunk_tick},
    {.kind = CASES_DUE_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = cases_due_book_thunk_raise},
};

static const ev_selector cases_due_selectors[] = {
    {.name = "cases.due", .offset = offsetof(cases_due_state, book), .bytes = sizeof(cases_due_book),
     .folds = cases_due_book_folds, .fold_count = sizeof cases_due_book_folds / sizeof cases_due_book_folds[0]},
};

static const ev_read cases_due_reads[] = {
    {.selector = "cases.due", .bytes = sizeof(cases_due_book)},
    {.selector = "cases.book", .bytes = sizeof(cases_book)},
    {.selector = "cases.people", .bytes = sizeof(cases_people)},
    {.selector = "cases.actions", .bytes = sizeof(cases_actions)},
};

const ev_module cases_due_module = {
    .name = "cases.due",
    .handlers = cases_due_handlers,
    .handler_count = sizeof cases_due_handlers / sizeof cases_due_handlers[0],
    .reads = cases_due_reads,
    .read_count = sizeof cases_due_reads / sizeof cases_due_reads[0],
    .selectors = cases_due_selectors,
    .selector_count = sizeof cases_due_selectors / sizeof cases_due_selectors[0],
    .slots = cases_due_slots,
    .slot_count = sizeof cases_due_slots / sizeof cases_due_slots[0],
    .state_bytes = sizeof(cases_due_state),
};

const cases_due_book *cases_due_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(cases_due_book));
}

const cases_book *cases_due_read_cases(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(cases_book));
}

const cases_people *cases_due_read_people(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(cases_people));
}

const cases_actions *cases_due_read_actions(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(cases_actions));
}

unsigned char *cases_due_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_DUE_SLOT_NOTIFY_RAISE, CASES_DUE_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
