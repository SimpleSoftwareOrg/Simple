#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/hands/src/hands_part.h"

enum {
    HANDS_SLOT_OFFERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    HANDS_SLOT_AGREED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    HANDS_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    HANDS_SLOT_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    HANDS_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    HANDS_SLOT_FIT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    HANDS_SLOT_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    HANDS_SLOT_RUN_OVER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    HANDS_SLOT_FITTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    HANDS_SLOT_SAID = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    HANDS_SLOT_BLOB_PART = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    HANDS_SLOT_BLOB_CLOSE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    HANDS_SLOT_BLOB_STORED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    HANDS_SLOT_START_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    HANDS_SLOT_OUTPUT_STORED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    HANDS_SLOT_EXITED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    HANDS_SLOT_KILLED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    HANDS_SLOT_TIMED_OUT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17,
    HANDS_SLOT_UNKNOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 18,
    HANDS_SLOT_START_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 19,
    HANDS_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 20,
    HANDS_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 21
};

static void hands_thunk_fit_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_fit_wanted event;
    memcpy(&event, payload, sizeof event);
    hands_on_fit_wanted(view, head, &event, out);
}

static void hands_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_opened event;
    memcpy(&event, payload, sizeof event);
    hands_on_opened(view, head, &event, out);
}

static void hands_thunk_blob_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    hands_on_blob_stored(view, head, &event, out);
}

static void hands_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    hands_on_exited(view, head, &event, out);
}

static void hands_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    hands_on_killed(view, head, &event, out);
}

static void hands_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    hands_on_timed_out(view, head, &event, out);
}

static void hands_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    hands_on_unknown(view, head, &event, out);
}

static void hands_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    hands_on_start_refused(view, head, &event, out);
}

static void hands_thunk_run_over(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    landing_run_over event;
    memcpy(&event, payload, sizeof event);
    hands_on_run_over(view, head, &event, out);
}

static void hands_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    hands_on_clock_tick(view, head, &event, out);
}

static void hands_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    hands_on_started(view, head, &event, out);
}

static void hands_book_thunk_offered(void *state, const ev_head *head, const unsigned char *payload) {
    landing_offered event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_offered(state, head, &event);
}

static void hands_book_thunk_agreed(void *state, const ev_head *head, const unsigned char *payload) {
    landing_agreed event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_agreed(state, head, &event);
}

static void hands_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    landing_answered event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_answered(state, head, &event);
}

static void hands_book_thunk_left(void *state, const ev_head *head, const unsigned char *payload) {
    landing_left event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_left(state, head, &event);
}

static void hands_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    landing_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    hands_book_on_asked(state, head, &event, tail);
}

static void hands_book_thunk_fit_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fit_wanted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    hands_book_on_fit_wanted(state, head, &event, tail);
}

static void hands_book_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    landing_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    hands_book_on_opened(state, head, &event, tail);
}

static void hands_book_thunk_run_over(void *state, const ev_head *head, const unsigned char *payload) {
    landing_run_over event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_run_over(state, head, &event);
}

static void hands_book_thunk_fitted(void *state, const ev_head *head, const unsigned char *payload) {
    landing_fitted event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_fitted(state, head, &event);
}

static void hands_book_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    landing_said event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_said(state, head, &event);
}

static void hands_book_thunk_blob_close(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_close event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_blob_close(state, head, &event);
}

static void hands_book_thunk_blob_stored(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_blob_stored(state, head, &event);
}

static void hands_book_thunk_start_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_wanted event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_start_wanted(state, head, &event);
}

static void hands_book_thunk_output_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_output_stored(state, head, &event);
}

static void hands_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_clock_tick(state, head, &event);
}

static void hands_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_clock_wake(state, head, &event);
}

static void hands_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    hands_book_on_started(state, head, &event);
}

