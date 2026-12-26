#include <stddef.h>
#include <string.h>

#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

enum {
    EXPLOREPLAN_SLOT_VERSION_TOLD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    EXPLOREPLAN_SLOT_TARGET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    EXPLOREPLAN_SLOT_TALLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    EXPLOREPLAN_SLOT_RESTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    EXPLOREPLAN_SLOT_CASE_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    EXPLOREPLAN_SLOT_CASE_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    EXPLOREPLAN_SLOT_SWITCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    EXPLOREPLAN_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    EXPLOREPLAN_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    EXPLOREPLAN_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9
};

static void exploreplan_thunk_version_told(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    explore_version_told event; memcpy(&event, payload, sizeof event);
    exploreplan_on_version_told(view, head, &event, out);
}
static void exploreplan_thunk_tally(const ev_view *view, const ev_head *head,
                                    const unsigned char *payload, ev_out *out) {
    explore_tally event; memcpy(&event, payload, sizeof event);
    exploreplan_on_tally(view, head, &event, out);
}
static void exploreplan_thunk_rested(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    explore_rested event; memcpy(&event, payload, sizeof event);
    exploreplan_on_rested(view, head, &event, out);
}
static void exploreplan_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event);
    exploreplan_on_clock_tick(view, head, &event, out);
}
static void exploreplan_thunk_started(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event);
    exploreplan_on_started(view, head, &event, out);
}

static void exploreplan_book_thunk_version_told(void *state, const ev_head *head, const unsigned char *payload) {
    explore_version_told event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    exploreplan_book_on_version_told(state, head, &event, tail);
}
static void exploreplan_book_thunk_target(void *state, const ev_head *head, const unsigned char *payload) {
    explore_target event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_target(state, head, &event);
}
static void exploreplan_book_thunk_tally(void *state, const ev_head *head, const unsigned char *payload) {
    explore_tally event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_tally(state, head, &event);
}
static void exploreplan_book_thunk_rested(void *state, const ev_head *head, const unsigned char *payload) {
    explore_rested event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_rested(state, head, &event);
}
static void exploreplan_book_thunk_case_opened(void *state, const ev_head *head, const unsigned char *payload) {
    explore_case_opened event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_case_opened(state, head, &event);
}
static void exploreplan_book_thunk_case_closed(void *state, const ev_head *head, const unsigned char *payload) {
    explore_case_closed event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_case_closed(state, head, &event);
}
static void exploreplan_book_thunk_switched(void *state, const ev_head *head, const unsigned char *payload) {
    explore_switched event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_switched(state, head, &event);
}
static void exploreplan_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    explore_refused event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_refused(state, head, &event);
}
static void exploreplan_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_clock_tick(state, head, &event);
}
static void exploreplan_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_clock_wake(state, head, &event);
}
static void exploreplan_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event);
    exploreplan_book_on_started(state, head, &event);
}

