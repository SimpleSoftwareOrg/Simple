#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

static void accounts_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    accounts_on_asked(view, head, &event, out);
}

static void accounts_thunk_seat_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_seat_asked event;
    memcpy(&event, payload, sizeof event);
    accounts_on_seat_asked(view, head, &event, out);
}

static void accounts_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    accounts_on_tick(view, head, &event, out);
}

static void accounts_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    accounts_on_started(view, head, &event, out);
}

static void accounts_book_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    accounts_book_on_added(state, head, &event, tail);
}

static void accounts_book_thunk_changed(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_changed event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_changed(state, head, &event);
}

static void accounts_book_thunk_lent(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_lent event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_lent(state, head, &event);
}

static void accounts_book_thunk_bound(void *state, const ev_head *head, const unsigned char *payload) {
    crew_account_bound event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_bound(state, head, &event);
}

static void accounts_book_thunk_ruled(void *state, const ev_head *head, const unsigned char *payload) {
    crew_vendor_rule event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_ruled(state, head, &event);
}

static void accounts_book_thunk_seat_asked(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_asked event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_seat_asked(state, head, &event);
}

static void accounts_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_tick(state, head, &event);
}

static void accounts_book_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_wake(state, head, &event);
}

static void accounts_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    accounts_book_on_started(state, head, &event);
}

static const ev_emit accounts_asked_emits[] = {
    {.kind = CREW_KIND_ACCOUNT_ADDED, .most = 1, .entry = &crew_account_added_entry},
    {.kind = CREW_KIND_ACCOUNT_CHANGED, .most = 1, .entry = &crew_account_changed_entry},
    {.kind = CREW_KIND_ACCOUNT_LENT, .most = 1, .entry = &crew_account_lent_entry},
    {.kind = CREW_KIND_ACCOUNT_BOUND, .most = 1, .entry = &crew_account_bound_entry},
    {.kind = CREW_KIND_VENDOR_RULE, .most = 1, .entry = &crew_vendor_rule_entry},
    {.kind = CREW_KIND_ANSWERED, .most = 1, .entry = &crew_answered_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit accounts_seat_asked_emits[] = {
    {.kind = CREW_KIND_ACCOUNT_BOUND, .most = CREW_VENDOR_MOST, .entry = &crew_account_bound_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit accounts_tick_emits[] = {
    {.kind = CREW_KIND_ACCOUNT_LENT, .most = ACCOUNTS_ENDS_MOST, .entry = &crew_account_lent_entry},
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit accounts_started_emits[] = {
    {.kind = CREW_KIND_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler accounts_handlers[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .handle = accounts_thunk_asked,
     .emits = accounts_asked_emits, .emit_count = sizeof accounts_asked_emits / sizeof accounts_asked_emits[0]},
    {.kind = CREW_KIND_SEAT_ASKED, .least = sizeof(crew_seat_asked), .entry = &crew_seat_asked_entry, .handle = accounts_thunk_seat_asked,
     .emits = accounts_seat_asked_emits, .emit_count = sizeof accounts_seat_asked_emits / sizeof accounts_seat_asked_emits[0]},
    {.kind = CREW_KIND_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = accounts_thunk_tick,
     .emits = accounts_tick_emits, .emit_count = sizeof accounts_tick_emits / sizeof accounts_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = accounts_thunk_started,
     .emits = accounts_started_emits, .emit_count = sizeof accounts_started_emits / sizeof accounts_started_emits[0]},
};

static const ev_fold accounts_book_folds[] = {
    {.kind = CREW_KIND_ACCOUNT_ADDED, .least = sizeof(crew_account_added), .entry = &crew_account_added_entry,
     .fold = accounts_book_thunk_added},
    {.kind = CREW_KIND_ACCOUNT_CHANGED, .least = sizeof(crew_account_changed), .entry = &crew_account_changed_entry,
     .fold = accounts_book_thunk_changed},
    {.kind = CREW_KIND_ACCOUNT_LENT, .least = sizeof(crew_account_lent), .entry = &crew_account_lent_entry,
     .fold = accounts_book_thunk_lent},
    {.kind = CREW_KIND_ACCOUNT_BOUND, .least = sizeof(crew_account_bound), .entry = &crew_account_bound_entry,
     .fold = accounts_book_thunk_bound},
    {.kind = CREW_KIND_VENDOR_RULE, .least = sizeof(crew_vendor_rule), .entry = &crew_vendor_rule_entry,
     .fold = accounts_book_thunk_ruled},
    {.kind = CREW_KIND_SEAT_ASKED, .least = sizeof(crew_seat_asked), .entry = &crew_seat_asked_entry,
     .fold = accounts_book_thunk_seat_asked},
    {.kind = CREW_KIND_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = accounts_book_thunk_tick},
    {.kind = CREW_KIND_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = accounts_book_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = accounts_book_thunk_started},
};

static const ev_selector accounts_selectors[] = {
    {.name = "work.accounts", .offset = offsetof(accounts_state, book), .bytes = sizeof(accounts_book),
     .folds = accounts_book_folds, .fold_count = sizeof accounts_book_folds / sizeof accounts_book_folds[0]},
};

static const ev_read accounts_reads[] = {
    {.selector = "work.accounts", .bytes = sizeof(accounts_book)},
};

const ev_module accounts_module = {
    .name = "work.accounts",
    .handlers = accounts_handlers,
    .handler_count = sizeof accounts_handlers / sizeof accounts_handlers[0],
    .reads = accounts_reads,
    .read_count = sizeof accounts_reads / sizeof accounts_reads[0],
    .selectors = accounts_selectors,
    .selector_count = sizeof accounts_selectors / sizeof accounts_selectors[0],
    .state_bytes = sizeof(accounts_state),
    .scratch_bytes = ACCOUNTS_BOOK_BYTES,
};

const accounts_book *accounts_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(accounts_book));
}

unsigned char *accounts_emit_added(ev_out *out, const crew_account_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ACCOUNT_ADDED, ACCOUNTS_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool accounts_emit_changed(ev_out *out, const crew_account_changed *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ACCOUNT_CHANGED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool accounts_emit_lent(ev_out *out, const crew_account_lent *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ACCOUNT_LENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool accounts_emit_bound(ev_out *out, const crew_account_bound *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ACCOUNT_BOUND, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool accounts_emit_ruled(ev_out *out, const crew_vendor_rule *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_VENDOR_RULE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool accounts_emit_answered(ev_out *out, const crew_answered *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
