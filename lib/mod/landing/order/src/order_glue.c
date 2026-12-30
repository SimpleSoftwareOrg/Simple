#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

enum {
    ORDER_SLOT_OFFERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ORDER_SLOT_WISHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    ORDER_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    ORDER_SLOT_JOINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    ORDER_SLOT_HELD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    ORDER_SLOT_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    ORDER_SLOT_FIT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    ORDER_SLOT_FITTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    ORDER_SLOT_CHECK_NAMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    ORDER_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    ORDER_SLOT_ANSWER_CAME = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    ORDER_SLOT_LISTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    ORDER_SLOT_TOLD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    ORDER_SLOT_DROPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    ORDER_SLOT_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    ORDER_SLOT_SAID = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    ORDER_SLOT_LANDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    ORDER_SLOT_MOVED_OUTSIDE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17,
    ORDER_SLOT_DOOR = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 18,
    ORDER_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 19,
    ORDER_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 20
};

static void order_thunk_offered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_offered event;
    memcpy(&event, payload, sizeof event);
    order_on_offered(view, head, &event, out);
}

static void order_thunk_wished(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_wished event;
    memcpy(&event, payload, sizeof event);
    order_on_wished(view, head, &event, out);
}

static void order_thunk_joined(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_joined event;
    memcpy(&event, payload, sizeof event);
    order_on_joined(view, head, &event, out);
}

static void order_thunk_held(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_held event;
    memcpy(&event, payload, sizeof event);
    order_on_held(view, head, &event, out);
}

static void order_thunk_left(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_left event;
    memcpy(&event, payload, sizeof event);
    order_on_left(view, head, &event, out);
}

static void order_thunk_fit_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_fit_wanted event;
    memcpy(&event, payload, sizeof event);
    order_on_fit_wanted(view, head, &event, out);
}

static void order_thunk_fitted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_fitted event;
    memcpy(&event, payload, sizeof event);
    order_on_fitted(view, head, &event, out);
}

static void order_thunk_answer_came(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_answer_came event;
    memcpy(&event, payload, sizeof event);
    order_on_answer_came(view, head, &event, out);
}

static void order_thunk_said(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_said event;
    memcpy(&event, payload, sizeof event);
    order_on_said(view, head, &event, out);
}

static void order_thunk_landed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_landed event;
    memcpy(&event, payload, sizeof event);
    order_on_landed(view, head, &event, out);
}

static void order_thunk_moved_outside(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_moved_outside event;
    memcpy(&event, payload, sizeof event);
    order_on_moved_outside(view, head, &event, out);
}

static void order_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    order_on_clock_tick(view, head, &event, out);
}

static void order_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    order_on_started(view, head, &event, out);
}

static void order_book_thunk_offered(void *state, const ev_head *head, const unsigned char *payload) {
    landing_offered event;
    memcpy(&event, payload, sizeof event);
    order_book_on_offered(state, head, &event);
}

static void order_book_thunk_joined(void *state, const ev_head *head, const unsigned char *payload) {
    landing_joined event;
    memcpy(&event, payload, sizeof event);
    order_book_on_joined(state, head, &event);
}

static void order_book_thunk_held(void *state, const ev_head *head, const unsigned char *payload) {
    landing_held event;
    memcpy(&event, payload, sizeof event);
    order_book_on_held(state, head, &event);
}

static void order_book_thunk_left(void *state, const ev_head *head, const unsigned char *payload) {
    landing_left event;
    memcpy(&event, payload, sizeof event);
    order_book_on_left(state, head, &event);
}

static void order_book_thunk_fit_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fit_wanted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    order_book_on_fit_wanted(state, head, &event, tail);
}

static void order_book_thunk_fitted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fitted event;
    memcpy(&event, payload, sizeof event);
    order_book_on_fitted(state, head, &event);
}

static void order_book_thunk_check_named(void *state, const ev_head *head, const unsigned char *payload) {
    landing_check_named event;
    memcpy(&event, payload, sizeof event);
    order_book_on_check_named(state, head, &event);
}

static void order_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    landing_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    order_book_on_asked(state, head, &event, tail);
}

static void order_book_thunk_listed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_listed event;
    memcpy(&event, payload, sizeof event);
    order_book_on_listed(state, head, &event);
}

static void order_book_thunk_told(void *state, const ev_head *head, const unsigned char *payload) {
    landing_told event;
    memcpy(&event, payload, sizeof event);
    order_book_on_told(state, head, &event);
}

