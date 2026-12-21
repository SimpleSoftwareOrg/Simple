#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

static void hooks_send_thunk_send_wanted(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    sources_send_wanted event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_send_wanted(view, head, &event, out);
}

static void hooks_send_thunk_send_wanted_page(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    sources_send_wanted_page event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_send_wanted_page(view, head, &event, out);
}

static void hooks_send_thunk_send_cancel(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    sources_send_cancel event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_send_cancel(view, head, &event, out);
}

static void hooks_send_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_clock_tick(view, head, &event, out);
}

static void hooks_send_thunk_outcall_go(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_outcall_go(view, head, &event, out);
}

static void hooks_send_thunk_answered_blobs(const ev_view *view, const ev_head *head,
                                            const unsigned char *payload, ev_out *out) {
    outcall_answered_blobs event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_answered_blobs(view, head, &event, out);
}

static void hooks_send_thunk_outcall_done(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_outcall_done(view, head, &event, out);
}

static void hooks_send_thunk_started(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    hooks_send_on_started(view, head, &event, out);
}

static void hooks_send_book_thunk_send_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sources_send_wanted event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_send_wanted(state, head, &event);
}

static void hooks_send_book_thunk_send_wanted_page(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    sources_send_wanted_page event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_send_wanted_page(state, head, &event);
}

static void hooks_send_book_thunk_send_cancel(void *state, const ev_head *head, const unsigned char *payload) {
    sources_send_cancel event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_send_cancel(state, head, &event);
}

static void hooks_send_book_thunk_send_ended(void *state, const ev_head *head, const unsigned char *payload) {
    sources_send_ended event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_send_ended(state, head, &event);
}

static void hooks_send_book_thunk_outcall_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_outcall_want(state, head, &event);
}

static void hooks_send_book_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_outcall_go(state, head, &event);
}

static void hooks_send_book_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_outcall_done(state, head, &event);
}

static void hooks_send_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_clock_tick(state, head, &event);
}

static void hooks_send_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    hooks_send_book_on_clock_wake(state, head, &event);
}

