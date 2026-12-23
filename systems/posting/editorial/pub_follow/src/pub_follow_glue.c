#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

static void pub_follow_thunk_attention(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    editorial_pub_attention event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_attention(view, head, &event, out);
}

static void pub_follow_thunk_post_approved(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_post_approved(view, head, &event, out);
}

static void pub_follow_thunk_week_batch_released(const ev_view *view, const ev_head *head,
                                                 const unsigned char *payload, ev_out *out) {
    editorial_week_batch_released event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_week_batch_released(view, head, &event, out);
}

static void pub_follow_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_clock_tick(view, head, &event, out);
}

static void pub_follow_thunk_post_withdrawn(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_post_withdrawn(view, head, &event, out);
}

static void pub_follow_thunk_pub_live(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_pub_live(view, head, &event, out);
}

static void pub_follow_thunk_chan_ended(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_chan_ended(view, head, &event, out);
}

static void pub_follow_book_thunk_op(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_op event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    pub_follow_book_on_op(state, head, &event, tail);
}

static void pub_follow_book_thunk_alert(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_alert event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_alert(state, head, &event);
}

static void pub_follow_book_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_closed event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_closed(state, head, &event);
}

static void pub_follow_book_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    pub_follow_book_on_pub_live(state, head, &event, tail);
}

static void pub_follow_book_thunk_pub_failed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_pub_failed(state, head, &event);
}

static void pub_follow_book_thunk_pub_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_unknown event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_pub_unknown(state, head, &event);
}

static void pub_follow_book_thunk_chan_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_chan_started(state, head, &event);
}

static void pub_follow_book_thunk_chan_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    pub_follow_book_on_chan_ended(state, head, &event);
}

static void pub_follow_thunk_gone(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    channels_gone event;
    memcpy(&event, payload, sizeof event);
    pub_follow_on_gone(view, head, &event, out);
}

static const ev_emit pub_follow_gone_emits[] = {
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .most = 1, .entry = &editorial_pub_follow_closed_entry},
};

static const ev_emit pub_follow_attention_emits[] = {
    {.kind = EDITORIAL_POST_STALE, .most = 1, .entry = &editorial_post_stale_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = 1, .entry = &editorial_edit_wanted_entry},
};

static const ev_emit pub_follow_approved_emits[] = {
    {.kind = EDITORIAL_PUB_DUE, .most = 1, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = 1, .entry = &editorial_pub_follow_op_entry},
    {.kind = CHANNELS_ADDRESS, .most = 1, .entry = &channels_address_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = 1, .entry = &editorial_pub_follow_alert_entry},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .most = 1, .entry = &editorial_pub_failed_report_entry},
};

static const ev_emit pub_follow_tick_emits[] = {
    {.kind = EDITORIAL_PUB_DUE, .most = 1, .entry = &editorial_pub_due_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = 1, .entry = &editorial_pub_follow_op_entry},
    {.kind = CHANNELS_ADDRESS, .most = 1, .entry = &channels_address_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = 1, .entry = &editorial_pub_follow_alert_entry},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .most = 1, .entry = &editorial_pub_failed_report_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit pub_follow_released_emits[] = {
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit pub_follow_withdrawn_emits[] = {
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = CHANNELS_CHANNELS_MAX, .entry = &editorial_pub_follow_op_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = CHANNELS_CHANNELS_MAX,
     .entry = &editorial_pub_follow_alert_entry},
};

static const ev_emit pub_follow_live_emits[] = {
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .most = 1, .entry = &editorial_pub_follow_closed_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = 1, .entry = &editorial_pub_follow_op_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = 1, .entry = &editorial_pub_follow_alert_entry},
    {.kind = EDITORIAL_POST_STALE, .most = 1, .entry = &editorial_post_stale_entry},
};

static const ev_emit pub_follow_ended_emits[] = {
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .most = 2, .entry = &editorial_pub_follow_closed_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = PUB_FOLLOW_OFFERS_MAX, .entry = &editorial_pub_follow_alert_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = PUB_FOLLOW_OFFERS_MAX, .entry = &editorial_pub_follow_op_entry},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .most = 1, .entry = &editorial_pub_failed_report_entry},
};

