#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

enum {
    INTAKE_SLOT_BROUGHT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    INTAKE_SLOT_OFFERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    INTAKE_SLOT_AGREED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    INTAKE_SLOT_NOT_AGREED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    INTAKE_SLOT_WISHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    INTAKE_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    INTAKE_SLOT_JOINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    INTAKE_SLOT_HELD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    INTAKE_SLOT_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    INTAKE_SLOT_FIT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    INTAKE_SLOT_FITTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    INTAKE_SLOT_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    INTAKE_SLOT_SAID = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    INTAKE_SLOT_LANDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    INTAKE_SLOT_MOVED_OUTSIDE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    INTAKE_SLOT_DOOR = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    INTAKE_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    INTAKE_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17
};

static void intake_thunk_brought(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_brought event;
    memcpy(&event, payload, sizeof event);
    intake_on_brought(view, head, &event, out);
}

static void intake_thunk_offered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_offered event;
    memcpy(&event, payload, sizeof event);
    intake_on_offered(view, head, &event, out);
}

static void intake_thunk_agreed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_agreed event;
    memcpy(&event, payload, sizeof event);
    intake_on_agreed(view, head, &event, out);
}

static void intake_thunk_not_agreed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_not_agreed event;
    memcpy(&event, payload, sizeof event);
    intake_on_not_agreed(view, head, &event, out);
}

static void intake_thunk_wished(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_wished event;
    memcpy(&event, payload, sizeof event);
    intake_on_wished(view, head, &event, out);
}

static void intake_thunk_left(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_left event;
    memcpy(&event, payload, sizeof event);
    intake_on_left(view, head, &event, out);
}

static void intake_thunk_fitted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_fitted event;
    memcpy(&event, payload, sizeof event);
    intake_on_fitted(view, head, &event, out);
}

static void intake_thunk_said(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_said event;
    memcpy(&event, payload, sizeof event);
    intake_on_said(view, head, &event, out);
}

static void intake_thunk_landed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_landed event;
    memcpy(&event, payload, sizeof event);
    intake_on_landed(view, head, &event, out);
}

static void intake_thunk_moved_outside(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_moved_outside event;
    memcpy(&event, payload, sizeof event);
    intake_on_moved_outside(view, head, &event, out);
}

static void intake_thunk_door(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_door event;
    memcpy(&event, payload, sizeof event);
    intake_on_door(view, head, &event, out);
}

static void intake_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    intake_on_clock_tick(view, head, &event, out);
}

static void intake_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    intake_on_started(view, head, &event, out);
}

static void intake_book_thunk_offered(void *state, const ev_head *head, const unsigned char *payload) {
    landing_offered event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_offered(state, head, &event);
}

static void intake_book_thunk_agreed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_agreed event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_agreed(state, head, &event);
}

static void intake_book_thunk_not_agreed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_not_agreed event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_not_agreed(state, head, &event);
}

static void intake_book_thunk_wished(void *state, const ev_head *head, const unsigned char *payload) {
    landing_wished event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_wished(state, head, &event);
}

static void intake_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    landing_answered event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_answered(state, head, &event);
}

static void intake_book_thunk_joined(void *state, const ev_head *head, const unsigned char *payload) {
    landing_joined event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_joined(state, head, &event);
}

static void intake_book_thunk_held(void *state, const ev_head *head, const unsigned char *payload) {
    landing_held event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_held(state, head, &event);
}

static void intake_book_thunk_left(void *state, const ev_head *head, const unsigned char *payload) {
    landing_left event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_left(state, head, &event);
}

static void intake_book_thunk_fit_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fit_wanted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    intake_book_on_fit_wanted(state, head, &event, tail);
}

static void intake_book_thunk_fitted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fitted event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_fitted(state, head, &event);
}

static void intake_book_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    landing_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    intake_book_on_opened(state, head, &event, tail);
}

static void intake_book_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    landing_said event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_said(state, head, &event);
}

static void intake_book_thunk_landed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_landed event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_landed(state, head, &event);
}

