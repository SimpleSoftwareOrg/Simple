#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/src/acts_glue.h"

static void acts_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    acts_on_asked(view, head, &event, out);
}

static void acts_thunk_agreed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    acts_agreed event;
    memcpy(&event, payload, sizeof event);
    acts_on_agreed(view, head, &event, out);
}

static void acts_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    acts_on_tick(view, head, &event, out);
}

static void acts_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    acts_on_started(view, head, &event, out);
}

static void acts_waiting_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    acts_waiting_on_asked(state, head, &event, tail);
}

static void acts_waiting_thunk_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    acts_waiting_on_accepted(state, head, &event);
}

static void acts_waiting_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    acts_waiting_on_ended(state, head, &event);
}

static void acts_clock_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    acts_clock_on_tick(state, head, &event);
}

static void acts_clock_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    acts_clock_on_started(state, head, &event);
}

static void acts_clock_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    acts_clock_on_wake(state, head, &event);
}

static const ev_entry *const acts_slots[] = {&acts_asked_entry,       &acts_agreed_entry, &acts_ended_entry, &acts_accepted_entry,
                                             &acts_not_counted_entry, &clock_tick_entry,  &clock_wake_entry};

static const ev_emit acts_asked_emits[] = {
    {.kind = ACTS_SLOT_ENDED, .most = ACTS_OPEN_MOST, .entry = &acts_ended_entry},
    {.kind = ACTS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit acts_agreed_emits[] = {
    {.kind = ACTS_SLOT_ACCEPTED, .most = 1, .entry = &acts_accepted_entry},
    {.kind = ACTS_SLOT_NOT_COUNTED, .most = 1, .entry = &acts_not_counted_entry},
    {.kind = ACTS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit acts_tick_emits[] = {
    {.kind = ACTS_SLOT_ENDED, .most = ACTS_OPEN_MOST, .entry = &acts_ended_entry},
    {.kind = ACTS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit acts_started_emits[] = {
    {.kind = ACTS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler acts_handlers[] = {
    {.kind = ACTS_SLOT_ASKED, .least = sizeof(acts_asked), .entry = &acts_asked_entry, .handle = acts_thunk_asked,
     .emits = acts_asked_emits, .emit_count = sizeof acts_asked_emits / sizeof acts_asked_emits[0]},
    {.kind = ACTS_SLOT_AGREED, .least = sizeof(acts_agreed), .entry = &acts_agreed_entry, .handle = acts_thunk_agreed,
     .emits = acts_agreed_emits, .emit_count = sizeof acts_agreed_emits / sizeof acts_agreed_emits[0]},
    {.kind = ACTS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = acts_thunk_tick,
     .emits = acts_tick_emits, .emit_count = sizeof acts_tick_emits / sizeof acts_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = acts_thunk_started,
     .emits = acts_started_emits, .emit_count = sizeof acts_started_emits / sizeof acts_started_emits[0]},
};

static const ev_fold acts_waiting_folds[] = {
    {.kind = ACTS_SLOT_ASKED, .least = sizeof(acts_asked), .entry = &acts_asked_entry, .fold = acts_waiting_thunk_asked},
    {.kind = ACTS_SLOT_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry, .fold = acts_waiting_thunk_accepted},
    {.kind = ACTS_SLOT_ENDED, .least = sizeof(acts_ended), .entry = &acts_ended_entry, .fold = acts_waiting_thunk_ended},
};

static const ev_fold acts_clock_folds[] = {
    {.kind = ACTS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = acts_clock_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = acts_clock_thunk_started},
    {.kind = ACTS_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = acts_clock_thunk_wake},
};

static const ev_selector acts_selectors[] = {
    {.name = "acts.waiting", .offset = offsetof(acts_state, waiting), .bytes = sizeof(acts_waiting),
     .folds = acts_waiting_folds, .fold_count = sizeof acts_waiting_folds / sizeof acts_waiting_folds[0]},
    {.name = "acts.clock", .offset = offsetof(acts_state, clock), .bytes = sizeof(acts_clock),
     .folds = acts_clock_folds, .fold_count = sizeof acts_clock_folds / sizeof acts_clock_folds[0]},
};

static const ev_read acts_reads[] = {
    {.selector = "acts.waiting", .bytes = sizeof(acts_waiting)},
    {.selector = "acts.clock", .bytes = sizeof(acts_clock)},
    {.selector = "members.members", .bytes = sizeof(people_members)},
    {.selector = "members.teams", .bytes = sizeof(people_teams)},
    {.selector = "passkeys.keys", .bytes = sizeof(passkeys_keys)},
};

const ev_module acts_module = {
    .name = "acts.book",
    .handlers = acts_handlers,
    .handler_count = sizeof acts_handlers / sizeof acts_handlers[0],
    .reads = acts_reads,
    .read_count = sizeof acts_reads / sizeof acts_reads[0],
    .selectors = acts_selectors,
    .selector_count = sizeof acts_selectors / sizeof acts_selectors[0],
    .slots = acts_slots,
    .slot_count = sizeof acts_slots / sizeof acts_slots[0],
    .state_bytes = sizeof(acts_state),
    .scratch_bytes = sizeof(acts_waiting),
};

const acts_waiting *acts_read_waiting(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(acts_waiting));
}

const acts_clock *acts_read_clock(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(acts_clock));
}

const people_members *acts_read_members(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(people_members));
}

const people_teams *acts_read_teams(const ev_view *view) {
    enum { row = 3 };
    return ev_view_state(view, row, sizeof(people_teams));
}

const passkeys_keys *acts_read_keys(const ev_view *view) {
    enum { row = 4 };
    return ev_view_state(view, row, sizeof(passkeys_keys));
}

void acts_emit_ended(ev_out *out, const acts_ended *event) {
    unsigned char *payload = ev_reserve(out, ACTS_SLOT_ENDED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool acts_emit_accepted(ev_out *out, const acts_accepted *event) {
    unsigned char *payload = ev_reserve(out, ACTS_SLOT_ACCEPTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void acts_emit_not_counted(ev_out *out, const acts_not_counted *event) {
    unsigned char *payload = ev_reserve(out, ACTS_SLOT_NOT_COUNTED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}