static const ev_handler pub_follow_handlers[] = {
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .least = sizeof(editorial_pub_attention),
     .entry = &editorial_pub_attention_needed_entry, .handle = pub_follow_thunk_attention,
     .emits = pub_follow_attention_emits, .emit_count = 2},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .handle = pub_follow_thunk_post_approved,
     .emits = pub_follow_approved_emits, .emit_count = 5},
    {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .least = sizeof(editorial_week_batch_released),
     .entry = &editorial_week_batch_released_entry, .handle = pub_follow_thunk_week_batch_released,
     .emits = pub_follow_released_emits, .emit_count = 1},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = pub_follow_thunk_clock_tick,
     .emits = pub_follow_tick_emits, .emit_count = 6},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .handle = pub_follow_thunk_post_withdrawn,
     .emits = pub_follow_withdrawn_emits, .emit_count = 2},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .handle = pub_follow_thunk_pub_live,
     .emits = pub_follow_live_emits, .emit_count = 4},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .handle = pub_follow_thunk_chan_ended,
     .emits = pub_follow_ended_emits, .emit_count = 4},
    {.kind = CHANNELS_GONE, .least = sizeof(channels_gone),
     .entry = &channels_gone_entry, .handle = pub_follow_thunk_gone,
     .emits = pub_follow_gone_emits, .emit_count = 1},
};

static const ev_fold pub_follow_book_folds[] = {
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .least = sizeof(editorial_pub_follow_op),
     .entry = &editorial_pub_follow_op_entry, .fold = pub_follow_book_thunk_op},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .least = sizeof(editorial_pub_follow_alert),
     .entry = &editorial_pub_follow_alert_entry, .fold = pub_follow_book_thunk_alert},
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .least = sizeof(editorial_pub_follow_closed),
     .entry = &editorial_pub_follow_closed_entry, .fold = pub_follow_book_thunk_closed},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = pub_follow_book_thunk_pub_live},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .fold = pub_follow_book_thunk_pub_failed},
    {.kind = EDITORIAL_PUB_UNKNOWN, .least = sizeof(editorial_pub_unknown),
     .entry = &editorial_pub_unknown_entry, .fold = pub_follow_book_thunk_pub_unknown},
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started),
     .entry = &channels_started_entry, .fold = pub_follow_book_thunk_chan_started},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .fold = pub_follow_book_thunk_chan_ended},
};

static const ev_selector pub_follow_selectors[] = {
    {.name = "editorial.pub_follow", .offset = 0, .bytes = sizeof(pub_follow_state),
     .folds = pub_follow_book_folds,
     .fold_count = sizeof pub_follow_book_folds / sizeof pub_follow_book_folds[0]},
};

static const ev_read pub_follow_reads[] = {
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.week_batch", .bytes = sizeof(week_batch_state)},
};

const ev_module pub_follow_module = {
    .name = "editorial.pub_follow",
    .handlers = pub_follow_handlers,
    .handler_count = sizeof pub_follow_handlers / sizeof pub_follow_handlers[0],
    .reads = pub_follow_reads,
    .read_count = sizeof pub_follow_reads / sizeof pub_follow_reads[0],
    .selectors = pub_follow_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(pub_follow_state),
    .scratch_bytes = PUB_FOLLOW_SCRATCH_BYTES,
};

const publications_book *pub_follow_read_publications(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(publications_book));
}

const posts_state *pub_follow_read_posts(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posts_state));
}

const drafting_state *pub_follow_read_drafting(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(drafting_state));
}

const posting_content_state *pub_follow_read_content(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(posting_content_state));
}

const pub_follow_state *pub_follow_read_follow(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(pub_follow_state));
}

const rules_state *pub_follow_read_rules(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(rules_state));
}

const week_batch_state *pub_follow_read_week_batch(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(week_batch_state));
}

bool pub_follow_emit_post_stale(ev_out *out, const editorial_post_stale *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_STALE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *pub_follow_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_EDIT_WANTED, EDITORIAL_DRAFT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool pub_follow_emit_pub_due(ev_out *out, const editorial_pub_due *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *pub_follow_emit_pub_follow_op(ev_out *out, const editorial_pub_follow_op *event,
                                             uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_OP, EDITORIAL_PUB_FOLLOW_OP_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool pub_follow_emit_pub_follow_alert(ev_out *out, const editorial_pub_follow_alert *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_ALERT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *pub_follow_emit_pub_failed_report(ev_out *out, const editorial_pub_failed_report *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FAILED_REPORT, EDITORIAL_PUB_FAILED_REPORT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool pub_follow_emit_pub_follow_closed(ev_out *out, const editorial_pub_follow_closed *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *pub_follow_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_ADDRESS, CHANNELS_ADDRESS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
