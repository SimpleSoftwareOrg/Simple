#include <string.h>

#include "systems/posting/editorial/notices/src/notices_internal.h"

static void notices_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    notices_on_clock_tick(view, head, &event, out);
}

static void notices_thunk_notices_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_notices_set event;
    memcpy(&event, payload, sizeof event);
    notices_on_notices_set(view, head, &event, out);
}

static void notices_thunk_post_drafted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_post_drafted event;
    memcpy(&event, payload, sizeof event);
    notices_on_post_drafted(view, head, &event, out);
}

static void notices_thunk_post_stale(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    notices_on_post_stale(view, head, &event, out);
}

static void notices_thunk_pub_failed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    notices_on_pub_failed(view, head, &event, out);
}

static void notices_thunk_pub_waits_person(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_waits_person event;
    memcpy(&event, payload, sizeof event);
    notices_on_pub_waits_person(view, head, &event, out);
}

static void notices_thunk_pub_attention_needed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_attention event;
    memcpy(&event, payload, sizeof event);
    notices_on_pub_attention_needed(view, head, &event, out);
}

static void notices_thunk_pub_follow_alert(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_follow_alert event;
    memcpy(&event, payload, sizeof event);
    notices_on_pub_follow_alert(view, head, &event, out);
}

static void notices_thunk_post_missed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_post_missed event;
    memcpy(&event, payload, sizeof event);
    notices_on_post_missed(view, head, &event, out);
}

static void notices_thunk_week_batch_released(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_week_batch_released event;
    memcpy(&event, payload, sizeof event);
    notices_on_week_batch_released(view, head, &event, out);
}

static void notices_thunk_alert(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_alert event;
    memcpy(&event, payload, sizeof event);
    notices_on_alert(view, head, &event, out);
}

static void notices_thunk_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    notices_on_ended(view, head, &event, out);
}

static void notices_thunk_story_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_story_refused event;
    memcpy(&event, payload, sizeof event);
    notices_on_story_refused(view, head, &event, out);
}

static void notices_thunk_manual_alerted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_manual_alerted event;
    memcpy(&event, payload, sizeof event);
    notices_on_manual_alerted(view, head, &event, out);
}

static void notices_thunk_job_reported(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    assist_job_reported event;
    memcpy(&event, payload, sizeof event);
    notices_on_job_reported(view, head, &event, out);
}

static void notices_thunk_notice_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_notice_ended event;
    memcpy(&event, payload, sizeof event);
    notices_on_notice_ended(view, head, &event, out);
}

static void notices_thunk_store_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    notices_on_store_seen(view, head, &event, out);
}

static void notices_state_thunk_store_seen(void *state, const ev_head *head, const unsigned char *payload) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_store_seen(state, head, &event);
}

static void notices_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_started(state, head, &event);
}

static void notices_state_thunk_notices_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notices_set event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_notices_set(state, head, &event);
}

static void notices_state_thunk_notice_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notice_wanted event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_notice_wanted(state, head, &event);
}

static void notices_state_thunk_notices_told(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notices_told event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    notices_state_on_notices_told(state, head, &event, tail);
}

static void notices_state_thunk_notice_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_notice_ended event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_notice_ended(state, head, &event);
}

static void notices_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_clock_tick(state, head, &event);
}

static void notices_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    notices_state_on_clock_wake(state, head, &event);
}

static const ev_emit notices_raised_emits[] = {
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit notices_clock_tick_emits[] = {
    {.kind = EDITORIAL_NOTICES_SET, .most = 1, .entry = &editorial_notices_set_entry},
    {.kind = EDITORIAL_NOTICES_TOLD, .most = 1, .entry = &editorial_notices_told_entry},
    {.kind = EDITORIAL_NOTICE_WANTED, .most = 1, .entry = &editorial_notice_wanted_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler notices_handlers[] = {
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = notices_thunk_clock_tick, .emits = notices_clock_tick_emits,
     .emit_count = sizeof notices_clock_tick_emits / sizeof notices_clock_tick_emits[0]},
    {.kind = EDITORIAL_NOTICES_SET, .least = sizeof(editorial_notices_set), .entry = &editorial_notices_set_entry,
     .handle = notices_thunk_notices_set, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted), .entry = &editorial_post_drafted_entry,
     .handle = notices_thunk_post_drafted, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale), .entry = &editorial_post_stale_entry,
     .handle = notices_thunk_post_stale, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed), .entry = &editorial_pub_failed_entry,
     .handle = notices_thunk_pub_failed, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .least = sizeof(editorial_pub_waits_person), .entry = &editorial_pub_waits_person_entry,
     .handle = notices_thunk_pub_waits_person, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .least = sizeof(editorial_pub_attention), .entry = &editorial_pub_attention_needed_entry,
     .handle = notices_thunk_pub_attention_needed, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .least = sizeof(editorial_pub_follow_alert), .entry = &editorial_pub_follow_alert_entry,
     .handle = notices_thunk_pub_follow_alert, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_POST_MISSED, .least = sizeof(editorial_post_missed), .entry = &editorial_post_missed_entry,
     .handle = notices_thunk_post_missed, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .least = sizeof(editorial_week_batch_released), .entry = &editorial_week_batch_released_entry,
     .handle = notices_thunk_week_batch_released, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_ALERT, .least = sizeof(channels_alert), .entry = &channels_alert_entry,
     .handle = notices_thunk_alert, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_ENDED, .least = sizeof(channels_ended), .entry = &channels_ended_entry,
     .handle = notices_thunk_ended, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_STORY_REFUSED, .least = sizeof(channels_story_refused), .entry = &channels_story_refused_entry,
     .handle = notices_thunk_story_refused, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_MANUAL_ALERTED, .least = sizeof(assist_manual_alerted), .entry = &assist_manual_alerted_entry,
     .handle = notices_thunk_manual_alerted, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_JOB_REPORTED, .least = sizeof(assist_job_reported), .entry = &assist_job_reported_entry,
     .handle = notices_thunk_job_reported, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_NOTICE_ENDED, .least = sizeof(channels_notice_ended), .entry = &channels_notice_ended_entry,
     .handle = notices_thunk_notice_ended, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
    {.kind = NOTICES_SLOT_STORE_SEEN, .least = sizeof(channels_store_seen), .entry = &channels_store_seen_entry,
     .handle = notices_thunk_store_seen, .emits = notices_raised_emits,
     .emit_count = sizeof notices_raised_emits / sizeof notices_raised_emits[0]},
};

