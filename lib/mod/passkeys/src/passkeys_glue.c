#include <stddef.h>
#include <string.h>

#include "lib/mod/passkeys/src/passkeys_glue.h"

static void passkeys_thunk_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    passkeys_removed event;
    memcpy(&event, payload, sizeof event);
    passkeys_on_removed(view, head, &event, out);
}

static void passkeys_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    passkeys_session_opened event;
    memcpy(&event, payload, sizeof event);
    passkeys_on_opened(view, head, &event, out);
}

static void passkeys_thunk_person_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_person_removed event;
    memcpy(&event, payload, sizeof event);
    passkeys_on_person_removed(view, head, &event, out);
}

static void passkeys_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    passkeys_on_tick(view, head, &event, out);
}

static void passkeys_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    passkeys_on_started(view, head, &event, out);
}

static void passkeys_keys_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    passkeys_keys_on_added(state, head, &event, tail);
}

static void passkeys_keys_thunk_used(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_used event;
    memcpy(&event, payload, sizeof event);
    passkeys_keys_on_used(state, head, &event);
}

static void passkeys_keys_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_refused event;
    memcpy(&event, payload, sizeof event);
    passkeys_keys_on_refused(state, head, &event);
}

static void passkeys_keys_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_removed event;
    memcpy(&event, payload, sizeof event);
    passkeys_keys_on_removed(state, head, &event);
}

static void passkeys_sessions_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_session_opened event;
    memcpy(&event, payload, sizeof event);
    passkeys_sessions_on_opened(state, head, &event);
}

static void passkeys_sessions_thunk_kept(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_session_kept event;
    memcpy(&event, payload, sizeof event);
    passkeys_sessions_on_kept(state, head, &event);
}

static void passkeys_sessions_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    passkeys_session_ended event;
    memcpy(&event, payload, sizeof event);
    passkeys_sessions_on_ended(state, head, &event);
}

static void passkeys_clock_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    passkeys_clock_on_tick(state, head, &event);
}

static void passkeys_clock_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    passkeys_clock_on_started(state, head, &event);
}

static void passkeys_clock_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    passkeys_clock_on_wake(state, head, &event);
}

static const ev_entry *const passkeys_slots[] = {
    &passkeys_added_entry,          &passkeys_used_entry,         &passkeys_refused_entry,       &passkeys_removed_entry,
    &passkeys_session_opened_entry, &passkeys_session_kept_entry, &passkeys_session_ended_entry, &people_person_removed_entry,
    &clock_tick_entry,              &clock_wake_entry};

static const ev_emit passkeys_removed_emits[] = {
    {.kind = PASSKEYS_SLOT_ENDED, .most = PASSKEYS_SESSIONS_PER_PERSON, .entry = &passkeys_session_ended_entry},
};

