#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

static void manual_thunk_pub_due(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); manual_on_pub_due(view, head, &event, out);
}
static void manual_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); manual_on_clock_tick(view, head, &event, out);
}
static void manual_thunk_post_withdrawn(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_post_withdrawn event; memcpy(&event, payload, sizeof event); manual_on_post_withdrawn(view, head, &event, out);
}
static void manual_manual_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_audited event; memcpy(&event, payload, sizeof event); manual_manual_on_audited(state, head, &event);
}
static void manual_manual_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event; memcpy(&event, payload, sizeof event); manual_manual_on_post_withdrawn(state, head, &event);
}
static void manual_manual_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_opened event; memcpy(&event, payload, sizeof event); manual_manual_on_opened(state, head, &event);
}
static void manual_manual_thunk_link_recorded(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_link_recorded event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    manual_manual_on_link_recorded(state, head, &event, tail);
}
static void manual_manual_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_closed event; memcpy(&event, payload, sizeof event); manual_manual_on_closed(state, head, &event);
}
static void manual_manual_thunk_alerted(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_alerted event; memcpy(&event, payload, sizeof event); manual_manual_on_alerted(state, head, &event);
}
static void manual_manual_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); manual_manual_on_pub_due(state, head, &event);
}
static void manual_manual_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); manual_manual_on_clock_tick(state, head, &event);
}
static void manual_manual_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); manual_manual_on_clock_wake(state, head, &event);
}

static const ev_entry *const manual_slots[] = {&editorial_pub_due_entry, &editorial_post_withdrawn_entry};
static const ev_emit manual_wake_emits[] = {
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit manual_tick_emits[] = {
    {.kind = ASSIST_MANUAL_OPENED, .most = 1, .entry = &assist_manual_opened_entry},
    {.kind = ASSIST_MANUAL_ALERTED, .most = 1, .entry = &assist_manual_alerted_entry},
    {.kind = ASSIST_MANUAL_CLOSED, .most = 2, .entry = &assist_manual_closed_entry},
    {.kind = ASSIST_REJECTED, .most = 1, .entry = &assist_rejected_entry},
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_handler manual_handlers[] = {
    {.kind = MANUAL_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .handle = manual_thunk_pub_due, .emits = manual_wake_emits, .emit_count = 1},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = manual_thunk_clock_tick, .emits = manual_tick_emits, .emit_count = 5},
    {.kind = MANUAL_SLOT_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn), .entry = &editorial_post_withdrawn_entry,
     .handle = manual_thunk_post_withdrawn, .emits = manual_wake_emits, .emit_count = 1},
};
static const ev_read manual_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "assist.manual", .bytes = sizeof(manual_state)},
};
static const ev_fold manual_manual_folds[] = {
    {.kind = ASSIST_MANUAL_OPENED, .least = sizeof(assist_manual_opened), .entry = &assist_manual_opened_entry,
     .fold = manual_manual_thunk_opened},
    {.kind = ASSIST_MANUAL_LINK_RECORDED, .least = sizeof(assist_manual_link_recorded),
     .entry = &assist_manual_link_recorded_entry, .fold = manual_manual_thunk_link_recorded},
    {.kind = ASSIST_MANUAL_CLOSED, .least = sizeof(assist_manual_closed), .entry = &assist_manual_closed_entry,
     .fold = manual_manual_thunk_closed},
    {.kind = ASSIST_MANUAL_ALERTED, .least = sizeof(assist_manual_alerted), .entry = &assist_manual_alerted_entry,
     .fold = manual_manual_thunk_alerted},
    {.kind = MANUAL_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .fold = manual_manual_thunk_pub_due},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = manual_manual_thunk_clock_tick},
    {.kind = ASSIST_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = manual_manual_thunk_clock_wake},
    {.kind = ASSIST_MANUAL_AUDITED, .least = sizeof(assist_manual_audited), .entry = &assist_manual_audited_entry,
     .fold = manual_manual_thunk_audited},
    {.kind = MANUAL_SLOT_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn), .entry = &editorial_post_withdrawn_entry,
     .fold = manual_manual_thunk_post_withdrawn},
};
static const ev_selector manual_selectors[] = {
    {.name = "assist.manual", .offset = 0, .bytes = sizeof(manual_state), .folds = manual_manual_folds, .fold_count = 9},
};
const ev_module manual_module = {
    .name = "assist.manual", .handlers = manual_handlers, .handler_count = 3,
    .reads = manual_reads, .read_count = 2, .selectors = manual_selectors, .selector_count = 1,
    .slots = manual_slots, .slot_count = 2,
    .state_bytes = sizeof(manual_state), .scratch_bytes = sizeof(manual_outcome),
};

const posting_content_state *manual_read_content(const ev_view *view) { return ev_view_state(view, 0, sizeof(posting_content_state)); }
const manual_state *manual_read_state(const ev_view *view) { return ev_view_state(view, 1, sizeof(manual_state)); }
bool manual_emit_opened(ev_out *out, const assist_manual_opened *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool manual_emit_alerted(ev_out *out, const assist_manual_alerted *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_ALERTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool manual_emit_closed(ev_out *out, const assist_manual_closed *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool manual_emit_rejected(ev_out *out, const assist_rejected *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
