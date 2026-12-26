#include <stddef.h>
#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

enum {
    EXPLOREBOOK_SLOT_TARGET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    EXPLOREBOOK_SLOT_JUDGED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    EXPLOREBOOK_SLOT_FOUND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    EXPLOREBOOK_SLOT_CHECKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    EXPLOREBOOK_SLOT_CASE_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    EXPLOREBOOK_SLOT_CASE_SEEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    EXPLOREBOOK_SLOT_CASE_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    EXPLOREBOOK_SLOT_RULE_CHANGED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    EXPLOREBOOK_SLOT_PAUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    EXPLOREBOOK_SLOT_LIMIT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    EXPLOREBOOK_SLOT_FOUND_AGAIN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    EXPLOREBOOK_SLOT_RULE_NAMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    EXPLOREBOOK_SLOT_RULE_SAID = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    EXPLOREBOOK_SLOT_SWITCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    EXPLOREBOOK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    EXPLOREBOOK_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    EXPLOREBOOK_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16
};

static void explorebook_thunk_target(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_target event; memcpy(&event, payload, sizeof event); explorebook_on_target(view, head, &event, out);
}
static void explorebook_thunk_judged(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_judged event; memcpy(&event, payload, sizeof event); explorebook_on_judged(view, head, &event, out);
}
static void explorebook_thunk_found(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_found event; memcpy(&event, payload, sizeof event); explorebook_on_found(view, head, &event, out);
}
static void explorebook_thunk_checked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_checked event; memcpy(&event, payload, sizeof event); explorebook_on_checked(view, head, &event, out);
}
static void explorebook_thunk_case_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_case_opened event; memcpy(&event, payload, sizeof event); explorebook_on_case_opened(view, head, &event, out);
}
static void explorebook_thunk_case_closed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_case_closed event; memcpy(&event, payload, sizeof event); explorebook_on_case_closed(view, head, &event, out);
}
static void explorebook_thunk_limit_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_limit_set event; memcpy(&event, payload, sizeof event); explorebook_on_limit_set(view, head, &event, out);
}
static void explorebook_thunk_found_again(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_found_again event; memcpy(&event, payload, sizeof event); explorebook_on_found_again(view, head, &event, out);
}
static void explorebook_thunk_rule_named(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_rule_named event; memcpy(&event, payload, sizeof event); explorebook_on_rule_named(view, head, &event, out);
}
static void explorebook_thunk_rule_said(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_rule_said event; memcpy(&event, payload, sizeof event); explorebook_on_rule_said(view, head, &event, out);
}
static void explorebook_thunk_switched(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    explore_switched event; memcpy(&event, payload, sizeof event); explorebook_on_switched(view, head, &event, out);
}
static void explorebook_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); explorebook_on_clock_tick(view, head, &event, out);
}
static void explorebook_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event); explorebook_on_started(view, head, &event, out);
}

static void explorebook_book_thunk_target(void *state, const ev_head *head, const unsigned char *payload) {
    explore_target event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    explorebook_book_on_target(state, head, &event, tail);
}
static void explorebook_book_thunk_judged(void *state, const ev_head *head, const unsigned char *payload) {
    explore_judged event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    explorebook_book_on_judged(state, head, &event, tail);
}
static void explorebook_book_thunk_found(void *state, const ev_head *head, const unsigned char *payload) {
    explore_found event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    explorebook_book_on_found(state, head, &event, tail);
}
static void explorebook_book_thunk_checked(void *state, const ev_head *head, const unsigned char *payload) {
    explore_checked event; memcpy(&event, payload, sizeof event); explorebook_book_on_checked(state, head, &event);
}
static void explorebook_book_thunk_case_opened(void *state, const ev_head *head, const unsigned char *payload) {
    explore_case_opened event; memcpy(&event, payload, sizeof event); explorebook_book_on_case_opened(state, head, &event);
}
static void explorebook_book_thunk_case_seen(void *state, const ev_head *head, const unsigned char *payload) {
    explore_case_seen event; memcpy(&event, payload, sizeof event); explorebook_book_on_case_seen(state, head, &event);
}
static void explorebook_book_thunk_case_closed(void *state, const ev_head *head, const unsigned char *payload) {
    explore_case_closed event; memcpy(&event, payload, sizeof event); explorebook_book_on_case_closed(state, head, &event);
}
static void explorebook_book_thunk_rule_changed(void *state, const ev_head *head, const unsigned char *payload) {
    explore_rule_changed event; memcpy(&event, payload, sizeof event); explorebook_book_on_rule_changed(state, head, &event);
}
static void explorebook_book_thunk_paused(void *state, const ev_head *head, const unsigned char *payload) {
    explore_paused event; memcpy(&event, payload, sizeof event); explorebook_book_on_paused(state, head, &event);
}
static void explorebook_book_thunk_limit_set(void *state, const ev_head *head, const unsigned char *payload) {
    explore_limit_set event; memcpy(&event, payload, sizeof event); explorebook_book_on_limit_set(state, head, &event);
}
static void explorebook_book_thunk_found_again(void *state, const ev_head *head, const unsigned char *payload) {
    explore_found_again event; memcpy(&event, payload, sizeof event); explorebook_book_on_found_again(state, head, &event);
}
static void explorebook_book_thunk_rule_named(void *state, const ev_head *head, const unsigned char *payload) {
    explore_rule_named event; memcpy(&event, payload, sizeof event); explorebook_book_on_rule_named(state, head, &event);
}
static void explorebook_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    explore_refused event; memcpy(&event, payload, sizeof event); explorebook_book_on_refused(state, head, &event);
}
static void explorebook_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event); explorebook_book_on_started(state, head, &event);
}
static void explorebook_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); explorebook_book_on_clock_tick(state, head, &event);
}
static void explorebook_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); explorebook_book_on_clock_wake(state, head, &event);
}

