#include "systems/posting/editorial/approval_watch/approval_watch.h"

#include <string.h>

static bool watched_state(const posting_content_post *post) {
    if (post->used == 0 || post->has_approval == 0) return false;
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static uint8_t stale_reason_of(uint8_t why) {
    switch (why) {
    case POSTING_APPROVAL_OLD_FORM: return EDITORIAL_STALE_RULE_CHANGED;
    case POSTING_APPROVAL_EVENT_GONE: return EDITORIAL_STALE_EVENT_REMOVED;
    case POSTING_APPROVAL_EVENT_CANCELLED: return EDITORIAL_STALE_EVENT_CANCELLED;
    case POSTING_APPROVAL_EVENT_NOT_PUBLIC:
    case POSTING_APPROVAL_EVENT_MOVED:
    case POSTING_APPROVAL_BUTTON_CHANGED:
    case POSTING_APPROVAL_CONTENT_CHANGED: return EDITORIAL_STALE_EVENT_CHANGED;
    default: return 0;
    }
}

static uint8_t live_reason_of(uint8_t why) {
    if (why == POSTING_APPROVAL_EVENT_MOVED) return EDITORIAL_ATTENTION_EVENT_CHANGED;
    return why == POSTING_APPROVAL_BUTTON_CHANGED ? EDITORIAL_ATTENTION_ADDRESS_CHANGED : 0;
}

static bool find_in_post(const posting_content_state *content, const posting_content_post *post, int64_t now_utc,
                         approval_watch_finding *out) {
    posting_content_approval found;
    uint8_t why;
    if (!watched_state(post) || !posting_content_approval_of(content, post->post_id, &found)) return false;
    if (found.written_start_utc < now_utc && found.event_start_utc < now_utc) return false;
    why = found.for_edit != 0 ? found.edit_why : found.send_why;
    *out = (approval_watch_finding){.revision = post->revision, .why = why, .stale_reason = stale_reason_of(why),
                                    .live_reason = live_reason_of(why)};
    memcpy(out->post_id, post->post_id, EDITORIAL_ID_BYTES);
    return out->stale_reason != 0;
}

bool approval_watch_has_approved(const posting_content_state *content, const uint8_t *event_id) {
    for (uint32_t index = 0; content != NULL && index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *post = &content->posts[index];
        if (!watched_state(post)) continue;
        if (event_id == NULL || memcmp(post->event_id, event_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool approval_watch_next(const posting_content_state *content, approval_watch_walk *walk, approval_watch_finding *out) {
    if (content == NULL || walk == NULL || out == NULL) return false;
    while (walk->next < POSTING_CONTENT_POSTS_CAP) {
        const posting_content_post *post = &content->posts[walk->next];
        walk->next += 1u;
        if (find_in_post(content, post, walk->now_utc, out)) return true;
    }
    return false;
}
