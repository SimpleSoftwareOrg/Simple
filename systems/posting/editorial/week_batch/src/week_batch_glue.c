#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

static void week_batch_thunk_post_approved(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_post_approved(view, head, &event, out);
}

static void week_batch_thunk_post_stale(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_post_stale(view, head, &event, out);
}

static void week_batch_thunk_post_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_post_rejected(view, head, &event, out);
}

static void week_batch_thunk_post_withdrawn(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_post_withdrawn(view, head, &event, out);
}

static void week_batch_thunk_rule_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    editorial_rule_week_batch event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_rule_set(view, head, &event, out);
}

static void week_batch_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    week_batch_on_clock_tick(view, head, &event, out);
}

static void week_batch_state_thunk_released(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_week_batch_released event;
    memcpy(&event, payload, sizeof event);
    week_batch_state_on_released(state, head, &event);
}

static void week_batch_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    week_batch_state_on_clock_tick(state, head, &event);
}

static void week_batch_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    week_batch_state_on_clock_wake(state, head, &event);
}

static const ev_emit week_batch_shared_emits[] = {
    {.kind = EDITORIAL_POST_SCHEDULED, .most = WEEK_BATCH_EMIT_MAX, .entry = &editorial_post_scheduled_entry},
    {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .most = 1, .entry = &editorial_week_batch_released_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler week_batch_handlers[] = {
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .handle = week_batch_thunk_post_approved,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .handle = week_batch_thunk_post_stale,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .handle = week_batch_thunk_post_rejected,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .handle = week_batch_thunk_post_withdrawn,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
    {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .least = sizeof(editorial_rule_week_batch),
     .entry = &editorial_rule_week_batch_set_entry, .handle = week_batch_thunk_rule_set,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = week_batch_thunk_clock_tick,
     .emits = week_batch_shared_emits, .emit_count = sizeof week_batch_shared_emits / sizeof week_batch_shared_emits[0]},
};

static const ev_read week_batch_reads[] = {
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.week_batch", .bytes = sizeof(week_batch_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.schedule", .bytes = sizeof(schedule_state)},
};

static const ev_fold week_batch_state_folds[] = {
    {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .least = sizeof(editorial_week_batch_released),
     .entry = &editorial_week_batch_released_entry, .fold = week_batch_state_thunk_released},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = week_batch_state_thunk_clock_tick},
    {.kind = EDITORIAL_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = week_batch_state_thunk_clock_wake},
};

static const ev_selector week_batch_selectors[] = {
    {.name = "editorial.week_batch", .offset = 0, .bytes = sizeof(week_batch_state),
     .folds = week_batch_state_folds, .fold_count = sizeof week_batch_state_folds / sizeof week_batch_state_folds[0]},
};

const ev_module week_batch_module = {
    .name = "editorial.week_batch",
    .handlers = week_batch_handlers,
    .handler_count = sizeof week_batch_handlers / sizeof week_batch_handlers[0],
    .reads = week_batch_reads,
    .read_count = sizeof week_batch_reads / sizeof week_batch_reads[0],
    .selectors = week_batch_selectors,
    .selector_count = sizeof week_batch_selectors / sizeof week_batch_selectors[0],
    .state_bytes = sizeof(week_batch_state),
    .scratch_bytes = sizeof(rules_state),
};

const posts_state *week_batch_read_posts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posts_state));
}

const rules_state *week_batch_read_rules(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(rules_state));
}

const week_batch_state *week_batch_read_state(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(week_batch_state));
}

const posting_content_state *week_batch_read_content(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(posting_content_state));
}

const publications_book *week_batch_read_pubs(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(publications_book));
}

const schedule_state *week_batch_read_schedule(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(schedule_state));
}

bool week_batch_emit_released(ev_out *out, const editorial_week_batch_released *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_WEEK_BATCH_RELEASED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool week_batch_emit_post_scheduled(ev_out *out, const editorial_post_scheduled *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_SCHEDULED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
