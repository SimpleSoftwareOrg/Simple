#include <stddef.h>
#include <string.h>

#include "lib/mod/relbook/src/relbook_glue.h"

static void relbook_thunk_ordered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_ordered event;
    memcpy(&event, payload, sizeof event);
    relbook_on_ordered(view, head, &event, out);
}

static void relbook_thunk_person_found(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_person_found event;
    memcpy(&event, payload, sizeof event);
    relbook_on_person_found(view, head, &event, out);
}

static void relbook_thunk_copy_ready(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_copy_ready event;
    memcpy(&event, payload, sizeof event);
    relbook_on_copy_ready(view, head, &event, out);
}

static void relbook_thunk_agreed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_agreed event;
    memcpy(&event, payload, sizeof event);
    relbook_on_agreed(view, head, &event, out);
}

static void relbook_thunk_stop_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_stop_asked event;
    memcpy(&event, payload, sizeof event);
    relbook_on_stop_asked(view, head, &event, out);
}

static void relbook_thunk_stopped(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_stopped event;
    memcpy(&event, payload, sizeof event);
    relbook_on_stopped(view, head, &event, out);
}

static void relbook_thunk_frozen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_frozen event;
    memcpy(&event, payload, sizeof event);
    relbook_on_frozen(view, head, &event, out);
}

static void relbook_thunk_figures(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_figures event;
    memcpy(&event, payload, sizeof event);
    relbook_on_figures(view, head, &event, out);
}

static void relbook_thunk_found_live(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    release_found_live event;
    memcpy(&event, payload, sizeof event);
    relbook_on_found_live(view, head, &event, out);
}

static void relbook_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    relbook_on_tick(view, head, &event, out);
}

static void relbook_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    relbook_on_started(view, head, &event, out);
}

static void relbook_book_thunk_ordered(void *state, const ev_head *head, const unsigned char *payload) {
    release_ordered event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    relbook_book_on_ordered(state, head, &event, tail);
}

static void relbook_book_thunk_person_found(void *state, const ev_head *head, const unsigned char *payload) {
    release_person_found event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_person_found(state, head, &event);
}

static void relbook_book_thunk_copy_ready(void *state, const ev_head *head, const unsigned char *payload) {
    release_copy_ready event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_copy_ready(state, head, &event);
}

static void relbook_book_thunk_moved(void *state, const ev_head *head, const unsigned char *payload) {
    release_moved event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_moved(state, head, &event);
}

static void relbook_book_thunk_yes_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    release_yes_wanted event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_yes_wanted(state, head, &event);
}

static void relbook_book_thunk_agreed(void *state, const ev_head *head, const unsigned char *payload) {
    release_agreed event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_agreed(state, head, &event);
}

static void relbook_book_thunk_stop_asked(void *state, const ev_head *head, const unsigned char *payload) {
    release_stop_asked event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_stop_asked(state, head, &event);
}

static void relbook_book_thunk_differed(void *state, const ev_head *head, const unsigned char *payload) {
    release_differed event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_differed(state, head, &event);
}

static void relbook_book_thunk_stopped(void *state, const ev_head *head, const unsigned char *payload) {
    release_stopped event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_stopped(state, head, &event);
}

static void relbook_book_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    release_ended event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_ended(state, head, &event);
}

static void relbook_book_thunk_frozen(void *state, const ev_head *head, const unsigned char *payload) {
    release_frozen event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_frozen(state, head, &event);
}

static void relbook_book_thunk_figures_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    release_figures_wanted event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_figures_wanted(state, head, &event);
}

static void relbook_book_thunk_figures(void *state, const ev_head *head, const unsigned char *payload) {
    release_figures event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_figures(state, head, &event);
}

static void relbook_book_thunk_found_live(void *state, const ev_head *head, const unsigned char *payload) {
    release_found_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    relbook_book_on_found_live(state, head, &event, tail);
}

static void relbook_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_tick(state, head, &event);
}

static void relbook_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    relbook_book_on_started(state, head, &event);
}

static void relbook_clock_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    relbook_clock_on_tick(state, head, &event);
}

static void relbook_clock_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    relbook_clock_on_started(state, head, &event);
}

static void relbook_clock_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    relbook_clock_on_wake(state, head, &event);
}

static const ev_entry *const relbook_slots[] = {
    &release_ordered_entry, &release_person_found_entry, &release_copy_ready_entry,
    &release_moved_entry, &release_yes_wanted_entry, &release_agreed_entry,
    &release_stop_asked_entry, &release_differed_entry, &release_stopped_entry,
    &release_ended_entry, &release_frozen_entry, &release_figures_wanted_entry,
    &release_figures_entry, &release_found_live_entry, &clock_tick_entry,
    &clock_wake_entry};

