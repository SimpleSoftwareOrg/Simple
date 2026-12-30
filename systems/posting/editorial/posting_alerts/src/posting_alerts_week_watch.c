#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/fmt/sha256/sha256_steps.h"
#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    WEEK_WATCH_US_PER_S = 1000000,
    WEEK_ROW_CHANGES = WEEK_WATCH_MARKED,
    WEEK_ROW_PART = WEEK_WATCH_ID_BYTES + 12,
    WEEK_ROW_OWN_BRAND = 1,
    WEEK_ROW_OTHER_BRANDS = 2,
    WEEK_ROW_LEFT_OUT = 3
};

static const uint8_t week_left_out_subject[EDITORIAL_ID_BYTES] = {0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE,
                                                                 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE};

typedef struct week_row_sum {
    sha256_steps steps;
    uint32_t parts;
} week_row_sum;

static void week_row_add(week_row_sum *sum, const week_watch_change *change, uint8_t brand) {
    const week_watch_event *event = change->after != NULL ? change->after : change->before;
    const uint32_t kind = (uint32_t)change->kind;
    uint8_t part[WEEK_ROW_PART];
    if (event->brand != brand) return;
    memcpy(part, event->event_id, WEEK_WATCH_ID_BYTES);
    memcpy(part + WEEK_WATCH_ID_BYTES, &kind, sizeof kind);
    memcpy(part + WEEK_WATCH_ID_BYTES + sizeof kind, &event->start_utc, sizeof event->start_utc);
    if (sum->parts == 0u) sha256_steps_begin(&sum->steps);
    sha256_steps_add(&sum->steps, part, sizeof part);
    sum->parts += 1u;
}

static uint32_t week_row_mark_of(week_row_sum *sum) {
    uint8_t digest[SHA256_BYTES];
    uint32_t mark = 0;
    if (sum->parts > 0u && sha256_steps_end(&sum->steps, digest)) memcpy(&mark, digest, sizeof mark);
    return mark;
}

static uint32_t week_row_count(const week_watch_state *week, const week_watch_since *since, uint32_t *mark_of_own) {
    week_watch_walk walk = {.state = week, .since = since};
    week_watch_change change;
    week_row_sum sum = {.parts = 0u};
    uint32_t count = 0;
    while (week_watch_next(&walk, &change)) {
        if (count < WEEK_ROW_CHANGES) week_row_add(&sum, &change, since->post->brand);
        count += 1u;
    }
    *mark_of_own = week_row_mark_of(&sum);
    return count;
}

static void posting_alerts_week_row(posting_alerts_state *state, const ev_head *head, const week_watch_post *post) {
    posting_alert_raise_req req = {.subject = post->post_id, .post_id = post->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_WEEK_CHANGED, .channel = post->channel};
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    const week_watch_since since = {.post = post, .mark = week_watch_row_mark(post),
                                    .now_utc = head->time_us / WEEK_WATCH_US_PER_S};
    uint32_t count = week_row_count(&state->week, &since, &req.limit_s);
    const bool is_wanted = count > 0u || post->newest == WEEK_WATCH_NEWEST_HELD;
    bool is_open = posting_alerts_is_open(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    req.reason = req.limit_s != 0u || count == 0u ? WEEK_ROW_OWN_BRAND : WEEK_ROW_OTHER_BRANDS;
    if (is_open && is_wanted && open != NULL && open->limit_s == req.limit_s) return;
    if (is_open) posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    if (is_wanted) posting_alerts_raise(state, &req);
}

static void posting_alerts_week_left_out_row(posting_alerts_state *state, const ev_head *head) {
    uint8_t first[EDITORIAL_ID_BYTES] = {0};
    uint32_t count = week_watch_left_out_count(&state->week, first);
    posting_alert_raise_req req = {.subject = week_left_out_subject, .post_id = first, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_WEEK_CHANGED, .reason = WEEK_ROW_LEFT_OUT, .limit_s = count};
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_WEEK_CHANGED, week_left_out_subject);
    bool is_open = posting_alerts_is_open(state, POSTING_ALERT_WEEK_CHANGED, week_left_out_subject);
    if (is_open && open != NULL && count > 0u && open->limit_s == count) return;
    if (is_open) posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, week_left_out_subject);
    if (count > 0u) posting_alerts_raise(state, &req);
}

static void posting_alerts_week_expire(posting_alerts_state *state, const ev_head *head) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    while (week_watch_expire(&state->week, head->time_us / WEEK_WATCH_US_PER_S, post_id)) {
        posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, post_id);
    }
    posting_alerts_week_left_out_row(state, head);
}

static void posting_alerts_week_rows(posting_alerts_state *state, const ev_head *head) {
    posting_alerts_week_expire(state, head);
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->week.posts[index].used != 0) posting_alerts_week_row(state, head, &state->week.posts[index]);
    }
}

static void posting_alerts_week_row_of(posting_alerts_state *state, const ev_head *head, const uint8_t *post_id) {
    const week_watch_post *post = week_watch_find(&state->week, post_id);
    if (post != NULL) posting_alerts_week_row(state, head, post);
}

static void posting_alerts_week_drafted(posting_alerts_state *state, const ev_head *head,
                                        const editorial_post_drafted *event, ev_bytes tail) {
    uint8_t text_hash[SHA256_BYTES];
    if (head->len < sizeof *event || event->text_bytes > tail.len) return;
    if (!sha256_of(tail.bytes, event->text_bytes, text_hash)) return;
    week_watch_written written = {.post_id = event->post_id, .text_hash = text_hash,
                                  .start_utc = event->event_start_utc, .revision = event->revision,
                                  .brand = event->brand, .channel = event->channel};
    if (!posting_approval_has_no_event(event->event_id)) return;
    if (week_watch_find(&state->week, event->post_id) == NULL && event->origin != EDITORIAL_ORIGIN_PERSON) return;
    posting_alerts_week_expire(state, head);
    week_watch_text(&state->week, &written);
    posting_alerts_week_left_out_row(state, head);
    posting_alerts_week_row_of(state, head, event->post_id);
}