static const ev_entry *const explorebook_slots[] = {
    &explore_target_entry, &explore_judged_entry, &explore_found_entry, &explore_checked_entry,
    &explore_case_opened_entry, &explore_case_seen_entry, &explore_case_closed_entry, &explore_rule_changed_entry,
    &explore_paused_entry, &explore_limit_set_entry, &explore_found_again_entry, &explore_rule_named_entry,
    &explore_rule_said_entry, &explore_switched_entry, &explore_refused_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit explorebook_target_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .most = EXPLOREBOOK_PER_STEP, .entry = &explore_rule_changed_entry},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit explorebook_judged_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .most = EXPLOREBOOK_PER_STEP, .entry = &explore_rule_changed_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit explorebook_clock_tick_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .most = EXPLOREBOOK_PER_STEP, .entry = &explore_rule_changed_entry},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit explorebook_found_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .most = 1, .entry = &explore_rule_changed_entry},
    {.kind = EXPLOREBOOK_SLOT_CASE_OPENED, .most = 1, .entry = &explore_case_opened_entry},
    {.kind = EXPLOREBOOK_SLOT_CASE_SEEN, .most = 1, .entry = &explore_case_seen_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_checked_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_CASE_OPENED, .most = 1, .entry = &explore_case_opened_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_case_opened_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_PAUSED, .most = 2, .entry = &explore_paused_entry},
};
static const ev_emit explorebook_rule_named_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_rule_said_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_CASE_CLOSED, .most = 1, .entry = &explore_case_closed_entry},
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .most = 1, .entry = &explore_rule_changed_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_case_closed_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_PAUSED, .most = 1, .entry = &explore_paused_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_limit_set_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_PAUSED, .most = 1, .entry = &explore_paused_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_switched_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_PAUSED, .most = 1, .entry = &explore_paused_entry},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit explorebook_started_emits[] = {
    {.kind = EXPLOREBOOK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler explorebook_handlers[] = {
    {.kind = EXPLOREBOOK_SLOT_TARGET, .least = sizeof(explore_target), .entry = &explore_target_entry,
     .handle = explorebook_thunk_target, .emits = explorebook_target_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_JUDGED, .least = sizeof(explore_judged), .entry = &explore_judged_entry,
     .handle = explorebook_thunk_judged, .emits = explorebook_judged_emits, .emit_count = 3},
    {.kind = EXPLOREBOOK_SLOT_FOUND, .least = sizeof(explore_found), .entry = &explore_found_entry,
     .handle = explorebook_thunk_found, .emits = explorebook_found_emits, .emit_count = 4},
    {.kind = EXPLOREBOOK_SLOT_CHECKED, .least = sizeof(explore_checked), .entry = &explore_checked_entry,
     .handle = explorebook_thunk_checked, .emits = explorebook_checked_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_CASE_CLOSED, .least = sizeof(explore_case_closed), .entry = &explore_case_closed_entry,
     .handle = explorebook_thunk_case_closed, .emits = explorebook_case_closed_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_LIMIT_SET, .least = sizeof(explore_limit_set), .entry = &explore_limit_set_entry,
     .handle = explorebook_thunk_limit_set, .emits = explorebook_limit_set_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_FOUND_AGAIN, .least = sizeof(explore_found_again), .entry = &explore_found_again_entry,
     .handle = explorebook_thunk_found_again, .emits = explorebook_found_emits, .emit_count = 4},
    {.kind = EXPLOREBOOK_SLOT_RULE_NAMED, .least = sizeof(explore_rule_named), .entry = &explore_rule_named_entry,
     .handle = explorebook_thunk_rule_named, .emits = explorebook_rule_named_emits, .emit_count = 1},
    {.kind = EXPLOREBOOK_SLOT_RULE_SAID, .least = sizeof(explore_rule_said), .entry = &explore_rule_said_entry,
     .handle = explorebook_thunk_rule_said, .emits = explorebook_rule_said_emits, .emit_count = 3},
    {.kind = EXPLOREBOOK_SLOT_SWITCHED, .least = sizeof(explore_switched), .entry = &explore_switched_entry,
     .handle = explorebook_thunk_switched, .emits = explorebook_switched_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = explorebook_thunk_clock_tick, .emits = explorebook_clock_tick_emits, .emit_count = 2},
    {.kind = EXPLOREBOOK_SLOT_CASE_OPENED, .least = sizeof(explore_case_opened), .entry = &explore_case_opened_entry,
     .handle = explorebook_thunk_case_opened, .emits = explorebook_case_opened_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = explorebook_thunk_started, .emits = explorebook_started_emits, .emit_count = 1},
};

static const ev_fold explorebook_book_folds[] = {
    {.kind = EXPLOREBOOK_SLOT_TARGET, .least = sizeof(explore_target), .entry = &explore_target_entry,
     .fold = explorebook_book_thunk_target},
    {.kind = EXPLOREBOOK_SLOT_JUDGED, .least = sizeof(explore_judged), .entry = &explore_judged_entry,
     .fold = explorebook_book_thunk_judged},
    {.kind = EXPLOREBOOK_SLOT_FOUND, .least = sizeof(explore_found), .entry = &explore_found_entry,
     .fold = explorebook_book_thunk_found},
    {.kind = EXPLOREBOOK_SLOT_CHECKED, .least = sizeof(explore_checked), .entry = &explore_checked_entry,
     .fold = explorebook_book_thunk_checked},
    {.kind = EXPLOREBOOK_SLOT_CASE_OPENED, .least = sizeof(explore_case_opened), .entry = &explore_case_opened_entry,
     .fold = explorebook_book_thunk_case_opened},
    {.kind = EXPLOREBOOK_SLOT_CASE_SEEN, .least = sizeof(explore_case_seen), .entry = &explore_case_seen_entry,
     .fold = explorebook_book_thunk_case_seen},
    {.kind = EXPLOREBOOK_SLOT_CASE_CLOSED, .least = sizeof(explore_case_closed), .entry = &explore_case_closed_entry,
     .fold = explorebook_book_thunk_case_closed},
    {.kind = EXPLOREBOOK_SLOT_RULE_CHANGED, .least = sizeof(explore_rule_changed), .entry = &explore_rule_changed_entry,
     .fold = explorebook_book_thunk_rule_changed},
    {.kind = EXPLOREBOOK_SLOT_PAUSED, .least = sizeof(explore_paused), .entry = &explore_paused_entry,
     .fold = explorebook_book_thunk_paused},
    {.kind = EXPLOREBOOK_SLOT_LIMIT_SET, .least = sizeof(explore_limit_set), .entry = &explore_limit_set_entry,
     .fold = explorebook_book_thunk_limit_set},
    {.kind = EXPLOREBOOK_SLOT_FOUND_AGAIN, .least = sizeof(explore_found_again), .entry = &explore_found_again_entry,
     .fold = explorebook_book_thunk_found_again},
    {.kind = EXPLOREBOOK_SLOT_RULE_NAMED, .least = sizeof(explore_rule_named), .entry = &explore_rule_named_entry,
     .fold = explorebook_book_thunk_rule_named},
    {.kind = EXPLOREBOOK_SLOT_REFUSED, .least = sizeof(explore_refused), .entry = &explore_refused_entry,
     .fold = explorebook_book_thunk_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = explorebook_book_thunk_started},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = explorebook_book_thunk_clock_tick},
    {.kind = EXPLOREBOOK_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = explorebook_book_thunk_clock_wake},
};

static const ev_selector explorebook_selectors[] = {
    {.name = "explore.explorebook", .offset = offsetof(explorebook_state, book), .bytes = sizeof(explorebook_book),
     .folds = explorebook_book_folds, .fold_count = sizeof explorebook_book_folds / sizeof explorebook_book_folds[0]},
};

static const ev_read explorebook_reads[] = {
    {.selector = "explore.explorebook", .bytes = sizeof(explorebook_book)},
};

const ev_module explorebook_module = {
    .name = "explore.explorebook",
    .handlers = explorebook_handlers,
    .handler_count = sizeof explorebook_handlers / sizeof explorebook_handlers[0],
    .reads = explorebook_reads,
    .read_count = sizeof explorebook_reads / sizeof explorebook_reads[0],
    .selectors = explorebook_selectors,
    .selector_count = sizeof explorebook_selectors / sizeof explorebook_selectors[0],
    .slots = explorebook_slots,
    .slot_count = sizeof explorebook_slots / sizeof explorebook_slots[0],
    .state_bytes = sizeof(explorebook_state),
    .scratch_bytes = sizeof(explorebook_scratch),
};

const explorebook_book *explorebook_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(explorebook_book));
}
bool explorebook_emit_refused(ev_out *out, const explore_refused *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool explorebook_emit_paused(ev_out *out, const explore_paused *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_PAUSED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool explorebook_emit_rule_changed(ev_out *out, const explore_rule_changed *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_RULE_CHANGED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *explorebook_emit_case_opened(ev_out *out, const explore_case_opened *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_CASE_OPENED, EXPLORE_CASE_OPENED_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool explorebook_emit_case_seen(ev_out *out, const explore_case_seen *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_CASE_SEEN, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool explorebook_emit_case_closed(ev_out *out, const explore_case_closed *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREBOOK_SLOT_CASE_CLOSED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