static void intake_book_thunk_moved_outside(void *state, const ev_head *head, const unsigned char *payload) {
    landing_moved_outside event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_moved_outside(state, head, &event);
}

static void intake_book_thunk_door(void *state, const ev_head *head, const unsigned char *payload) {
    landing_door event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_door(state, head, &event);
}

static void intake_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_clock_tick(state, head, &event);
}

static void intake_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_clock_wake(state, head, &event);
}

static void intake_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    intake_book_on_started(state, head, &event);
}

static const ev_entry *const intake_slots[] = {
    &landing_brought_entry, &landing_offered_entry, &landing_agreed_entry, &landing_not_agreed_entry,
    &landing_wished_entry, &landing_answered_entry, &landing_joined_entry, &landing_held_entry,
    &landing_left_entry, &landing_fit_wanted_entry, &landing_fitted_entry,
    &landing_opened_entry, &landing_said_entry, &landing_landed_entry, &landing_moved_outside_entry,
    &landing_door_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit intake_brought_emits[] = {
    {.kind = INTAKE_SLOT_OFFERED, .most = 1, .entry = &landing_offered_entry},
    {.kind = INTAKE_SLOT_ANSWERED, .most = 1, .entry = &landing_answered_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = 1, .entry = &landing_left_entry},
};

static const ev_emit intake_offered_emits[] = {
    {.kind = INTAKE_SLOT_FIT_WANTED, .most = 1, .entry = &landing_fit_wanted_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_agreed_emits[] = {
    {.kind = INTAKE_SLOT_ANSWERED, .most = 1, .entry = &landing_answered_entry},
    {.kind = INTAKE_SLOT_JOINED, .most = 1, .entry = &landing_joined_entry},
    {.kind = INTAKE_SLOT_HELD, .most = 1, .entry = &landing_held_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_not_agreed_emits[] = {
    {.kind = INTAKE_SLOT_ANSWERED, .most = 1, .entry = &landing_answered_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = 1, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_wished_emits[] = {
    {.kind = INTAKE_SLOT_ANSWERED, .most = 1, .entry = &landing_answered_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = 1, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_left_emits[] = {
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_fitted_emits[] = {
    {.kind = INTAKE_SLOT_JOINED, .most = 1, .entry = &landing_joined_entry},
    {.kind = INTAKE_SLOT_HELD, .most = 1, .entry = &landing_held_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = 1, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_said_emits[] = {
    {.kind = INTAKE_SLOT_LEFT, .most = INTAKE_STEP_MANY, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_JOINED, .most = INTAKE_STEP_FEW, .entry = &landing_joined_entry},
    {.kind = INTAKE_SLOT_HELD, .most = INTAKE_STEP_FEW, .entry = &landing_held_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_landed_emits[] = {
    {.kind = INTAKE_SLOT_JOINED, .most = INTAKE_STEP_FEW, .entry = &landing_joined_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = INTAKE_STEP_FEW, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_HELD, .most = INTAKE_STEP_FEW, .entry = &landing_held_entry},
    {.kind = INTAKE_SLOT_FIT_WANTED, .most = INTAKE_STEP_FEW, .entry = &landing_fit_wanted_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_moved_outside_emits[] = {
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_door_emits[] = {
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_clock_tick_emits[] = {
    {.kind = INTAKE_SLOT_JOINED, .most = INTAKE_STEP_FEW, .entry = &landing_joined_entry},
    {.kind = INTAKE_SLOT_LEFT, .most = INTAKE_STEP_FEW, .entry = &landing_left_entry},
    {.kind = INTAKE_SLOT_HELD, .most = INTAKE_STEP_FEW, .entry = &landing_held_entry},
    {.kind = INTAKE_SLOT_FIT_WANTED, .most = INTAKE_STEP_FEW, .entry = &landing_fit_wanted_entry},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit intake_started_emits[] = {
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler intake_handlers[] = {
    {.kind = INTAKE_SLOT_BROUGHT, .least = sizeof(landing_brought), .entry = &landing_brought_entry, .handle = intake_thunk_brought,
     .emits = intake_brought_emits, .emit_count = sizeof intake_brought_emits / sizeof intake_brought_emits[0]},
    {.kind = INTAKE_SLOT_OFFERED, .least = sizeof(landing_offered), .entry = &landing_offered_entry, .handle = intake_thunk_offered,
     .emits = intake_offered_emits, .emit_count = sizeof intake_offered_emits / sizeof intake_offered_emits[0]},
    {.kind = INTAKE_SLOT_AGREED, .least = sizeof(landing_agreed), .entry = &landing_agreed_entry, .handle = intake_thunk_agreed,
     .emits = intake_agreed_emits, .emit_count = sizeof intake_agreed_emits / sizeof intake_agreed_emits[0]},
    {.kind = INTAKE_SLOT_NOT_AGREED, .least = sizeof(landing_not_agreed), .entry = &landing_not_agreed_entry, .handle = intake_thunk_not_agreed,
     .emits = intake_not_agreed_emits, .emit_count = sizeof intake_not_agreed_emits / sizeof intake_not_agreed_emits[0]},
    {.kind = INTAKE_SLOT_WISHED, .least = sizeof(landing_wished), .entry = &landing_wished_entry, .handle = intake_thunk_wished,
     .emits = intake_wished_emits, .emit_count = sizeof intake_wished_emits / sizeof intake_wished_emits[0]},
    {.kind = INTAKE_SLOT_LEFT, .least = sizeof(landing_left), .entry = &landing_left_entry, .handle = intake_thunk_left,
     .emits = intake_left_emits, .emit_count = sizeof intake_left_emits / sizeof intake_left_emits[0]},
    {.kind = INTAKE_SLOT_FITTED, .least = sizeof(landing_fitted), .entry = &landing_fitted_entry, .handle = intake_thunk_fitted,
     .emits = intake_fitted_emits, .emit_count = sizeof intake_fitted_emits / sizeof intake_fitted_emits[0]},
    {.kind = INTAKE_SLOT_SAID, .least = sizeof(landing_said), .entry = &landing_said_entry, .handle = intake_thunk_said,
     .emits = intake_said_emits, .emit_count = sizeof intake_said_emits / sizeof intake_said_emits[0]},
    {.kind = INTAKE_SLOT_LANDED, .least = sizeof(landing_landed), .entry = &landing_landed_entry, .handle = intake_thunk_landed,
     .emits = intake_landed_emits, .emit_count = sizeof intake_landed_emits / sizeof intake_landed_emits[0]},
    {.kind = INTAKE_SLOT_MOVED_OUTSIDE, .least = sizeof(landing_moved_outside), .entry = &landing_moved_outside_entry, .handle = intake_thunk_moved_outside,
     .emits = intake_moved_outside_emits, .emit_count = sizeof intake_moved_outside_emits / sizeof intake_moved_outside_emits[0]},
    {.kind = INTAKE_SLOT_DOOR, .least = sizeof(landing_door), .entry = &landing_door_entry, .handle = intake_thunk_door,
     .emits = intake_door_emits, .emit_count = sizeof intake_door_emits / sizeof intake_door_emits[0]},
    {.kind = INTAKE_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = intake_thunk_clock_tick,
     .emits = intake_clock_tick_emits, .emit_count = sizeof intake_clock_tick_emits / sizeof intake_clock_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = intake_thunk_started,
     .emits = intake_started_emits, .emit_count = sizeof intake_started_emits / sizeof intake_started_emits[0]},
};

static const ev_fold intake_book_folds[] = {
    {.kind = INTAKE_SLOT_OFFERED, .least = sizeof(landing_offered), .entry = &landing_offered_entry,
     .fold = intake_book_thunk_offered},
    {.kind = INTAKE_SLOT_AGREED, .least = sizeof(landing_agreed), .entry = &landing_agreed_entry,
     .fold = intake_book_thunk_agreed},
    {.kind = INTAKE_SLOT_NOT_AGREED, .least = sizeof(landing_not_agreed), .entry = &landing_not_agreed_entry,
     .fold = intake_book_thunk_not_agreed},
    {.kind = INTAKE_SLOT_WISHED, .least = sizeof(landing_wished), .entry = &landing_wished_entry,
     .fold = intake_book_thunk_wished},
    {.kind = INTAKE_SLOT_ANSWERED, .least = sizeof(landing_answered), .entry = &landing_answered_entry,
     .fold = intake_book_thunk_answered},
    {.kind = INTAKE_SLOT_JOINED, .least = sizeof(landing_joined), .entry = &landing_joined_entry,
     .fold = intake_book_thunk_joined},
    {.kind = INTAKE_SLOT_HELD, .least = sizeof(landing_held), .entry = &landing_held_entry,
     .fold = intake_book_thunk_held},
    {.kind = INTAKE_SLOT_LEFT, .least = sizeof(landing_left), .entry = &landing_left_entry,
     .fold = intake_book_thunk_left},
    {.kind = INTAKE_SLOT_FIT_WANTED, .least = sizeof(landing_fit_wanted), .entry = &landing_fit_wanted_entry,
     .fold = intake_book_thunk_fit_wanted},
    {.kind = INTAKE_SLOT_FITTED, .least = sizeof(landing_fitted), .entry = &landing_fitted_entry,
     .fold = intake_book_thunk_fitted},
    {.kind = INTAKE_SLOT_OPENED, .least = sizeof(landing_opened), .entry = &landing_opened_entry,
     .fold = intake_book_thunk_opened},
    {.kind = INTAKE_SLOT_SAID, .least = sizeof(landing_said), .entry = &landing_said_entry,
     .fold = intake_book_thunk_said},
    {.kind = INTAKE_SLOT_LANDED, .least = sizeof(landing_landed), .entry = &landing_landed_entry,
     .fold = intake_book_thunk_landed},
    {.kind = INTAKE_SLOT_MOVED_OUTSIDE, .least = sizeof(landing_moved_outside), .entry = &landing_moved_outside_entry,
     .fold = intake_book_thunk_moved_outside},
    {.kind = INTAKE_SLOT_DOOR, .least = sizeof(landing_door), .entry = &landing_door_entry,
     .fold = intake_book_thunk_door},
    {.kind = INTAKE_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = intake_book_thunk_clock_tick},
    {.kind = INTAKE_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = intake_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = intake_book_thunk_started},
};

static const ev_selector intake_selectors[] = {
    {.name = "landing.intake", .offset = offsetof(intake_state, book), .bytes = sizeof(intake_book),
     .folds = intake_book_folds, .fold_count = sizeof intake_book_folds / sizeof intake_book_folds[0]},
};

static const ev_read intake_reads[] = {
    {.selector = "landing.intake", .bytes = sizeof(intake_book)},
};

const ev_module intake_module = {
    .name = "landing.intake",
    .handlers = intake_handlers,
    .handler_count = sizeof intake_handlers / sizeof intake_handlers[0],
    .reads = intake_reads,
    .read_count = sizeof intake_reads / sizeof intake_reads[0],
    .selectors = intake_selectors,
    .selector_count = sizeof intake_selectors / sizeof intake_selectors[0],
    .slots = intake_slots,
    .slot_count = sizeof intake_slots / sizeof intake_slots[0],
    .state_bytes = sizeof(intake_state),
    .scratch_bytes = sizeof(intake_scratch),
};

const intake_book *intake_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(intake_book));
}

bool intake_emit_answered(ev_out *out, const landing_answered *event) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool intake_emit_joined(ev_out *out, const landing_joined *event) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_JOINED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool intake_emit_held(ev_out *out, const landing_held *event) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_HELD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *intake_emit_offered(ev_out *out, const landing_offered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_OFFERED, INTAKE_OFFERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *intake_emit_left(ev_out *out, const landing_left *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_LEFT, INTAKE_LEFT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *intake_emit_fit_wanted(ev_out *out, const landing_fit_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, INTAKE_SLOT_FIT_WANTED, INTAKE_FIT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