static const ev_entry *const hands_slots[] = {
    &landing_offered_entry, &landing_agreed_entry, &landing_answered_entry, &landing_left_entry, &landing_asked_entry,
    &landing_fit_wanted_entry, &landing_opened_entry, &landing_run_over_entry, &landing_fitted_entry, &landing_said_entry,
    &io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry, &proc_start_wanted_entry, &proc_output_stored_entry,
    &proc_exited_entry, &proc_killed_entry, &proc_timed_out_entry, &proc_unknown_entry, &proc_start_refused_entry,
    &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit hands_fit_wanted_emits[] = {
    {.kind = HANDS_SLOT_BLOB_PART, .most = HANDS_PARTS_MOST, .entry = &io_blob_part_entry},
    {.kind = HANDS_SLOT_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hands_opened_emits[] = {
    {.kind = HANDS_SLOT_BLOB_PART, .most = HANDS_PARTS_MOST, .entry = &io_blob_part_entry},
    {.kind = HANDS_SLOT_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = HANDS_SLOT_SAID, .most = 1, .entry = &landing_said_entry},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hands_blob_stored_emits[] = {
    {.kind = HANDS_SLOT_START_WANTED, .most = 1, .entry = &proc_start_wanted_entry},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hands_exited_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = 1, .entry = &landing_run_over_entry},
};

static const ev_emit hands_killed_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = 1, .entry = &landing_run_over_entry},
};

static const ev_emit hands_timed_out_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = 1, .entry = &landing_run_over_entry},
};

static const ev_emit hands_unknown_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = 1, .entry = &landing_run_over_entry},
};

static const ev_emit hands_start_refused_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = 1, .entry = &landing_run_over_entry},
};

