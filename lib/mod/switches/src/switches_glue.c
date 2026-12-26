#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/switches/src/switches_glue.h"

static void switches_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    switches_on_started(view, head, &event, out);
}

static void switches_book_thunk_declared(void *state, const ev_head *head, const unsigned char *payload) {
    switches_declared event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    switches_book_on_declared(state, head, &event, tail);
}

static void switches_book_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    switches_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    switches_book_on_set(state, head, &event, tail);
}

static const ev_entry *const switches_slots[] = {&switches_declared_entry, &switches_set_entry};

static const ev_emit switches_started_emits[] = {
    {.kind = SWITCHES_SLOT_DECLARED, .most = 1, .entry = &switches_declared_entry},
};

static const ev_handler switches_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = switches_thunk_started, .emits = switches_started_emits,
     .emit_count = sizeof switches_started_emits / sizeof switches_started_emits[0]},
};

static const ev_fold switches_book_folds[] = {
    {.kind = SWITCHES_SLOT_DECLARED, .least = sizeof(switches_declared), .entry = &switches_declared_entry,
     .fold = switches_book_thunk_declared},
    {.kind = SWITCHES_SLOT_SET, .least = sizeof(switches_set), .entry = &switches_set_entry,
     .fold = switches_book_thunk_set},
};

static const ev_selector switches_selectors[] = {
    {.name = "switches.table", .offset = offsetof(switches_state, table), .bytes = sizeof(switches_table)},
    {.name = "switches.book", .offset = offsetof(switches_state, book), .bytes = sizeof(switches_book),
     .folds = switches_book_folds, .fold_count = sizeof switches_book_folds / sizeof switches_book_folds[0]},
};

static const ev_read switches_reads[] = {
    {.selector = "switches.table", .bytes = sizeof(switches_table)},
};

const ev_module switches_module = {
    .name = "switches.keep",
    .handlers = switches_handlers,
    .handler_count = sizeof switches_handlers / sizeof switches_handlers[0],
    .reads = switches_reads,
    .read_count = sizeof switches_reads / sizeof switches_reads[0],
    .selectors = switches_selectors,
    .selector_count = sizeof switches_selectors / sizeof switches_selectors[0],
    .slots = switches_slots,
    .slot_count = sizeof switches_slots / sizeof switches_slots[0],
    .state_bytes = sizeof(switches_state),
};

const switches_table *switches_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(switches_table));
}

unsigned char *switches_emit_declared(ev_out *out, const switches_declared *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SWITCHES_SLOT_DECLARED, SWITCHES_DECLARED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
