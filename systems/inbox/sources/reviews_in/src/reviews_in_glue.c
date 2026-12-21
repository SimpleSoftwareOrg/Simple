#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static void reviews_in_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    reviews_in_on_clock_tick(view, head, &event, out);
}

static void reviews_in_thunk_outcall_go(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    reviews_in_on_outcall_go(view, head, &event, out);
}

static void reviews_in_thunk_outcall_answered(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    reviews_in_on_outcall_answered(view, head, &event, out);
}

static void reviews_in_thunk_outcall_done(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    reviews_in_on_outcall_done(view, head, &event, out);
}

static void reviews_in_poll_thunk_outcall_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_outcall_result(state, head, &event);
}

static void reviews_in_poll_thunk_settings(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_settings event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_settings(state, head, &event);
}

static void reviews_in_poll_thunk_enabled_set(void *state, const ev_head *head, const unsigned char *payload) {
    sources_source_enabled_set event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_enabled_set(state, head, &event);
}

static void reviews_in_poll_thunk_stopped(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_stopped event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_stopped(state, head, &event);
}

static void reviews_in_poll_thunk_summary(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_summary event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_summary(state, head, &event);
}

static void reviews_in_poll_thunk_page(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_page event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    reviews_in_poll_on_page(state, head, &event, tail);
}

static void reviews_in_poll_thunk_mark(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_mark event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_mark(state, head, &event);
}

static void reviews_in_poll_thunk_target(void *state, const ev_head *head, const unsigned char *payload) {
    sources_reviews_target event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_target(state, head, &event);
}

static void reviews_in_poll_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_clock_tick(state, head, &event);
}

static void reviews_in_poll_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_clock_wake(state, head, &event);
}

static void reviews_in_poll_thunk_outcall_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_outcall_want(state, head, &event);
}

static void reviews_in_poll_thunk_outcall_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_outcall_go(state, head, &event);
}

static void reviews_in_poll_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    reviews_in_poll_on_outcall_done(state, head, &event);
}