static const ev_emit hands_run_over_emits[] = {
    {.kind = HANDS_SLOT_FITTED, .most = HANDS_STACK, .entry = &landing_fitted_entry},
    {.kind = HANDS_SLOT_SAID, .most = 1, .entry = &landing_said_entry},
    {.kind = HANDS_SLOT_START_WANTED, .most = 1, .entry = &proc_start_wanted_entry},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hands_clock_tick_emits[] = {
    {.kind = HANDS_SLOT_RUN_OVER, .most = HANDS_ENDS_MOST, .entry = &landing_run_over_entry},
    {.kind = HANDS_SLOT_FITTED, .most = HANDS_ENDS_MOST, .entry = &landing_fitted_entry},
    {.kind = HANDS_SLOT_SAID, .most = HANDS_ENDS_MOST, .entry = &landing_said_entry},
    {.kind = HANDS_SLOT_START_WANTED, .most = HANDS_STARTS_MOST, .entry = &proc_start_wanted_entry},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hands_started_emits[] = {
    {.kind = HANDS_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler hands_handlers[] = {
    {.kind = HANDS_SLOT_FIT_WANTED, .least = sizeof(landing_fit_wanted), .entry = &landing_fit_wanted_entry, .handle = hands_thunk_fit_wanted,
     .emits = hands_fit_wanted_emits, .emit_count = sizeof hands_fit_wanted_emits / sizeof hands_fit_wanted_emits[0]},
    {.kind = HANDS_SLOT_OPENED, .least = sizeof(landing_opened), .entry = &landing_opened_entry, .handle = hands_thunk_opened,
     .emits = hands_opened_emits, .emit_count = sizeof hands_opened_emits / sizeof hands_opened_emits[0]},
    {.kind = HANDS_SLOT_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .handle = hands_thunk_blob_stored,
     .emits = hands_blob_stored_emits, .emit_count = sizeof hands_blob_stored_emits / sizeof hands_blob_stored_emits[0]},
    {.kind = HANDS_SLOT_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry, .handle = hands_thunk_exited,
     .emits = hands_exited_emits, .emit_count = sizeof hands_exited_emits / sizeof hands_exited_emits[0]},
    {.kind = HANDS_SLOT_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry, .handle = hands_thunk_killed,
     .emits = hands_killed_emits, .emit_count = sizeof hands_killed_emits / sizeof hands_killed_emits[0]},
    {.kind = HANDS_SLOT_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry, .handle = hands_thunk_timed_out,
     .emits = hands_timed_out_emits, .emit_count = sizeof hands_timed_out_emits / sizeof hands_timed_out_emits[0]},
    {.kind = HANDS_SLOT_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry, .handle = hands_thunk_unknown,
     .emits = hands_unknown_emits, .emit_count = sizeof hands_unknown_emits / sizeof hands_unknown_emits[0]},
    {.kind = HANDS_SLOT_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry, .handle = hands_thunk_start_refused,
     .emits = hands_start_refused_emits, .emit_count = sizeof hands_start_refused_emits / sizeof hands_start_refused_emits[0]},
    {.kind = HANDS_SLOT_RUN_OVER, .least = sizeof(landing_run_over), .entry = &landing_run_over_entry, .handle = hands_thunk_run_over,
     .emits = hands_run_over_emits, .emit_count = sizeof hands_run_over_emits / sizeof hands_run_over_emits[0]},
    {.kind = HANDS_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = hands_thunk_clock_tick,
     .emits = hands_clock_tick_emits, .emit_count = sizeof hands_clock_tick_emits / sizeof hands_clock_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = hands_thunk_started,
     .emits = hands_started_emits, .emit_count = sizeof hands_started_emits / sizeof hands_started_emits[0]},
};

static const ev_fold hands_book_folds[] = {
    {.kind = HANDS_SLOT_OFFERED, .least = sizeof(landing_offered), .entry = &landing_offered_entry, .fold = hands_book_thunk_offered},
    {.kind = HANDS_SLOT_AGREED, .least = sizeof(landing_agreed), .entry = &landing_agreed_entry, .fold = hands_book_thunk_agreed},
    {.kind = HANDS_SLOT_ANSWERED, .least = sizeof(landing_answered), .entry = &landing_answered_entry, .fold = hands_book_thunk_answered},
    {.kind = HANDS_SLOT_LEFT, .least = sizeof(landing_left), .entry = &landing_left_entry, .fold = hands_book_thunk_left},
    {.kind = HANDS_SLOT_ASKED, .least = sizeof(landing_asked), .entry = &landing_asked_entry, .fold = hands_book_thunk_asked},
    {.kind = HANDS_SLOT_FIT_WANTED, .least = sizeof(landing_fit_wanted), .entry = &landing_fit_wanted_entry, .fold = hands_book_thunk_fit_wanted},
    {.kind = HANDS_SLOT_OPENED, .least = sizeof(landing_opened), .entry = &landing_opened_entry, .fold = hands_book_thunk_opened},
    {.kind = HANDS_SLOT_RUN_OVER, .least = sizeof(landing_run_over), .entry = &landing_run_over_entry, .fold = hands_book_thunk_run_over},
    {.kind = HANDS_SLOT_FITTED, .least = sizeof(landing_fitted), .entry = &landing_fitted_entry, .fold = hands_book_thunk_fitted},
    {.kind = HANDS_SLOT_SAID, .least = sizeof(landing_said), .entry = &landing_said_entry, .fold = hands_book_thunk_said},
    {.kind = HANDS_SLOT_BLOB_CLOSE, .least = sizeof(io_blob_close), .entry = &io_blob_close_entry, .fold = hands_book_thunk_blob_close},
    {.kind = HANDS_SLOT_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = hands_book_thunk_blob_stored},
    {.kind = HANDS_SLOT_START_WANTED, .least = sizeof(proc_start_wanted), .entry = &proc_start_wanted_entry, .fold = hands_book_thunk_start_wanted},
    {.kind = HANDS_SLOT_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = hands_book_thunk_output_stored},
    {.kind = HANDS_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = hands_book_thunk_clock_tick},
    {.kind = HANDS_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = hands_book_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = hands_book_thunk_started},
};

static const ev_selector hands_selectors[] = {
    {.name = "landing.hands", .offset = offsetof(hands_state, book), .bytes = sizeof(hands_book),
     .folds = hands_book_folds, .fold_count = sizeof hands_book_folds / sizeof hands_book_folds[0]},
    {.name = "landing.hands.projects", .offset = offsetof(hands_state, projects), .bytes = sizeof(hands_projects)},
};

static const ev_read hands_reads[] = {
    {.selector = "landing.hands", .bytes = sizeof(hands_book)},
    {.selector = "landing.hands.projects", .bytes = sizeof(hands_projects)},
};

const ev_module hands_module = {
    .name = "landing.hands",
    .handlers = hands_handlers,
    .handler_count = sizeof hands_handlers / sizeof hands_handlers[0],
    .reads = hands_reads,
    .read_count = sizeof hands_reads / sizeof hands_reads[0],
    .selectors = hands_selectors,
    .selector_count = sizeof hands_selectors / sizeof hands_selectors[0],
    .slots = hands_slots,
    .slot_count = sizeof hands_slots / sizeof hands_slots[0],
    .state_bytes = sizeof(hands_state),
    .scratch_bytes = sizeof(hands_scratch),
};

const hands_book *hands_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(hands_book));
}

const hands_projects *hands_read_projects(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(hands_projects));
}

bool hands_emit_run_over(ev_out *out, const landing_run_over *event) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_RUN_OVER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hands_emit_said(ev_out *out, const landing_said *event) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_SAID, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hands_emit_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *hands_emit_fitted(ev_out *out, const landing_fitted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_FITTED, HANDS_FITTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *hands_emit_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_BLOB_PART, HANDS_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *hands_emit_start_wanted(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, HANDS_SLOT_START_WANTED, HANDS_START_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