static const ev_emit relbook_ordered_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_person_found_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_copy_ready_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_agreed_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_stop_asked_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_stopped_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_frozen_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_figures_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_found_live_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_tick_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit relbook_started_emits[] = {
    {.kind = RELBOOK_SLOT_MOVED, .most = EV_MAX_MOST, .entry = &release_moved_entry},
    {.kind = RELBOOK_SLOT_YES_WANTED, .most = EV_MAX_MOST, .entry = &release_yes_wanted_entry},
    {.kind = RELBOOK_SLOT_ENDED, .most = EV_MAX_MOST, .entry = &release_ended_entry},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .most = EV_MAX_MOST, .entry = &release_figures_wanted_entry},
    {.kind = RELBOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler relbook_handlers[] = {
    {.kind = RELBOOK_SLOT_ORDERED, .least = sizeof(release_ordered), .entry = &release_ordered_entry,
     .handle = relbook_thunk_ordered, .emits = relbook_ordered_emits,
     .emit_count = sizeof relbook_ordered_emits / sizeof relbook_ordered_emits[0]},
    {.kind = RELBOOK_SLOT_PERSON_FOUND, .least = sizeof(release_person_found), .entry = &release_person_found_entry,
     .handle = relbook_thunk_person_found, .emits = relbook_person_found_emits,
     .emit_count = sizeof relbook_person_found_emits / sizeof relbook_person_found_emits[0]},
    {.kind = RELBOOK_SLOT_COPY_READY, .least = sizeof(release_copy_ready), .entry = &release_copy_ready_entry,
     .handle = relbook_thunk_copy_ready, .emits = relbook_copy_ready_emits,
     .emit_count = sizeof relbook_copy_ready_emits / sizeof relbook_copy_ready_emits[0]},
    {.kind = RELBOOK_SLOT_AGREED, .least = sizeof(release_agreed), .entry = &release_agreed_entry,
     .handle = relbook_thunk_agreed, .emits = relbook_agreed_emits,
     .emit_count = sizeof relbook_agreed_emits / sizeof relbook_agreed_emits[0]},
    {.kind = RELBOOK_SLOT_STOP_ASKED, .least = sizeof(release_stop_asked), .entry = &release_stop_asked_entry,
     .handle = relbook_thunk_stop_asked, .emits = relbook_stop_asked_emits,
     .emit_count = sizeof relbook_stop_asked_emits / sizeof relbook_stop_asked_emits[0]},
    {.kind = RELBOOK_SLOT_STOPPED, .least = sizeof(release_stopped), .entry = &release_stopped_entry,
     .handle = relbook_thunk_stopped, .emits = relbook_stopped_emits,
     .emit_count = sizeof relbook_stopped_emits / sizeof relbook_stopped_emits[0]},
    {.kind = RELBOOK_SLOT_FROZEN, .least = sizeof(release_frozen), .entry = &release_frozen_entry,
     .handle = relbook_thunk_frozen, .emits = relbook_frozen_emits,
     .emit_count = sizeof relbook_frozen_emits / sizeof relbook_frozen_emits[0]},
    {.kind = RELBOOK_SLOT_FIGURES, .least = sizeof(release_figures), .entry = &release_figures_entry,
     .handle = relbook_thunk_figures, .emits = relbook_figures_emits,
     .emit_count = sizeof relbook_figures_emits / sizeof relbook_figures_emits[0]},
    {.kind = RELBOOK_SLOT_FOUND_LIVE, .least = sizeof(release_found_live), .entry = &release_found_live_entry,
     .handle = relbook_thunk_found_live, .emits = relbook_found_live_emits,
     .emit_count = sizeof relbook_found_live_emits / sizeof relbook_found_live_emits[0]},
    {.kind = RELBOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = relbook_thunk_tick, .emits = relbook_tick_emits,
     .emit_count = sizeof relbook_tick_emits / sizeof relbook_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = relbook_thunk_started, .emits = relbook_started_emits,
     .emit_count = sizeof relbook_started_emits / sizeof relbook_started_emits[0]},
};

static const ev_fold relbook_book_folds[] = {
    {.kind = RELBOOK_SLOT_ORDERED, .least = sizeof(release_ordered), .entry = &release_ordered_entry,
     .fold = relbook_book_thunk_ordered},
    {.kind = RELBOOK_SLOT_PERSON_FOUND, .least = sizeof(release_person_found), .entry = &release_person_found_entry,
     .fold = relbook_book_thunk_person_found},
    {.kind = RELBOOK_SLOT_COPY_READY, .least = sizeof(release_copy_ready), .entry = &release_copy_ready_entry,
     .fold = relbook_book_thunk_copy_ready},
    {.kind = RELBOOK_SLOT_MOVED, .least = sizeof(release_moved), .entry = &release_moved_entry,
     .fold = relbook_book_thunk_moved},
    {.kind = RELBOOK_SLOT_YES_WANTED, .least = sizeof(release_yes_wanted), .entry = &release_yes_wanted_entry,
     .fold = relbook_book_thunk_yes_wanted},
    {.kind = RELBOOK_SLOT_AGREED, .least = sizeof(release_agreed), .entry = &release_agreed_entry,
     .fold = relbook_book_thunk_agreed},
    {.kind = RELBOOK_SLOT_STOP_ASKED, .least = sizeof(release_stop_asked), .entry = &release_stop_asked_entry,
     .fold = relbook_book_thunk_stop_asked},
    {.kind = RELBOOK_SLOT_DIFFERED, .least = sizeof(release_differed), .entry = &release_differed_entry,
     .fold = relbook_book_thunk_differed},
    {.kind = RELBOOK_SLOT_STOPPED, .least = sizeof(release_stopped), .entry = &release_stopped_entry,
     .fold = relbook_book_thunk_stopped},
    {.kind = RELBOOK_SLOT_ENDED, .least = sizeof(release_ended), .entry = &release_ended_entry,
     .fold = relbook_book_thunk_ended},
    {.kind = RELBOOK_SLOT_FROZEN, .least = sizeof(release_frozen), .entry = &release_frozen_entry,
     .fold = relbook_book_thunk_frozen},
    {.kind = RELBOOK_SLOT_FIGURES_WANTED, .least = sizeof(release_figures_wanted), .entry = &release_figures_wanted_entry,
     .fold = relbook_book_thunk_figures_wanted},
    {.kind = RELBOOK_SLOT_FIGURES, .least = sizeof(release_figures), .entry = &release_figures_entry,
     .fold = relbook_book_thunk_figures},
    {.kind = RELBOOK_SLOT_FOUND_LIVE, .least = sizeof(release_found_live), .entry = &release_found_live_entry,
     .fold = relbook_book_thunk_found_live},
    {.kind = RELBOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = relbook_book_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = relbook_book_thunk_started},
};

static const ev_fold relbook_clock_folds[] = {
    {.kind = RELBOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = relbook_clock_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = relbook_clock_thunk_started},
    {.kind = RELBOOK_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = relbook_clock_thunk_wake},
};

static const ev_selector relbook_selectors[] = {
    {.name = "relbook.table", .offset = offsetof(relbook_state, table), .bytes = sizeof(relbook_table)},
    {.name = "relbook.book", .offset = offsetof(relbook_state, book), .bytes = sizeof(relbook_book),
     .folds = relbook_book_folds, .fold_count = sizeof relbook_book_folds / sizeof relbook_book_folds[0]},
    {.name = "relbook.clock", .offset = offsetof(relbook_state, clock), .bytes = sizeof(relbook_clock),
     .folds = relbook_clock_folds, .fold_count = sizeof relbook_clock_folds / sizeof relbook_clock_folds[0]},
};

static const ev_read relbook_reads[] = {
    {.selector = "relbook.table", .bytes = sizeof(relbook_table)},
    {.selector = "relbook.book", .bytes = sizeof(relbook_book)},
    {.selector = "relbook.clock", .bytes = sizeof(relbook_clock)},
};

const ev_module relbook_module = {
    .name = "relbook.keep",
    .handlers = relbook_handlers,
    .handler_count = sizeof relbook_handlers / sizeof relbook_handlers[0],
    .reads = relbook_reads,
    .read_count = sizeof relbook_reads / sizeof relbook_reads[0],
    .selectors = relbook_selectors,
    .selector_count = sizeof relbook_selectors / sizeof relbook_selectors[0],
    .slots = relbook_slots,
    .slot_count = sizeof relbook_slots / sizeof relbook_slots[0],
    .state_bytes = sizeof(relbook_state),
    .scratch_bytes = sizeof(relbook_desk),
};

const relbook_table *relbook_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(relbook_table));
}

const relbook_book *relbook_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(relbook_book));
}

const relbook_clock *relbook_read_clock(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(relbook_clock));
}

bool relbook_emit_moved(ev_out *out, const release_moved *event) {
    unsigned char *payload = ev_reserve(out, RELBOOK_SLOT_MOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool relbook_emit_yes_wanted(ev_out *out, const release_yes_wanted *event) {
    unsigned char *payload = ev_reserve(out, RELBOOK_SLOT_YES_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool relbook_emit_ended(ev_out *out, const release_ended *event) {
    unsigned char *payload = ev_reserve(out, RELBOOK_SLOT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool relbook_emit_figures_wanted(ev_out *out, const release_figures_wanted *event) {
    unsigned char *payload = ev_reserve(out, RELBOOK_SLOT_FIGURES_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