static const ev_emit reviews_in_tick_emits[] = {
    {.kind = SOURCES_POLL_STARTED, .most = 1, .entry = &sources_poll_started_entry},
    {.kind = SOURCES_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit reviews_in_go_emits[] = {
    {.kind = SOURCES_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
};

static const ev_emit reviews_in_answered_emits[] = {
    {.kind = SOURCES_MESSAGE_READY, .most = SOURCES_REVIEWS_PAGE_SIZE, .entry = &sources_message_ready_entry},
    {.kind = SOURCES_TEXT_SPAN, .most = SOURCES_REVIEWS_PAGE_SIZE, .entry = &sources_text_span_entry},
    {.kind = SOURCES_REVIEW_SEEN, .most = SOURCES_REVIEWS_PAGE_SIZE, .entry = &sources_review_seen_entry},
    {.kind = SOURCES_RECIPIENT_BLOB_LONG, .most = SOURCES_REVIEWS_PAGE_SIZE,
     .entry = &sources_recipient_blob_long_entry},
    {.kind = SOURCES_REVIEWS_SUMMARY, .most = 1, .entry = &sources_reviews_summary_entry},
    {.kind = SOURCES_REVIEWS_PAGE, .most = 1, .entry = &sources_reviews_page_entry},
    {.kind = SOURCES_REVIEWS_MARK, .most = 1, .entry = &sources_reviews_mark_entry},
    {.kind = SOURCES_REVIEWS_STOPPED, .most = 1, .entry = &sources_reviews_stopped_entry},
    {.kind = SOURCES_POLL_ENDED, .most = 1, .entry = &sources_poll_ended_entry},
    {.kind = SOURCES_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = SOURCES_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit reviews_in_done_emits[] = {
    {.kind = SOURCES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler reviews_in_handlers[] = {
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = reviews_in_thunk_clock_tick, .emits = reviews_in_tick_emits, .emit_count = 3},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = reviews_in_thunk_outcall_go, .emits = reviews_in_go_emits, .emit_count = 1},
    {.kind = SOURCES_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = reviews_in_thunk_outcall_answered, .emits = reviews_in_answered_emits, .emit_count = 11},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = reviews_in_thunk_outcall_done, .emits = reviews_in_done_emits, .emit_count = 1},
};

static const ev_fold reviews_in_poll_folds[] = {
    {.kind = SOURCES_REVIEWS_SETTINGS, .least = sizeof(sources_reviews_settings),
     .entry = &sources_reviews_settings_entry, .fold = reviews_in_poll_thunk_settings},
    {.kind = SOURCES_SOURCE_ENABLED_SET, .least = sizeof(sources_source_enabled_set),
     .entry = &sources_source_enabled_set_entry, .fold = reviews_in_poll_thunk_enabled_set},
    {.kind = SOURCES_REVIEWS_STOPPED, .least = sizeof(sources_reviews_stopped),
     .entry = &sources_reviews_stopped_entry, .fold = reviews_in_poll_thunk_stopped},
    {.kind = SOURCES_REVIEWS_SUMMARY, .least = sizeof(sources_reviews_summary),
     .entry = &sources_reviews_summary_entry, .fold = reviews_in_poll_thunk_summary},
    {.kind = SOURCES_REVIEWS_PAGE, .least = sizeof(sources_reviews_page),
     .entry = &sources_reviews_page_entry, .fold = reviews_in_poll_thunk_page},
    {.kind = SOURCES_REVIEWS_MARK, .least = sizeof(sources_reviews_mark),
     .entry = &sources_reviews_mark_entry, .fold = reviews_in_poll_thunk_mark},
    {.kind = SOURCES_REVIEWS_TARGET, .least = sizeof(sources_reviews_target),
     .entry = &sources_reviews_target_entry, .fold = reviews_in_poll_thunk_target},
    {.kind = SOURCES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = reviews_in_poll_thunk_clock_tick},
    {.kind = SOURCES_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = reviews_in_poll_thunk_clock_wake},
    {.kind = SOURCES_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = reviews_in_poll_thunk_outcall_want},
    {.kind = SOURCES_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = reviews_in_poll_thunk_outcall_go},
    {.kind = SOURCES_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = reviews_in_poll_thunk_outcall_result},
    {.kind = SOURCES_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = reviews_in_poll_thunk_outcall_done},
};

static const ev_selector reviews_in_selectors[] = {
    {.name = "sources.reviews_in", .offset = offsetof(reviews_in_state, poll), .bytes = sizeof(reviews_in_poll),
     .folds = reviews_in_poll_folds, .fold_count = sizeof reviews_in_poll_folds / sizeof reviews_in_poll_folds[0]},
};

static const ev_read reviews_in_reads[] = {
    {.selector = "sources.reviews_in", .bytes = sizeof(reviews_in_poll)},
};

const ev_module reviews_in_module = {
    .name = "sources.reviews_in",
    .handlers = reviews_in_handlers,
    .handler_count = sizeof reviews_in_handlers / sizeof reviews_in_handlers[0],
    .reads = reviews_in_reads,
    .read_count = sizeof reviews_in_reads / sizeof reviews_in_reads[0],
    .selectors = reviews_in_selectors,
    .selector_count = sizeof reviews_in_selectors / sizeof reviews_in_selectors[0],
    .state_bytes = sizeof(reviews_in_state),
    .scratch_bytes = REVIEWS_IN_SCRATCH_BYTES,
};

const reviews_in_poll *reviews_in_read_poll(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(reviews_in_poll));
}

bool reviews_in_emit_poll_started(ev_out *out, const sources_poll_started *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_POLL_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_poll_ended(ev_out *out, const sources_poll_ended *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_POLL_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_stopped(ev_out *out, const sources_reviews_stopped *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_STOPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_summary(ev_out *out, const sources_reviews_summary *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_SUMMARY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *reviews_in_emit_page(ev_out *out, const sources_reviews_page *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_PAGE, SOURCES_REVIEWS_PAGE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool reviews_in_emit_mark(ev_out *out, const sources_reviews_mark *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEWS_MARK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_review_seen(ev_out *out, const sources_review_seen *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_REVIEW_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_recipient_blob_long(ev_out *out, const sources_recipient_blob *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_RECIPIENT_BLOB_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_text_span(ev_out *out, const sources_text_span *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_TEXT_SPAN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_message_ready(ev_out *out, const sources_message_ready *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_MESSAGE_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool reviews_in_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *reviews_in_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SOURCES_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool reviews_in_emit_wake(ev_out *out, const clock_wake *event) {
    unsigned char *payload = ev_reserve(out, SOURCES_CLOCK_WAKE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