static void order_book_thunk_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    landing_dropped event;
    memcpy(&event, payload, sizeof event);
    order_book_on_dropped(state, head, &event);
}

static void order_book_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    landing_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    order_book_on_opened(state, head, &event, tail);
}

static void order_book_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    landing_said event;
    memcpy(&event, payload, sizeof event);
    order_book_on_said(state, head, &event);
}

static void order_book_thunk_landed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_landed event;
    memcpy(&event, payload, sizeof event);
    order_book_on_landed(state, head, &event);
}

static void order_book_thunk_moved_outside(void *state, const ev_head *head, const unsigned char *payload) {
    landing_moved_outside event;
    memcpy(&event, payload, sizeof event);
    order_book_on_moved_outside(state, head, &event);
}

static void order_book_thunk_door(void *state, const ev_head *head, const unsigned char *payload) {
    landing_door event;
    memcpy(&event, payload, sizeof event);
    order_book_on_door(state, head, &event);
}

static void order_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    order_book_on_clock_tick(state, head, &event);
}

static void order_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    order_book_on_clock_wake(state, head, &event);
}

static void order_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    order_book_on_started(state, head, &event);
}

static const ev_entry *const order_slots[] = {
    &landing_offered_entry, &landing_wished_entry, &landing_answered_entry, &landing_joined_entry, &landing_held_entry,
    &landing_left_entry, &landing_fit_wanted_entry, &landing_fitted_entry, &landing_check_named_entry,
    &landing_asked_entry, &landing_answer_came_entry, &landing_listed_entry, &landing_told_entry,
    &landing_dropped_entry, &landing_opened_entry, &landing_said_entry, &landing_landed_entry,
    &landing_moved_outside_entry, &landing_door_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit order_wished_emits[] = {
    {.kind = ORDER_SLOT_ANSWERED, .most = 1, .entry = &landing_answered_entry},
    {.kind = ORDER_SLOT_DOOR, .most = ORDER_PROJECTS, .entry = &landing_door_entry},
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_offered_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_joined_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_held_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_left_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_fit_wanted_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_fitted_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_answer_came_emits[] = {
    {.kind = ORDER_SLOT_CHECK_NAMED, .most = ORDER_REDS_MOST, .entry = &landing_check_named_entry},
    {.kind = ORDER_SLOT_TOLD, .most = 1, .entry = &landing_told_entry},
    {.kind = ORDER_SLOT_LISTED, .most = 1, .entry = &landing_listed_entry},
    {.kind = ORDER_SLOT_ASKED, .most = 1, .entry = &landing_asked_entry},
    {.kind = ORDER_SLOT_LEFT, .most = 1, .entry = &landing_left_entry},
    {.kind = ORDER_SLOT_DOOR, .most = 1, .entry = &landing_door_entry},
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_said_emits[] = {
    {.kind = ORDER_SLOT_LANDED, .most = 1, .entry = &landing_landed_entry},
    {.kind = ORDER_SLOT_DOOR, .most = 1, .entry = &landing_door_entry},
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_landed_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_moved_outside_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_clock_tick_emits[] = {
    {.kind = ORDER_SLOT_ASKED, .most = ORDER_STEP_MANY, .entry = &landing_asked_entry},
    {.kind = ORDER_SLOT_TOLD, .most = ORDER_STEP_MANY, .entry = &landing_told_entry},
    {.kind = ORDER_SLOT_DROPPED, .most = ORDER_STEP_MANY, .entry = &landing_dropped_entry},
    {.kind = ORDER_SLOT_FIT_WANTED, .most = ORDER_STEP_MANY, .entry = &landing_fit_wanted_entry},
    {.kind = ORDER_SLOT_OPENED, .most = ORDER_STEP_MANY, .entry = &landing_opened_entry},
    {.kind = ORDER_SLOT_LEFT, .most = ORDER_STEP_MANY, .entry = &landing_left_entry},
    {.kind = ORDER_SLOT_DOOR, .most = ORDER_STEP_MANY, .entry = &landing_door_entry},
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit order_started_emits[] = {
    {.kind = ORDER_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler order_handlers[] = {
    {.kind = ORDER_SLOT_OFFERED, .least = sizeof(landing_offered), .entry = &landing_offered_entry, .handle = order_thunk_offered,
     .emits = order_offered_emits, .emit_count = sizeof order_offered_emits / sizeof order_offered_emits[0]},
    {.kind = ORDER_SLOT_WISHED, .least = sizeof(landing_wished), .entry = &landing_wished_entry, .handle = order_thunk_wished,
     .emits = order_wished_emits, .emit_count = sizeof order_wished_emits / sizeof order_wished_emits[0]},
    {.kind = ORDER_SLOT_JOINED, .least = sizeof(landing_joined), .entry = &landing_joined_entry, .handle = order_thunk_joined,
     .emits = order_joined_emits, .emit_count = sizeof order_joined_emits / sizeof order_joined_emits[0]},
    {.kind = ORDER_SLOT_HELD, .least = sizeof(landing_held), .entry = &landing_held_entry, .handle = order_thunk_held,
     .emits = order_held_emits, .emit_count = sizeof order_held_emits / sizeof order_held_emits[0]},
    {.kind = ORDER_SLOT_LEFT, .least = sizeof(landing_left), .entry = &landing_left_entry, .handle = order_thunk_left,
     .emits = order_left_emits, .emit_count = sizeof order_left_emits / sizeof order_left_emits[0]},
    {.kind = ORDER_SLOT_FIT_WANTED, .least = sizeof(landing_fit_wanted), .entry = &landing_fit_wanted_entry,
     .handle = order_thunk_fit_wanted,
     .emits = order_fit_wanted_emits, .emit_count = sizeof order_fit_wanted_emits / sizeof order_fit_wanted_emits[0]},
    {.kind = ORDER_SLOT_FITTED, .least = sizeof(landing_fitted), .entry = &landing_fitted_entry, .handle = order_thunk_fitted,
     .emits = order_fitted_emits, .emit_count = sizeof order_fitted_emits / sizeof order_fitted_emits[0]},
    {.kind = ORDER_SLOT_ANSWER_CAME, .least = sizeof(landing_answer_came), .entry = &landing_answer_came_entry, .handle = order_thunk_answer_came,
     .emits = order_answer_came_emits, .emit_count = sizeof order_answer_came_emits / sizeof order_answer_came_emits[0]},
    {.kind = ORDER_SLOT_SAID, .least = sizeof(landing_said), .entry = &landing_said_entry, .handle = order_thunk_said,
     .emits = order_said_emits, .emit_count = sizeof order_said_emits / sizeof order_said_emits[0]},
    {.kind = ORDER_SLOT_LANDED, .least = sizeof(landing_landed), .entry = &landing_landed_entry, .handle = order_thunk_landed,
     .emits = order_landed_emits, .emit_count = sizeof order_landed_emits / sizeof order_landed_emits[0]},
    {.kind = ORDER_SLOT_MOVED_OUTSIDE, .least = sizeof(landing_moved_outside), .entry = &landing_moved_outside_entry,
     .handle = order_thunk_moved_outside,
     .emits = order_moved_outside_emits, .emit_count = sizeof order_moved_outside_emits / sizeof order_moved_outside_emits[0]},
    {.kind = ORDER_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = order_thunk_clock_tick,
     .emits = order_clock_tick_emits, .emit_count = sizeof order_clock_tick_emits / sizeof order_clock_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = order_thunk_started,
     .emits = order_started_emits, .emit_count = sizeof order_started_emits / sizeof order_started_emits[0]},
};

static const ev_fold order_book_folds[] = {
    {.kind = ORDER_SLOT_OFFERED, .least = sizeof(landing_offered), .entry = &landing_offered_entry,
     .fold = order_book_thunk_offered},
    {.kind = ORDER_SLOT_JOINED, .least = sizeof(landing_joined), .entry = &landing_joined_entry,
     .fold = order_book_thunk_joined},
    {.kind = ORDER_SLOT_HELD, .least = sizeof(landing_held), .entry = &landing_held_entry,
     .fold = order_book_thunk_held},
    {.kind = ORDER_SLOT_LEFT, .least = sizeof(landing_left), .entry = &landing_left_entry,
     .fold = order_book_thunk_left},
    {.kind = ORDER_SLOT_FIT_WANTED, .least = sizeof(landing_fit_wanted), .entry = &landing_fit_wanted_entry,
     .fold = order_book_thunk_fit_wanted},
    {.kind = ORDER_SLOT_FITTED, .least = sizeof(landing_fitted), .entry = &landing_fitted_entry,
     .fold = order_book_thunk_fitted},
    {.kind = ORDER_SLOT_CHECK_NAMED, .least = sizeof(landing_check_named), .entry = &landing_check_named_entry,
     .fold = order_book_thunk_check_named},
    {.kind = ORDER_SLOT_ASKED, .least = sizeof(landing_asked), .entry = &landing_asked_entry,
     .fold = order_book_thunk_asked},
    {.kind = ORDER_SLOT_LISTED, .least = sizeof(landing_listed), .entry = &landing_listed_entry,
     .fold = order_book_thunk_listed},
    {.kind = ORDER_SLOT_TOLD, .least = sizeof(landing_told), .entry = &landing_told_entry,
     .fold = order_book_thunk_told},
    {.kind = ORDER_SLOT_DROPPED, .least = sizeof(landing_dropped), .entry = &landing_dropped_entry,
     .fold = order_book_thunk_dropped},
    {.kind = ORDER_SLOT_OPENED, .least = sizeof(landing_opened), .entry = &landing_opened_entry,
     .fold = order_book_thunk_opened},
    {.kind = ORDER_SLOT_SAID, .least = sizeof(landing_said), .entry = &landing_said_entry,
     .fold = order_book_thunk_said},
    {.kind = ORDER_SLOT_LANDED, .least = sizeof(landing_landed), .entry = &landing_landed_entry,
     .fold = order_book_thunk_landed},
    {.kind = ORDER_SLOT_MOVED_OUTSIDE, .least = sizeof(landing_moved_outside), .entry = &landing_moved_outside_entry,
     .fold = order_book_thunk_moved_outside},
    {.kind = ORDER_SLOT_DOOR, .least = sizeof(landing_door), .entry = &landing_door_entry,
     .fold = order_book_thunk_door},
    {.kind = ORDER_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = order_book_thunk_clock_tick},
    {.kind = ORDER_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = order_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = order_book_thunk_started},
};

static const ev_selector order_selectors[] = {
    {.name = "landing.order", .offset = offsetof(order_state, book), .bytes = sizeof(order_book),
     .folds = order_book_folds, .fold_count = sizeof order_book_folds / sizeof order_book_folds[0]},
    {.name = "landing.order.projects", .offset = offsetof(order_state, projects), .bytes = sizeof(order_projects)},
};

static const ev_read order_reads[] = {
    {.selector = "landing.order", .bytes = sizeof(order_book)},
    {.selector = "landing.order.projects", .bytes = sizeof(order_projects)},
    {.selector = "landing.intake", .bytes = sizeof(intake_book)},
    {.selector = "landing.hands.projects", .bytes = sizeof(hands_projects)},
};

const ev_module order_module = {
    .name = "landing.order",
    .handlers = order_handlers,
    .handler_count = sizeof order_handlers / sizeof order_handlers[0],
    .reads = order_reads,
    .read_count = sizeof order_reads / sizeof order_reads[0],
    .selectors = order_selectors,
    .selector_count = sizeof order_selectors / sizeof order_selectors[0],
    .slots = order_slots,
    .slot_count = sizeof order_slots / sizeof order_slots[0],
    .state_bytes = sizeof(order_state),
    .scratch_bytes = sizeof(order_scratch),
};

const order_book *order_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(order_book));
}

const order_projects *order_read_projects(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(order_projects));
}

const intake_book *order_read_intake(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(intake_book));
}

const hands_projects *order_read_homes(const ev_view *view) {
    enum { row = 3 };
    return ev_view_state(view, row, sizeof(hands_projects));
}

void order_emit_answered(ev_out *out, const landing_answered *event) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_ANSWERED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void order_emit_listed(ev_out *out, const landing_listed *event) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_LISTED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool order_emit_dropped(ev_out *out, const landing_dropped *event) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void order_emit_landed(ev_out *out, const landing_landed *event) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_LANDED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void order_emit_door(ev_out *out, const landing_door *event) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_DOOR, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *order_emit_left(ev_out *out, const landing_left *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_LEFT, ORDER_LEFT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *order_emit_fit_wanted(ev_out *out, const landing_fit_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_FIT_WANTED, ORDER_FIT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *order_emit_check_named(ev_out *out, const landing_check_named *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_CHECK_NAMED, ORDER_CHECK_NAMED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *order_emit_asked(ev_out *out, const landing_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_ASKED, ORDER_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *order_emit_told(ev_out *out, const landing_told *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_TOLD, ORDER_TOLD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *order_emit_opened(ev_out *out, const landing_opened *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ORDER_SLOT_OPENED, ORDER_OPENED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
