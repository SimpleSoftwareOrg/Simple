#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/schedule/src/schedule_internal.h"

static void schedule_state_thunk_post_approved(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_post_approved(state, head, &event);
}

static void schedule_state_thunk_post_scheduled(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_post_scheduled(state, head, &event);
}

static void schedule_state_thunk_post_stale(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_post_stale(state, head, &event);
}

static void schedule_state_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    schedule_state_on_post_withdrawn(state, head, &event, tail);
}

static void schedule_state_thunk_post_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    schedule_state_on_post_rejected(state, head, &event, tail);
}

static void schedule_state_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_pub_due(state, head, &event);
}

static void schedule_state_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_pub_live(state, head, &event);
}

static void schedule_state_thunk_channel_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    schedule_state_on_channel_set(state, head, &event, tail);
}

static void schedule_state_thunk_channel_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    schedule_state_on_channel_desc(state, head, &event, tail);
}

static void schedule_state_thunk_post_missed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_missed event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_post_missed(state, head, &event);
}

static void schedule_state_thunk_missed_limit_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_missed_limit_set event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_missed_limit_set(state, head, &event);
}

static void schedule_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_clock_tick(state, head, &event);
}

static void schedule_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    schedule_state_on_clock_wake(state, head, &event);
}

static void schedule_thunk_schedule_checked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    editorial_schedule_wanted event;
    memcpy(&event, payload, sizeof event);
    schedule_on_schedule_checked(view, head, &event, out);
}

static void schedule_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    schedule_on_clock_tick(view, head, &event, out);
}

static void schedule_thunk_pub_failed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    schedule_on_pub_failed(view, head, &event, out);
}

static const ev_emit schedule_checked_emits[] = {
    {.kind = EDITORIAL_POST_SCHEDULED, .most = 1, .entry = &editorial_post_scheduled_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit schedule_tick_emits[] = {
    {.kind = EDITORIAL_PUB_DUE, .most = SCHEDULE_DUE_BATCH_MAX, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_POST_MISSED, .most = SCHEDULE_DUE_BATCH_MAX, .entry = &editorial_post_missed_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit schedule_failed_emits[] = {
    {.kind = EDITORIAL_POST_MISSED, .most = 1, .entry = &editorial_post_missed_entry},
};

static const ev_handler schedule_handlers[] = {
    {.kind = EDITORIAL_SCHEDULE_CHECKED, .least = sizeof(editorial_schedule_wanted),
     .entry = &editorial_schedule_checked_entry, .handle = schedule_thunk_schedule_checked,
     .emits = schedule_checked_emits, .emit_count = sizeof schedule_checked_emits / sizeof schedule_checked_emits[0]},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = schedule_thunk_clock_tick,
     .emits = schedule_tick_emits, .emit_count = sizeof schedule_tick_emits / sizeof schedule_tick_emits[0]},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .handle = schedule_thunk_pub_failed,
     .emits = schedule_failed_emits, .emit_count = sizeof schedule_failed_emits / sizeof schedule_failed_emits[0]},
};

static const ev_read schedule_reads[] = {
    {.selector = "editorial.schedule", .bytes = sizeof(schedule_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
};

static const ev_fold schedule_state_folds[] = {
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = schedule_state_thunk_post_approved},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = schedule_state_thunk_post_scheduled},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = schedule_state_thunk_post_stale},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = schedule_state_thunk_post_withdrawn},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = schedule_state_thunk_post_rejected},
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = schedule_state_thunk_pub_due},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = schedule_state_thunk_pub_live},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = schedule_state_thunk_channel_set},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = schedule_state_thunk_channel_desc},
    {.kind = EDITORIAL_POST_MISSED, .least = sizeof(editorial_post_missed),
     .entry = &editorial_post_missed_entry, .fold = schedule_state_thunk_post_missed},
    {.kind = EDITORIAL_MISSED_LIMIT_SET, .least = sizeof(editorial_missed_limit_set),
     .entry = &editorial_missed_limit_set_entry, .fold = schedule_state_thunk_missed_limit_set},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = schedule_state_thunk_clock_tick},
    {.kind = EDITORIAL_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = schedule_state_thunk_clock_wake},
};

static const ev_selector schedule_selectors[] = {
    {.name = "editorial.schedule", .offset = 0, .bytes = sizeof(schedule_state),
     .folds = schedule_state_folds, .fold_count = sizeof schedule_state_folds / sizeof schedule_state_folds[0]},
};

const ev_module schedule_module = {
    .name = "editorial.schedule",
    .handlers = schedule_handlers,
    .handler_count = sizeof schedule_handlers / sizeof schedule_handlers[0],
    .reads = schedule_reads,
    .read_count = sizeof schedule_reads / sizeof schedule_reads[0],
    .selectors = schedule_selectors,
    .selector_count = sizeof schedule_selectors / sizeof schedule_selectors[0],
    .state_bytes = sizeof(schedule_state),
    .scratch_bytes = sizeof(schedule_tick_result),
};

const schedule_state *schedule_read_schedule(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(schedule_state));
}

const publications_book *schedule_read_publications(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(publications_book));
}

const posting_content_state *schedule_read_content(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(posting_content_state));
}

const posts_state *schedule_read_posts(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(posts_state));
}

const rules_state *schedule_read_rules(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(rules_state));
}

bool schedule_emit_post_scheduled(ev_out *out, const editorial_post_scheduled *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_SCHEDULED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool schedule_emit_rejected(ev_out *out, const editorial_rejected *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool schedule_emit_pub_due(ev_out *out, const editorial_pub_due *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool schedule_emit_post_missed(ev_out *out, const editorial_post_missed *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_MISSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