static const ev_emit passkeys_opened_emits[] = {
    {.kind = PASSKEYS_SLOT_ENDED, .most = 2, .entry = &passkeys_session_ended_entry},
    {.kind = PASSKEYS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit passkeys_person_emits[] = {
    {.kind = PASSKEYS_SLOT_ENDED, .most = PASSKEYS_SESSIONS_PER_PERSON, .entry = &passkeys_session_ended_entry},
    {.kind = PASSKEYS_SLOT_REMOVED, .most = PASSKEYS_KEYS_PER_PERSON, .entry = &passkeys_removed_entry},
};

static const ev_emit passkeys_tick_emits[] = {
    {.kind = PASSKEYS_SLOT_ENDED, .most = PASSKEYS_LATE_MOST, .entry = &passkeys_session_ended_entry},
    {.kind = PASSKEYS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit passkeys_started_emits[] = {
    {.kind = PASSKEYS_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler passkeys_handlers[] = {
    {.kind = PASSKEYS_SLOT_REMOVED, .least = sizeof(passkeys_removed), .entry = &passkeys_removed_entry,
     .handle = passkeys_thunk_removed, .emits = passkeys_removed_emits,
     .emit_count = sizeof passkeys_removed_emits / sizeof passkeys_removed_emits[0]},
    {.kind = PASSKEYS_SLOT_OPENED, .least = sizeof(passkeys_session_opened), .entry = &passkeys_session_opened_entry,
     .handle = passkeys_thunk_opened, .emits = passkeys_opened_emits,
     .emit_count = sizeof passkeys_opened_emits / sizeof passkeys_opened_emits[0]},
    {.kind = PASSKEYS_SLOT_PERSON_REMOVED, .least = sizeof(people_person_removed), .entry = &people_person_removed_entry,
     .handle = passkeys_thunk_person_removed, .emits = passkeys_person_emits,
     .emit_count = sizeof passkeys_person_emits / sizeof passkeys_person_emits[0]},
    {.kind = PASSKEYS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = passkeys_thunk_tick,
     .emits = passkeys_tick_emits, .emit_count = sizeof passkeys_tick_emits / sizeof passkeys_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = passkeys_thunk_started,
     .emits = passkeys_started_emits, .emit_count = sizeof passkeys_started_emits / sizeof passkeys_started_emits[0]},
};

static const ev_fold passkeys_keys_folds[] = {
    {.kind = PASSKEYS_SLOT_ADDED, .least = sizeof(passkeys_added), .entry = &passkeys_added_entry, .fold = passkeys_keys_thunk_added},
    {.kind = PASSKEYS_SLOT_USED, .least = sizeof(passkeys_used), .entry = &passkeys_used_entry, .fold = passkeys_keys_thunk_used},
    {.kind = PASSKEYS_SLOT_REFUSED, .least = sizeof(passkeys_refused), .entry = &passkeys_refused_entry, .fold = passkeys_keys_thunk_refused},
    {.kind = PASSKEYS_SLOT_REMOVED, .least = sizeof(passkeys_removed), .entry = &passkeys_removed_entry, .fold = passkeys_keys_thunk_removed},
};

static const ev_fold passkeys_sessions_folds[] = {
    {.kind = PASSKEYS_SLOT_OPENED, .least = sizeof(passkeys_session_opened), .entry = &passkeys_session_opened_entry, .fold = passkeys_sessions_thunk_opened},
    {.kind = PASSKEYS_SLOT_KEPT, .least = sizeof(passkeys_session_kept), .entry = &passkeys_session_kept_entry, .fold = passkeys_sessions_thunk_kept},
    {.kind = PASSKEYS_SLOT_ENDED, .least = sizeof(passkeys_session_ended), .entry = &passkeys_session_ended_entry, .fold = passkeys_sessions_thunk_ended},
};

static const ev_fold passkeys_clock_folds[] = {
    {.kind = PASSKEYS_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = passkeys_clock_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = passkeys_clock_thunk_started},
    {.kind = PASSKEYS_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = passkeys_clock_thunk_wake},
};

static const ev_selector passkeys_selectors[] = {
    {.name = "passkeys.keys", .offset = offsetof(passkeys_state, keys), .bytes = sizeof(passkeys_keys),
     .folds = passkeys_keys_folds, .fold_count = sizeof passkeys_keys_folds / sizeof passkeys_keys_folds[0]},
    {.name = "passkeys.sessions", .offset = offsetof(passkeys_state, sessions), .bytes = sizeof(passkeys_sessions),
     .folds = passkeys_sessions_folds, .fold_count = sizeof passkeys_sessions_folds / sizeof passkeys_sessions_folds[0]},
    {.name = "passkeys.clock", .offset = offsetof(passkeys_state, clock), .bytes = sizeof(passkeys_clock),
     .folds = passkeys_clock_folds, .fold_count = sizeof passkeys_clock_folds / sizeof passkeys_clock_folds[0]},
};

static const ev_read passkeys_reads[] = {
    {.selector = "passkeys.keys", .bytes = sizeof(passkeys_keys)},
    {.selector = "passkeys.sessions", .bytes = sizeof(passkeys_sessions)},
    {.selector = "passkeys.clock", .bytes = sizeof(passkeys_clock)},
};

const ev_module passkeys_module = {
    .name = "passkeys.book",
    .handlers = passkeys_handlers,
    .handler_count = sizeof passkeys_handlers / sizeof passkeys_handlers[0],
    .reads = passkeys_reads,
    .read_count = sizeof passkeys_reads / sizeof passkeys_reads[0],
    .selectors = passkeys_selectors,
    .selector_count = sizeof passkeys_selectors / sizeof passkeys_selectors[0],
    .slots = passkeys_slots,
    .slot_count = sizeof passkeys_slots / sizeof passkeys_slots[0],
    .state_bytes = sizeof(passkeys_state),
    .scratch_bytes = sizeof(passkeys_sessions),
};

const passkeys_keys *passkeys_read_keys(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(passkeys_keys));
}

const passkeys_sessions *passkeys_read_sessions(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(passkeys_sessions));
}

const passkeys_clock *passkeys_read_clock(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(passkeys_clock));
}

void passkeys_emit_removed(ev_out *out, const passkeys_removed *event) {
    unsigned char *payload = ev_reserve(out, PASSKEYS_SLOT_REMOVED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool passkeys_emit_ended(ev_out *out, const passkeys_session_ended *event) {
    unsigned char *payload = ev_reserve(out, PASSKEYS_SLOT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