static const ev_read notices_reads[] = {
    {.selector = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.posting_access", .bytes = sizeof(posting_ask_access)},
    {.selector = "editorial.notices", .bytes = sizeof(notices_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)},
};

static const ev_fold notices_state_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = notices_state_thunk_started},
    {.kind = EDITORIAL_NOTICES_SET, .least = sizeof(editorial_notices_set), .entry = &editorial_notices_set_entry,
     .fold = notices_state_thunk_notices_set},
    {.kind = EDITORIAL_NOTICE_WANTED, .least = sizeof(editorial_notice_wanted), .entry = &editorial_notice_wanted_entry,
     .fold = notices_state_thunk_notice_wanted},
    {.kind = EDITORIAL_NOTICES_TOLD, .least = sizeof(editorial_notices_told), .entry = &editorial_notices_told_entry,
     .fold = notices_state_thunk_notices_told},
    {.kind = NOTICES_SLOT_NOTICE_ENDED, .least = sizeof(channels_notice_ended), .entry = &channels_notice_ended_entry,
     .fold = notices_state_thunk_notice_ended},
    {.kind = NOTICES_SLOT_STORE_SEEN, .least = sizeof(channels_store_seen), .entry = &channels_store_seen_entry,
     .fold = notices_state_thunk_store_seen},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = notices_state_thunk_clock_tick},
    {.kind = EDITORIAL_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = notices_state_thunk_clock_wake},
};

static const ev_selector notices_selectors[] = {
    {.name = "editorial.notices", .offset = 0, .bytes = sizeof(notices_state),
     .folds = notices_state_folds, .fold_count = sizeof notices_state_folds / sizeof notices_state_folds[0]},
};

static const ev_entry *const notices_slots[] = {
    &channels_alert_entry, &channels_ended_entry, &channels_story_refused_entry, &assist_manual_alerted_entry,
    &assist_job_reported_entry, &channels_notice_ended_entry, &channels_store_seen_entry,
};

const ev_module notices_module = {
    .name = "editorial.notices",
    .handlers = notices_handlers,
    .handler_count = sizeof notices_handlers / sizeof notices_handlers[0],
    .reads = notices_reads,
    .read_count = sizeof notices_reads / sizeof notices_reads[0],
    .selectors = notices_selectors,
    .selector_count = sizeof notices_selectors / sizeof notices_selectors[0],
    .slots = notices_slots,
    .slot_count = sizeof notices_slots / sizeof notices_slots[0],
    .state_bytes = sizeof(notices_state),
    .scratch_bytes = sizeof(notices_scratch),
};

const posting_alerts_state *notices_read_alerts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_alerts_state));
}

const posting_content_state *notices_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

const posts_state *notices_read_posts(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(posts_state));
}

const publications_book *notices_read_pubs(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(publications_book));
}

const drafting_state *notices_read_drafting(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(drafting_state));
}

const rules_state *notices_read_rules(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(rules_state));
}

const posting_ask_access *notices_read_access(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(posting_ask_access));
}

const notices_state *notices_read_notices(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(notices_state));
}

unsigned char *notices_emit_notices_told(ev_out *out, const editorial_notices_told *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_NOTICES_TOLD, EDITORIAL_NOTICES_TOLD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool notices_emit_notices_set(ev_out *out, const editorial_notices_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_NOTICES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *notices_emit_notice_wanted(ev_out *out, const editorial_notice_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_NOTICE_WANTED, EDITORIAL_NOTICE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const pub_follow_state *notices_read_follow(const ev_view *view) {
    enum { row = 8 }; return ev_view_state(view, row, sizeof(pub_follow_state));
}

const pub_marks_state *notices_read_marks(const ev_view *view) {
    enum { row = 9 }; return ev_view_state(view, row, sizeof(pub_marks_state));
}