static void posting_alerts_week_dropped(posting_alerts_state *state, const uint8_t *post_id) {
    week_watch_withdrawn(&state->week, post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, post_id);
}

void posting_alerts_week_held(posting_alerts_state *state, const ev_head *head, const uint8_t *post_id) {
    if (week_watch_held(&state->week, post_id)) posting_alerts_week_row_of(state, head, post_id);
}

void posting_alerts_list_on_post_drafted(posting_alerts_state *state, const ev_head *head,
                                         const editorial_post_drafted *event, ev_bytes tail) {
    posting_alerts_drafted_rows(state, head, event);
    posting_alerts_week_drafted(state, head, event, tail);
}

void posting_alerts_list_on_post_names(posting_alerts_state *state, const ev_head *head, const editorial_post_names_set *event) {
    const post_nights_fact fact = {.post_id = event->post_id, .event_ids = event->event_ids,
                                  .now_utc = head->time_us / WEEK_WATCH_US_PER_S, .count = event->count};
    week_watch_names(&state->week, &fact);
}

void posting_alerts_list_on_post_approved(posting_alerts_state *state, const ev_head *head,
                                          const editorial_post_approved *event) {
    posting_alerts_approved_rows(state, head, event);
    week_watch_approved(&state->week, event->post_id);
    posting_alerts_week_row_of(state, head, event->post_id);
}

void posting_alerts_list_on_post_rejected(posting_alerts_state *state, const ev_head *head,
                                          const editorial_post_rejected *event) {
    posting_alerts_rejected_rows(state, head, event);
    if (week_watch_rejected(&state->week, event->post_id)) posting_alerts_week_row_of(state, head, event->post_id);
    else posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, event->post_id);
}

void posting_alerts_list_on_post_withdrawn(posting_alerts_state *state, const ev_head *head,
                                           const editorial_post_withdrawn *event) {
    posting_alerts_withdrawn_rows(state, head, event);
    posting_alerts_week_dropped(state, event->post_id);
}

void posting_alerts_list_on_pub_live(posting_alerts_state *state, const ev_head *head, const editorial_pub_live *event) {
    const posting_alert_link *link;
    posting_alerts_live_rows(state, head, event);
    link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    if (link == NULL) return;
    week_watch_online(&state->week, link->post_id, event->pub_id);
    posting_alerts_week_row_of(state, head, link->post_id);
}

void posting_alerts_list_on_chan_ended(posting_alerts_state *state, const ev_head *head, const channels_ended *event) {
    const uint8_t *post_id;
    posting_alerts_chan_ended_rows(state, head, event);
    if (event->operation != CHANNELS_OP_EDIT || event->result != CHANNELS_RESULT_LIVE) return;
    post_id = week_watch_edited(&state->week, event->pub_id);
    if (post_id != NULL) posting_alerts_week_row_of(state, head, post_id);
}

void posting_alerts_list_on_follow_op(posting_alerts_state *state, const ev_head *head,
                                      const editorial_pub_follow_op *event) {
    (void)head;
    if (event->operation == CHANNELS_OP_EDIT) week_watch_editing(&state->week, event->post_id, event->pub_id);
}

void posting_alerts_list_on_event_set(posting_alerts_state *state, const ev_head *head, const calendar_event_set *event) {
    week_watch_event core = {.start_utc = event->start_utc, .end_utc = event->end_utc, .status = event->status,
                             .brand = event->brand};
    memcpy(core.event_id, event->event_id, sizeof core.event_id);
    posting_event_fact fact = {.event_id = event->event_id, .source_seq = ev_source_seq(head),
                               .time_us = head->time_us, .end_utc = event->end_utc, .kind = POSTING_EVENT_CORE};
    week_watch_event_core(&state->week, &fact, &core);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_list_on_event_named(posting_alerts_state *state, const ev_head *head, const calendar_put_name *event,
                                        ev_bytes tail) {
    if (head->len < sizeof *event || event->text_bytes != tail.len) return;
    posting_event_fact fact = {.event_id = event->event_id, .source_seq = ev_source_seq(head),
                               .time_us = head->time_us, .kind = POSTING_EVENT_NAME};
    week_watch_event_name(&state->week, &fact, (const char *)tail.bytes, event->text_bytes);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_list_on_event_removed(posting_alerts_state *state, const ev_head *head,
                                          const calendar_drop_event *event) {
    posting_event_fact fact = {.event_id = event->event_id, .source_seq = ev_source_seq(head),
                               .time_us = head->time_us, .kind = POSTING_EVENT_REMOVED};
    week_watch_event_removed(&state->week, &fact);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_list_on_zone_set(posting_alerts_state *state, const ev_head *head,
                                     const editorial_rule_zone_set *event) {
    posting_zone_setting zone = {.std_offset_s = event->std_offset_s, .dst_offset_s = event->dst_offset_s,
                                 .dst_start_month = event->dst_start_month,
                                 .dst_start_hour_utc = event->dst_start_hour_utc,
                                 .dst_end_month = event->dst_end_month, .dst_end_hour_utc = event->dst_end_hour_utc};
    (void)head;
    if (posting_zone_valid(&zone)) week_watch_zone(&state->week, &zone);
}
