#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

static uint8_t pub_follow_stale_reason(const posts_entry *post) {
    if (post->reason == EDITORIAL_STALE_EVENT_REMOVED) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    if (post->reason == EDITORIAL_STALE_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    return EDITORIAL_FOLLOW_ALERT_CHANGED;
}

static uint8_t pub_follow_event_reason(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(pub_follow_read_content(view), post_id, &found)) return 0;
    if (found.event_why == POSTING_APPROVAL_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    if (found.event_why == POSTING_APPROVAL_EVENT_GONE) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    return found.event_why == POSTING_APPROVAL_EVENT_MOVED ? EDITORIAL_FOLLOW_ALERT_CHANGED : 0;
}

static uint8_t pub_follow_late_reason(const posts_entry *post, uint32_t revision) {
    if (post->revision != revision) return EDITORIAL_FOLLOW_ALERT_CHANGED;
    if (post->state == EDITORIAL_POST_STALE_STATE) return pub_follow_stale_reason(post);
    return 0;
}

static bool pub_follow_told_already(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(follow, record->pub_id, record->channel);
    if (mark != NULL && mark->state != PUB_FOLLOW_MARK_NONE) return true;
    return pub_follow_action_for(follow, record->pub_id, record->channel) != NULL;
}

static void pub_follow_tell_changed(const ev_view *view, const publications_record *record, const posts_entry *post, ev_out *out) {
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = record->channel};
    if (record->mode != EDITORIAL_MODE_DESK) return;
    if (pub_follow_told_already(pub_follow_read_follow(view), record)) return;
    alert.reason = pub_follow_late_reason(post, record->revision);
    if (alert.reason == 0) alert.reason = pub_follow_event_reason(view, record->post_id);
    if (alert.reason == 0) return;
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

bool pub_follow_is_found(const pub_follow_state *state, const editorial_pub_live *event) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, event->pub_id, event->channel);
    const pub_follow_action *action = pub_follow_action_for(state, event->pub_id, event->channel);
    if (event->confirmed == 0 || event->actor != EDITORIAL_PUB_ACTOR_SYSTEM) return false;
    if (mark == NULL || mark->state != PUB_FOLLOW_MARK_WITHDRAWN) return false;
    return action == NULL || action->operation != CHANNELS_OP_DELETE;
}

static bool pub_follow_is_planned(const posts_entry *post) {
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void pub_follow_stop_new_send(const ev_head *head, const posts_entry *post, ev_out *out) {
    editorial_post_stale stale = {.cause_event_seq = head->seq, .revision = post->revision, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    memcpy(stale.post_id, post->post_id, EDITORIAL_ID_BYTES);
    (void)pub_follow_emit_post_stale(out, &stale);
}

static void pub_follow_tell_found(const ev_view *view, const ev_head *head, const publications_record *record, ev_out *out) {
    const posts_entry *post = posts_find(pub_follow_read_posts(view), record->post_id);
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = record->channel,
                                        .reason = EDITORIAL_FOLLOW_ALERT_CHANGED};
    bool is_out = pub_follow_newer_is_out(pub_follow_read_follow(view), pub_follow_read_publications(view), record);
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE) alert.reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    if (!is_out && pub_follow_is_planned(post)) pub_follow_stop_new_send(head, post, out);
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

void pub_follow_tell_late(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out) {
    const publications_book *book = pub_follow_read_publications(view);
    const posts_state *posts = pub_follow_read_posts(view);
    const publications_record *record = book == NULL ? NULL : publications_by_id(book, event->pub_id);
    const posts_entry *post = record == NULL || posts == NULL ? NULL : posts_find(posts, record->post_id);
    if (post == NULL) return;
    if (pub_follow_is_found(pub_follow_read_follow(view), event)) {
        pub_follow_tell_found(view, head, record, out);
    } else if (post->state == EDITORIAL_POST_WITHDRAWN_STATE) {
        pub_follow_withdraw_late(view, event, post, out);
    } else {
        pub_follow_tell_changed(view, record, post, out);
    }
}