static const ev_emit hooks_send_wanted_emits[] = {
    {.kind = SOURCES_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = SOURCES_SEND_ENDED, .most = 1, .entry = &sources_send_ended_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hooks_send_cancel_emits[] = {
    {.kind = SOURCES_SEND_ENDED, .most = 1, .entry = &sources_send_ended_entry},
};

static const ev_emit hooks_send_tick_emits[] = {
    {.kind = SOURCES_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hooks_send_go_emits[] = {
    {.kind = SOURCES_OUTCALL_REQUEST_BLOBS, .most = 1, .entry = &outcall_request_blobs_entry},
    {.kind = SOURCES_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit hooks_send_answered_emits[] = {
    {.kind = SOURCES_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit hooks_send_done_emits[] = {
    {.kind = SOURCES_SEND_ENDED, .most = 1, .entry = &sources_send_ended_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit hooks_send_started_emits[] = {
    {.kind = SOURCES_SEND_ENDED, .most = HOOKS_SEND_QUEUE_CAP, .entry = &sources_send_ended_entry},
};

static const ev_handler hooks_send_handlers[] = {
    {.kind = SOURCES_SEND_WANTED, .least = sizeof(sources_send_wanted), .entry = &sources_send_wanted_entry,
     .handle = hooks_send_thunk_send_wanted, .emits = hooks_send_wanted_emits, .emit_count = 3},
    {.kind = SOURCES_SEND_WANTED_LONG, .least = sizeof(sources_send_wanted),
     .entry = &sources_send_wanted_long_entry,
     .handle = hooks_send_thunk_send_wanted, .emits = hooks_send_wanted_emits, .emit_count = 3},
    {.kind = SOURCES_SEND_WANTED_PAGE, .least = sizeof(sources_send_wanted_page),
     .entry = &sources_send_wanted_page_entry,
     .handle = hooks_send_thunk_send_wanted_page, .emits = hooks_send_wanted_emits, .emit_count = 3},
    {.kind = SOURCES_SEND_CANCEL, .least = sizeof(sources_send_cancel), .entry = &sources_send_cancel_entry,
     .handle = hooks_send_thunk_send_cancel, .emits = hooks_send_cancel_emits, .emit_count = 1},
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = hooks_send_thunk_clock_tick, .emits = hooks_send_tick_emits, .emit_count = 2},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = hooks_send_thunk_outcall_go, .emits = hooks_send_go_emits, .emit_count = 2},
    {.kind = SOURCES_OUTCALL_ANSWERED_BLOBS, .least = sizeof(outcall_answered_blobs),
     .entry = &outcall_answered_blobs_entry, .handle = hooks_send_thunk_answered_blobs,
     .emits = hooks_send_answered_emits, .emit_count = 1},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = hooks_send_thunk_outcall_done, .emits = hooks_send_done_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = hooks_send_thunk_started, .emits = hooks_send_started_emits, .emit_count = 1},
};

static const ev_fold hooks_send_book_folds[] = {
    {.kind = SOURCES_SEND_WANTED, .least = sizeof(sources_send_wanted), .entry = &sources_send_wanted_entry,
     .fold = hooks_send_book_thunk_send_wanted},
    {.kind = SOURCES_SEND_WANTED_LONG, .least = sizeof(sources_send_wanted),
     .entry = &sources_send_wanted_long_entry, .fold = hooks_send_book_thunk_send_wanted},
    {.kind = SOURCES_SEND_WANTED_PAGE, .least = sizeof(sources_send_wanted_page),
     .entry = &sources_send_wanted_page_entry, .fold = hooks_send_book_thunk_send_wanted_page},
    {.kind = SOURCES_SEND_CANCEL, .least = sizeof(sources_send_cancel), .entry = &sources_send_cancel_entry,
     .fold = hooks_send_book_thunk_send_cancel},
    {.kind = SOURCES_SEND_ENDED, .least = sizeof(sources_send_ended), .entry = &sources_send_ended_entry,
     .fold = hooks_send_book_thunk_send_ended},
    {.kind = SOURCES_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = hooks_send_book_thunk_outcall_want},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = hooks_send_book_thunk_outcall_go},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = hooks_send_book_thunk_outcall_done},
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = hooks_send_book_thunk_clock_tick},
    {.kind = SOURCES_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = hooks_send_book_thunk_clock_wake},
};

static const ev_selector hooks_send_selectors[] = {
    {.name = "sources.hooks_send", .offset = offsetof(hooks_send_state, book),
     .bytes = sizeof(hooks_send_book), .folds = hooks_send_book_folds,
     .fold_count = sizeof hooks_send_book_folds / sizeof hooks_send_book_folds[0]},
};

static const ev_read hooks_send_reads[] = {
    {.selector = "sources.hooks_send", .bytes = sizeof(hooks_send_book)},
};

const ev_module hooks_send_module = {
    .name = "sources.hooks_send",
    .handlers = hooks_send_handlers,
    .handler_count = sizeof hooks_send_handlers / sizeof hooks_send_handlers[0],
    .reads = hooks_send_reads,
    .read_count = sizeof hooks_send_reads / sizeof hooks_send_reads[0],
    .selectors = hooks_send_selectors,
    .selector_count = sizeof hooks_send_selectors / sizeof hooks_send_selectors[0],
    .state_bytes = sizeof(hooks_send_state),
    .scratch_bytes = HOOKS_SEND_SCRATCH_BYTES,
};

const hooks_send_book *hooks_send_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(hooks_send_book));
}

bool hooks_send_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_send_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *hooks_send_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                             uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_REQUEST_BLOBS,
                                        OUTCALL_REQUEST_BLOBS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool hooks_send_emit_send_ended(ev_out *out, const sources_send_ended *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_SEND_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool hooks_send_emit_wake(ev_out *out, const clock_wake *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CLOCK_WAKE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
