#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    WEEK_WATCH_US_PER_S = 1000000,
    WEEK_ROW_CHANGES = 16,
    WEEK_ROW_PART = WEEK_WATCH_ID_BYTES + 9,
    WEEK_ROW_OWN_BRAND = 1,
    WEEK_ROW_OTHER_BRANDS = 2,
    WEEK_ROW_LEFT_OUT = 3
};

/* One row for all posts that found no place in the watch; its subject is no post's id. */
static const uint8_t week_left_out_subject[EDITORIAL_ID_BYTES] = {0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE,
                                                                 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE};

/* What the chat was told of: the changes of the post's own brand. Zero when there is none. */
static uint32_t week_row_mark_of_own(const week_watch_change *changes, uint32_t count, uint8_t brand) {
    static uint8_t parts[WEEK_ROW_CHANGES * WEEK_ROW_PART];
    uint8_t digest[SHA256_BYTES];
    uint32_t used = 0;
    uint32_t mark = 0;
    for (uint32_t index = 0; index < count && index < WEEK_ROW_CHANGES; index++) {
        const week_watch_event *event = changes[index].after != NULL ? changes[index].after : changes[index].before;
        uint8_t *part = parts + used;
        if (event->brand != brand) continue;
        memcpy(part, event->event_id, WEEK_WATCH_ID_BYTES);
        part[WEEK_WATCH_ID_BYTES] = (uint8_t)changes[index].kind;
        memcpy(part + WEEK_WATCH_ID_BYTES + 1, &event->start_utc, sizeof event->start_utc);
        used += WEEK_ROW_PART;
    }
    if (used > 0 && sha256_of(parts, used, digest)) memcpy(&mark, digest, sizeof mark);
    return mark;
}

/* The row is opened anew when the own-brand changes differ, so that each change is told once. */
static void posting_alerts_week_row(posting_alerts_state *state, const ev_head *head, const week_watch_post *post) {
    static week_watch_change changes[WEEK_ROW_CHANGES];
    posting_alert_raise_req req = {.subject = post->post_id, .post_id = post->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_WEEK_CHANGED, .channel = post->channel};
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    uint32_t count = week_watch_changes(&state->week, post, week_watch_row_mark(post),
                                        head->time_us / WEEK_WATCH_US_PER_S, changes, WEEK_ROW_CHANGES);
    bool is_open = posting_alerts_is_open(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    req.limit_s = week_row_mark_of_own(changes, count, post->brand);
    req.reason = req.limit_s != 0u ? WEEK_ROW_OWN_BRAND : WEEK_ROW_OTHER_BRANDS;
    if (is_open && count > 0u && open != NULL && open->limit_s == req.limit_s) return;
    if (is_open) posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, post->post_id);
    if (count > 0u) posting_alerts_raise(state, &req);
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

/* Posts whose seven days have passed leave the watch, with their rows. */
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

/* A hand-written post: no event of its own and a person's words. */
void posting_alerts_week_drafted(posting_alerts_state *state, const ev_head *head, const void *payload) {
    const editorial_post_drafted *event;
    editorial_post_drafted drafted;
    uint8_t text_hash[SHA256_BYTES];
    memcpy(&drafted, payload, sizeof drafted);
    event = &drafted;
    if (head->len < sizeof drafted || drafted.text_bytes > head->len - sizeof drafted) return;
    if (!sha256_of((const char *)payload + sizeof drafted, drafted.text_bytes, text_hash)) return;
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

void posting_alerts_week_approved(posting_alerts_state *state, const ev_head *head, const uint8_t *post_id) {
    week_watch_approved(&state->week, post_id);
    posting_alerts_week_row_of(state, head, post_id);
}

void posting_alerts_week_online(posting_alerts_state *state, const ev_head *head, const uint8_t *pub_id) {
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, pub_id);
    if (link == NULL) return;
    week_watch_online(&state->week, link->post_id);
    posting_alerts_week_row_of(state, head, link->post_id);
}

void posting_alerts_week_editing(posting_alerts_state *state, const editorial_pub_follow_op *event) {
    if (event->operation == CHANNELS_OP_EDIT) week_watch_editing(&state->week, event->post_id, event->pub_id);
}

void posting_alerts_week_edited(posting_alerts_state *state, const ev_head *head, const channels_ended *event) {
    const uint8_t *post_id;
    if (event->operation != CHANNELS_OP_EDIT || event->result != CHANNELS_RESULT_LIVE) return;
    post_id = week_watch_edited(&state->week, event->pub_id);
    if (post_id != NULL) posting_alerts_week_row_of(state, head, post_id);
}

void posting_alerts_week_dropped(posting_alerts_state *state, const uint8_t *post_id) {
    week_watch_drop(&state->week, post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_WEEK_CHANGED, post_id);
}

void posting_alerts_week_on_event_set(posting_alerts_state *state, const ev_head *head, const calendar_event_set *event) {
    week_watch_event core = {.start_utc = event->start_utc, .end_utc = event->end_utc, .status = event->status,
                             .brand = event->brand};
    memcpy(core.event_id, event->event_id, sizeof core.event_id);
    week_watch_event_core(&state->week, &core);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_week_on_event_named(posting_alerts_state *state, const ev_head *head, const void *payload) {
    calendar_put_name named;
    const char *name = (const char *)payload + sizeof named;
    memcpy(&named, payload, sizeof named);
    if (head->len < sizeof named || named.text_bytes > head->len - sizeof named) return;
    week_watch_event_name(&state->week, named.event_id, name, named.text_bytes);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_week_on_event_removed(posting_alerts_state *state, const ev_head *head,
                                          const calendar_drop_event *event) {
    week_watch_event_removed(&state->week, event->event_id);
    posting_alerts_week_rows(state, head);
}

void posting_alerts_week_on_zone(posting_alerts_state *state, const editorial_rule_zone_set *event) {
    posting_zone_setting zone = {.std_offset_s = event->std_offset_s, .dst_offset_s = event->dst_offset_s,
                                 .dst_start_month = event->dst_start_month,
                                 .dst_start_hour_utc = event->dst_start_hour_utc,
                                 .dst_end_month = event->dst_end_month, .dst_end_hour_utc = event->dst_end_hour_utc};
    if (posting_zone_valid(&zone)) week_watch_zone(&state->week, &zone);
}
