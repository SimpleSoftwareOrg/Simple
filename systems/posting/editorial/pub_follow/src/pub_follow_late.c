#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

static uint8_t pub_follow_withdrawn_reason(const posts_entry *post) {
    if (post->actor == EDITORIAL_ORIGIN_PERSON) return EDITORIAL_FOLLOW_ALERT_PERSON;
    if (post->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED) return EDITORIAL_FOLLOW_ALERT_REMOVED;
    if (post->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED) return EDITORIAL_FOLLOW_ALERT_CANCELLED;
    return EDITORIAL_FOLLOW_ALERT_PERSON;
}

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
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE) return pub_follow_withdrawn_reason(post);
    if (post->revision != revision) return EDITORIAL_FOLLOW_ALERT_CHANGED;
    if (post->state == EDITORIAL_POST_STALE_STATE) return pub_follow_stale_reason(post);
    return 0;
}

void pub_follow_tell_late(const ev_view *view, const editorial_pub_live *event, ev_out *out) {
    const publications_book *book = pub_follow_read_publications(view);
    const posts_state *posts = pub_follow_read_posts(view);
    const publications_record *record = book == NULL ? NULL : publications_by_id(book, event->pub_id);
    const posts_entry *post = record == NULL || posts == NULL ? NULL : posts_find(posts, record->post_id);
    editorial_pub_follow_alert alert = {0};
    if (post == NULL || record->mode != EDITORIAL_MODE_DESK) return;
    if (pub_follow_withdraw_record_blocked(pub_follow_read_follow(view), record)) return;
    alert.reason = pub_follow_late_reason(post, record->revision);
    if (alert.reason == 0) alert.reason = pub_follow_event_reason(view, record->post_id);
    if (alert.reason == 0) return;
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    alert.revision = record->revision;
    alert.channel = record->channel;
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}