static const ev_entry *const exploreplan_slots[] = {
    &explore_version_told_entry, &explore_target_entry, &explore_tally_entry, &explore_rested_entry,
    &explore_case_opened_entry, &explore_case_closed_entry, &explore_switched_entry, &explore_refused_entry,
    &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit exploreplan_version_told_emits[] = {
    {.kind = EXPLOREPLAN_SLOT_TARGET, .most = EXPLOREPLAN_PER_STEP, .entry = &explore_target_entry},
    {.kind = EXPLOREPLAN_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
    {.kind = EXPLOREPLAN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit exploreplan_clock_tick_emits[] = {
    {.kind = EXPLOREPLAN_SLOT_TARGET, .most = EXPLOREPLAN_PER_STEP, .entry = &explore_target_entry},
    {.kind = EXPLOREPLAN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit exploreplan_tally_emits[] = {
    {.kind = EXPLOREPLAN_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit exploreplan_rested_emits[] = {
    {.kind = EXPLOREPLAN_SLOT_REFUSED, .most = 1, .entry = &explore_refused_entry},
};
static const ev_emit exploreplan_started_emits[] = {
    {.kind = EXPLOREPLAN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler exploreplan_handlers[] = {
    {.kind = EXPLOREPLAN_SLOT_VERSION_TOLD, .least = sizeof(explore_version_told), .entry = &explore_version_told_entry,
     .handle = exploreplan_thunk_version_told, .emits = exploreplan_version_told_emits, .emit_count = 3},
    {.kind = EXPLOREPLAN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = exploreplan_thunk_clock_tick, .emits = exploreplan_clock_tick_emits, .emit_count = 2},
    {.kind = EXPLOREPLAN_SLOT_TALLY, .least = sizeof(explore_tally), .entry = &explore_tally_entry,
     .handle = exploreplan_thunk_tally, .emits = exploreplan_tally_emits, .emit_count = 1},
    {.kind = EXPLOREPLAN_SLOT_RESTED, .least = sizeof(explore_rested), .entry = &explore_rested_entry,
     .handle = exploreplan_thunk_rested, .emits = exploreplan_rested_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = exploreplan_thunk_started, .emits = exploreplan_started_emits, .emit_count = 1},
};

static const ev_fold exploreplan_book_folds[] = {
    {.kind = EXPLOREPLAN_SLOT_VERSION_TOLD, .least = sizeof(explore_version_told), .entry = &explore_version_told_entry,
     .fold = exploreplan_book_thunk_version_told},
    {.kind = EXPLOREPLAN_SLOT_TARGET, .least = sizeof(explore_target), .entry = &explore_target_entry,
     .fold = exploreplan_book_thunk_target},
    {.kind = EXPLOREPLAN_SLOT_TALLY, .least = sizeof(explore_tally), .entry = &explore_tally_entry,
     .fold = exploreplan_book_thunk_tally},
    {.kind = EXPLOREPLAN_SLOT_RESTED, .least = sizeof(explore_rested), .entry = &explore_rested_entry,
     .fold = exploreplan_book_thunk_rested},
    {.kind = EXPLOREPLAN_SLOT_CASE_OPENED, .least = sizeof(explore_case_opened), .entry = &explore_case_opened_entry,
     .fold = exploreplan_book_thunk_case_opened},
    {.kind = EXPLOREPLAN_SLOT_CASE_CLOSED, .least = sizeof(explore_case_closed), .entry = &explore_case_closed_entry,
     .fold = exploreplan_book_thunk_case_closed},
    {.kind = EXPLOREPLAN_SLOT_SWITCHED, .least = sizeof(explore_switched), .entry = &explore_switched_entry,
     .fold = exploreplan_book_thunk_switched},
    {.kind = EXPLOREPLAN_SLOT_REFUSED, .least = sizeof(explore_refused), .entry = &explore_refused_entry,
     .fold = exploreplan_book_thunk_refused},
    {.kind = EXPLOREPLAN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = exploreplan_book_thunk_clock_tick},
    {.kind = EXPLOREPLAN_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = exploreplan_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = exploreplan_book_thunk_started},
};

static const ev_selector exploreplan_selectors[] = {
    {.name = "explore.exploreplan", .offset = offsetof(exploreplan_state, book), .bytes = sizeof(exploreplan_book),
     .folds = exploreplan_book_folds, .fold_count = sizeof exploreplan_book_folds / sizeof exploreplan_book_folds[0]},
};

static const ev_read exploreplan_reads[] = {
    {.selector = "explore.exploreplan", .bytes = sizeof(exploreplan_book)},
};

const ev_module exploreplan_module = {
    .name = "explore.exploreplan",
    .handlers = exploreplan_handlers,
    .handler_count = sizeof exploreplan_handlers / sizeof exploreplan_handlers[0],
    .reads = exploreplan_reads,
    .read_count = sizeof exploreplan_reads / sizeof exploreplan_reads[0],
    .selectors = exploreplan_selectors,
    .selector_count = sizeof exploreplan_selectors / sizeof exploreplan_selectors[0],
    .slots = exploreplan_slots,
    .slot_count = sizeof exploreplan_slots / sizeof exploreplan_slots[0],
    .state_bytes = sizeof(exploreplan_state),
    .scratch_bytes = sizeof(exploreplan_scratch),
};

const exploreplan_book *exploreplan_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(exploreplan_book));
}

bool exploreplan_emit_refused(ev_out *out, const explore_refused *event) {
    unsigned char *payload = ev_reserve(out, EXPLOREPLAN_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *exploreplan_emit_target_raw(ev_out *out, const explore_target *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EXPLOREPLAN_SLOT_TARGET, EXPLORE_TARGET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
