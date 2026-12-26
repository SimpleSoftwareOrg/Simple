#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/limits/src/limits_glue.h"

static void limits_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    limits_on_asked(view, head, &event, out);
}

static void limits_thunk_seat_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_seat_ended event;
    memcpy(&event, payload, sizeof event);
    limits_on_seat_ended(view, head, &event, out);
}

static void limits_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    limits_on_stored(view, head, &event, out);
}

static void limits_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    limits_on_tick(view, head, &event, out);
}

static void limits_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    limits_on_started(view, head, &event, out);
}

static void limits_book_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_added event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_added(state, head, &event);
}

static void limits_book_thunk_changed(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_changed event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_changed(state, head, &event);
}

static void limits_book_thunk_seen(void *state, const ev_head *head, const unsigned char *payload) {
    crew_limit_seen event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_seen(state, head, &event);
}

static void limits_book_thunk_pace(void *state, const ev_head *head, const unsigned char *payload) {
    crew_pace_changed event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_pace(state, head, &event);
}

static void limits_book_thunk_held(void *state, const ev_head *head, const unsigned char *payload) {
    crew_reset_held event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_held(state, head, &event);
}

static void limits_book_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_wanted event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_wanted(state, head, &event);
}

static void limits_book_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_stored(state, head, &event);
}

static void limits_book_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_kill_wanted event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_killed(state, head, &event);
}

static void limits_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_tick(state, head, &event);
}

static void limits_book_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_wake(state, head, &event);
}

static void limits_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    limits_book_on_started(state, head, &event);
}

static const ev_emit limits_asked_emits[] = {
    {.kind = CREW_KIND_RESET_HELD, .most = 1, .entry = &crew_reset_held_entry},
    {.kind = CREW_KIND_ANSWERED, .most = 1, .entry = &crew_answered_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit limits_seat_ended_emits[] = {
    {.kind = CREW_KIND_LIMIT_SEEN, .most = 1, .entry = &crew_limit_seen_entry},
    {.kind = CREW_KIND_PACE_CHANGED, .most = LIMITS_SENT_MOST, .entry = &crew_pace_changed_entry},
    {.kind = CREW_KIND_RESET_HELD, .most = LIMITS_ACCOUNTS, .entry = &crew_reset_held_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit limits_stored_emits[] = {
    {.kind = CREW_KIND_LIMIT_SEEN, .most = LIMITS_SENT_MOST, .entry = &crew_limit_seen_entry},
    {.kind = CREW_KIND_PACE_CHANGED, .most = LIMITS_SENT_MOST, .entry = &crew_pace_changed_entry},
    {.kind = CREW_KIND_RESET_HELD, .most = LIMITS_ACCOUNTS, .entry = &crew_reset_held_entry},
    {.kind = CREW_KIND_PROC_KILL_WANTED, .most = 1, .entry = &proc_kill_wanted_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit limits_tick_emits[] = {
    {.kind = CREW_KIND_PROC_START_WANTED, .most = 1, .entry = &proc_start_wanted_entry},
    {.kind = CREW_KIND_PACE_CHANGED, .most = LIMITS_SENT_MOST, .entry = &crew_pace_changed_entry},
    {.kind = CREW_KIND_RESET_HELD, .most = LIMITS_ACCOUNTS, .entry = &crew_reset_held_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit limits_started_emits[] = {
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler limits_handlers[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .handle = limits_thunk_asked,
     .emits = limits_asked_emits, .emit_count = sizeof limits_asked_emits / sizeof limits_asked_emits[0]},
    {.kind = CREW_KIND_SEAT_ENDED, .least = sizeof(crew_seat_ended), .entry = &crew_seat_ended_entry, .handle = limits_thunk_seat_ended,
     .emits = limits_seat_ended_emits, .emit_count = sizeof limits_seat_ended_emits / sizeof limits_seat_ended_emits[0]},
    {.kind = CREW_KIND_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry, .handle = limits_thunk_stored,
     .emits = limits_stored_emits, .emit_count = sizeof limits_stored_emits / sizeof limits_stored_emits[0]},
    {.kind = CREW_KIND_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = limits_thunk_tick,
     .emits = limits_tick_emits, .emit_count = sizeof limits_tick_emits / sizeof limits_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = limits_thunk_started,
     .emits = limits_started_emits, .emit_count = sizeof limits_started_emits / sizeof limits_started_emits[0]},
};

static const ev_fold limits_book_folds[] = {
    {.kind = CREW_KIND_ACCOUNT_ADDED, .least = sizeof(crew_account_added), .entry = &crew_account_added_entry, .fold = limits_book_thunk_added},
    {.kind = CREW_KIND_ACCOUNT_CHANGED, .least = sizeof(crew_account_changed), .entry = &crew_account_changed_entry, .fold = limits_book_thunk_changed},
    {.kind = CREW_KIND_LIMIT_SEEN, .least = sizeof(crew_limit_seen), .entry = &crew_limit_seen_entry, .fold = limits_book_thunk_seen},
    {.kind = CREW_KIND_PACE_CHANGED, .least = sizeof(crew_pace_changed), .entry = &crew_pace_changed_entry, .fold = limits_book_thunk_pace},
    {.kind = CREW_KIND_RESET_HELD, .least = sizeof(crew_reset_held), .entry = &crew_reset_held_entry, .fold = limits_book_thunk_held},
    {.kind = CREW_KIND_PROC_START_WANTED, .least = sizeof(proc_start_wanted), .entry = &proc_start_wanted_entry, .fold = limits_book_thunk_wanted},
    {.kind = CREW_KIND_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry, .fold = limits_book_thunk_stored},
    {.kind = CREW_KIND_PROC_KILL_WANTED, .least = sizeof(proc_kill_wanted), .entry = &proc_kill_wanted_entry, .fold = limits_book_thunk_killed},
    {.kind = CREW_KIND_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = limits_book_thunk_tick},
    {.kind = CREW_KIND_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = limits_book_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = limits_book_thunk_started},
};

static const ev_selector limits_selectors[] = {
    {.name = "work.limits", .offset = offsetof(limits_state, book), .bytes = sizeof(limits_book),
     .folds = limits_book_folds, .fold_count = sizeof limits_book_folds / sizeof limits_book_folds[0]},
};

static const ev_read limits_reads[] = {
    {.selector = "work.limits", .bytes = sizeof(limits_book)},
};

const ev_module limits_module = {
    .name = "work.limits",
    .handlers = limits_handlers,
    .handler_count = sizeof limits_handlers / sizeof limits_handlers[0],
    .reads = limits_reads,
    .read_count = sizeof limits_reads / sizeof limits_reads[0],
    .selectors = limits_selectors,
    .selector_count = sizeof limits_selectors / sizeof limits_selectors[0],
    .state_bytes = sizeof(limits_state),
    .scratch_bytes = LIMITS_BOOK_BYTES,
};

const limits_book *limits_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(limits_book));
}

unsigned char *limits_emit_wanted(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_PROC_START_WANTED, PROC_START_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool limits_emit_seen(ev_out *out, const crew_limit_seen *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_LIMIT_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool limits_emit_pace(ev_out *out, const crew_pace_changed *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_PACE_CHANGED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool limits_emit_held(ev_out *out, const crew_reset_held *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_RESET_HELD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool limits_emit_answered(ev_out *out, const crew_answered *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool limits_emit_kill(ev_out *out, const proc_kill_wanted *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_PROC_KILL_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
