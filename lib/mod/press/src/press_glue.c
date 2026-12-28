#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/press/src/press_glue.h"

static void press_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    press_asked event;
    memcpy(&event, payload, sizeof event);
    press_on_asked(view, head, &event, out);
}

static void press_thunk_reply(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_reply event;
    memcpy(&event, payload, sizeof event);
    press_on_reply(view, head, &event, out);
}

static void press_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    press_on_tick(view, head, &event, out);
}

static void press_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    press_on_started(view, head, &event, out);
}

static void press_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    press_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    press_book_on_asked(state, head, &event, tail);
}

static void press_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    press_answered event;
    memcpy(&event, payload, sizeof event);
    press_book_on_answered(state, head, &event);
}

static void press_book_thunk_reply(void *state, const ev_head *head, const unsigned char *payload) {
    call_reply event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    press_book_on_reply(state, head, &event, tail);
}

static void press_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    press_book_on_tick(state, head, &event);
}

static void press_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    press_book_on_started(state, head, &event);
}

static void press_book_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    press_book_on_wake(state, head, &event);
}

static const ev_entry *const press_slots[] = {
    &press_asked_entry,
    &press_answered_entry,
    &call_reply_entry,
    &clock_tick_entry,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    &clock_wake_entry,
};

static const ev_emit press_asked_emits[] = {
    {.kind = PRESS_SLOT_ANSWERED, .most = 1, .entry = &press_answered_entry},
    {.kind = PRESS_SLOT_REQUEST_1, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_2, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_3, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_4, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_5, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_6, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_7, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_8, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_9, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_10, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_11, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_12, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_13, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_14, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_15, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_REQUEST_16, .most = 1, .entry = NULL},
    {.kind = PRESS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit press_reply_emits[] = {
    {.kind = PRESS_SLOT_ANSWERED, .most = 1, .entry = &press_answered_entry},
    {.kind = PRESS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit press_tick_emits[] = {
    {.kind = PRESS_SLOT_ANSWERED, .most = PRESS_OPEN_MAX, .entry = &press_answered_entry},
    {.kind = PRESS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit press_started_emits[] = {
    {.kind = PRESS_SLOT_ANSWERED, .most = PRESS_OPEN_MAX, .entry = &press_answered_entry},
};

static const ev_handler press_handlers[] = {
    {.kind = PRESS_SLOT_ASKED, .least = sizeof(press_asked), .entry = &press_asked_entry, .handle = press_thunk_asked,
     .emits = press_asked_emits, .emit_count = sizeof press_asked_emits / sizeof press_asked_emits[0]},
    {.kind = PRESS_SLOT_REPLY, .least = sizeof(call_reply), .entry = &call_reply_entry, .handle = press_thunk_reply,
     .emits = press_reply_emits, .emit_count = sizeof press_reply_emits / sizeof press_reply_emits[0]},
    {.kind = PRESS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = press_thunk_tick,
     .emits = press_tick_emits, .emit_count = sizeof press_tick_emits / sizeof press_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = press_thunk_started,
     .emits = press_started_emits, .emit_count = sizeof press_started_emits / sizeof press_started_emits[0]},
};

static const ev_fold press_book_folds[] = {
    {.kind = PRESS_SLOT_ASKED, .least = sizeof(press_asked), .entry = &press_asked_entry, .fold = press_book_thunk_asked},
    {.kind = PRESS_SLOT_ANSWERED, .least = sizeof(press_answered), .entry = &press_answered_entry,
     .fold = press_book_thunk_answered},
    {.kind = PRESS_SLOT_REPLY, .least = sizeof(call_reply), .entry = &call_reply_entry, .fold = press_book_thunk_reply},
    {.kind = PRESS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = press_book_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = press_book_thunk_started},
    {.kind = PRESS_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = press_book_thunk_wake},
};

static const ev_selector press_selectors[] = {
    {.name = "press.settings", .offset = offsetof(press_state, settings), .bytes = sizeof(press_settings)},
    {.name = "press.book", .offset = offsetof(press_state, book), .bytes = sizeof(press_book),
     .folds = press_book_folds, .fold_count = sizeof press_book_folds / sizeof press_book_folds[0]},
};

static const ev_read press_reads[] = {
    {.selector = "press.settings", .bytes = sizeof(press_settings)},
    {.selector = "press.book", .bytes = sizeof(press_book)},
};

const ev_module press_module = {
    .name = "press.book",
    .handlers = press_handlers,
    .handler_count = sizeof press_handlers / sizeof press_handlers[0],
    .reads = press_reads,
    .read_count = sizeof press_reads / sizeof press_reads[0],
    .selectors = press_selectors,
    .selector_count = sizeof press_selectors / sizeof press_selectors[0],
    .slots = press_slots,
    .slot_count = sizeof press_slots / sizeof press_slots[0],
    .state_bytes = sizeof(press_state),
};

const press_settings *press_read_settings(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(press_settings));
}

const press_book *press_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(press_book));
}

bool press_emit_answered(ev_out *out, const press_answered *event) {
    unsigned char *payload = ev_reserve(out, PRESS_SLOT_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *press_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) {
    return ev_reserve(out, ev_view_kind(view, slot), bytes);
}
