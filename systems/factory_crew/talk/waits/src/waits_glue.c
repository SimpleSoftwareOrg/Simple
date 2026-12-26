#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/talk/waits/src/waits_glue.h"

static void waits_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_wait_asked event;
    memcpy(&event, payload, sizeof event);
    waits_on_asked(view, head, &event, out);
}

static void waits_thunk_said(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_talk_said event;
    memcpy(&event, payload, sizeof event);
    waits_on_said(view, head, &event, out);
}

static void waits_thunk_given(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_talk_given event;
    memcpy(&event, payload, sizeof event);
    waits_on_given(view, head, &event, out);
}

static void waits_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_talk_answered event;
    memcpy(&event, payload, sizeof event);
    waits_on_answered(view, head, &event, out);
}

static void waits_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    waits_on_tick(view, head, &event, out);
}

static void waits_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    waits_on_started(view, head, &event, out);
}

static void waits_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    crew_wait_asked event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_asked(state, head, &event);
}

static void waits_book_thunk_over(void *state, const ev_head *head, const unsigned char *payload) {
    crew_wait_over event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_over(state, head, &event);
}

static void waits_book_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    crew_talk_said event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_said(state, head, &event);
}

static void waits_book_thunk_given(void *state, const ev_head *head, const unsigned char *payload) {
    crew_talk_given event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_given(state, head, &event);
}

static void waits_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    crew_talk_answered event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_answered(state, head, &event);
}

static void waits_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_tick(state, head, &event);
}

static void waits_book_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_wake(state, head, &event);
}

static void waits_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    waits_book_on_started(state, head, &event);
}

static const ev_emit waits_asked_emits[] = {
    {.kind = CREW_KIND_WAIT_OVER, .most = 1, .entry = &crew_wait_over_entry},
    {.kind = CREW_KIND_TALK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit waits_event_emits[] = {
    {.kind = CREW_KIND_WAIT_OVER, .most = WAITS_EMIT_MOST, .entry = &crew_wait_over_entry},
    {.kind = CREW_KIND_TALK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit waits_started_emits[] = {
    {.kind = CREW_KIND_TALK_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler waits_handlers[] = {
    {.kind = CREW_KIND_WAIT_ASKED, .least = sizeof(crew_wait_asked), .entry = &crew_wait_asked_entry,
     .handle = waits_thunk_asked, .emits = waits_asked_emits,
     .emit_count = sizeof waits_asked_emits / sizeof waits_asked_emits[0]},
    {.kind = CREW_KIND_TALK_SAID, .least = sizeof(crew_talk_said), .entry = &crew_talk_said_entry,
     .handle = waits_thunk_said, .emits = waits_event_emits,
     .emit_count = sizeof waits_event_emits / sizeof waits_event_emits[0]},
    {.kind = CREW_KIND_TALK_GIVEN, .least = sizeof(crew_talk_given), .entry = &crew_talk_given_entry,
     .handle = waits_thunk_given, .emits = waits_event_emits,
     .emit_count = sizeof waits_event_emits / sizeof waits_event_emits[0]},
    {.kind = CREW_KIND_TALK_ANSWERED, .least = sizeof(crew_talk_answered), .entry = &crew_talk_answered_entry,
     .handle = waits_thunk_answered, .emits = waits_event_emits,
     .emit_count = sizeof waits_event_emits / sizeof waits_event_emits[0]},
    {.kind = CREW_KIND_TALK_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = waits_thunk_tick, .emits = waits_event_emits,
     .emit_count = sizeof waits_event_emits / sizeof waits_event_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = waits_thunk_started, .emits = waits_started_emits,
     .emit_count = sizeof waits_started_emits / sizeof waits_started_emits[0]},
};

static const ev_fold waits_book_folds[] = {
    {.kind = CREW_KIND_WAIT_ASKED, .least = sizeof(crew_wait_asked), .entry = &crew_wait_asked_entry,
     .fold = waits_book_thunk_asked},
    {.kind = CREW_KIND_WAIT_OVER, .least = sizeof(crew_wait_over), .entry = &crew_wait_over_entry,
     .fold = waits_book_thunk_over},
    {.kind = CREW_KIND_TALK_SAID, .least = sizeof(crew_talk_said), .entry = &crew_talk_said_entry,
     .fold = waits_book_thunk_said},
    {.kind = CREW_KIND_TALK_GIVEN, .least = sizeof(crew_talk_given), .entry = &crew_talk_given_entry,
     .fold = waits_book_thunk_given},
    {.kind = CREW_KIND_TALK_ANSWERED, .least = sizeof(crew_talk_answered), .entry = &crew_talk_answered_entry,
     .fold = waits_book_thunk_answered},
    {.kind = CREW_KIND_TALK_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = waits_book_thunk_tick},
    {.kind = CREW_KIND_TALK_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = waits_book_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = waits_book_thunk_started},
};

static const ev_selector waits_selectors[] = {
    {.name = "talk.waits", .offset = offsetof(waits_state, book), .bytes = sizeof(waits_book),
     .folds = waits_book_folds, .fold_count = sizeof waits_book_folds / sizeof waits_book_folds[0]},
};

static const ev_read waits_reads[] = {
    {.selector = "talk.waits", .bytes = sizeof(waits_book)},
};

const ev_module waits_module = {
    .name = "talk.waits",
    .handlers = waits_handlers,
    .handler_count = sizeof waits_handlers / sizeof waits_handlers[0],
    .reads = waits_reads,
    .read_count = sizeof waits_reads / sizeof waits_reads[0],
    .selectors = waits_selectors,
    .selector_count = sizeof waits_selectors / sizeof waits_selectors[0],
    .state_bytes = sizeof(waits_state),
    .scratch_bytes = WAITS_BOOK_BYTES,
};

const waits_book *waits_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(waits_book));
}

bool waits_emit_over(ev_out *out, const crew_wait_over *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_WAIT_OVER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
