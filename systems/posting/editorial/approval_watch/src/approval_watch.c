#include "systems/posting/editorial/approval_watch/approval_watch.h"

#include <string.h>

#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static bool watched_state(const posting_content_post *post) {
    if (post->used == 0 || post->has_approval == 0) return false;
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static uint8_t stale_reason_of(uint8_t why) {
    static const uint8_t reasons[POSTING_APPROVAL_EVENT_UNKNOWN + 1] = {
        [POSTING_APPROVAL_OLD_FORM] = EDITORIAL_STALE_RULE_CHANGED,
        [POSTING_APPROVAL_SETUP_CHANGED] = EDITORIAL_STALE_RULE_CHANGED,
        [POSTING_APPROVAL_NO_ROUTE] = EDITORIAL_STALE_CHANNEL_DISABLED,
        [POSTING_APPROVAL_EVENT_GONE] = EDITORIAL_STALE_EVENT_REMOVED,
        [POSTING_APPROVAL_EVENT_CANCELLED] = EDITORIAL_STALE_EVENT_CANCELLED,
        [POSTING_APPROVAL_EVENT_NOT_PUBLIC] = EDITORIAL_STALE_EVENT_CHANGED,
        [POSTING_APPROVAL_EVENT_NO_ROOM] = EDITORIAL_STALE_EVENT_CHANGED,
        [POSTING_APPROVAL_EVENT_UNKNOWN] = EDITORIAL_STALE_EVENT_CHANGED,
        [POSTING_APPROVAL_EVENT_MOVED] = EDITORIAL_STALE_EVENT_CHANGED,
        [POSTING_APPROVAL_BUTTON_CHANGED] = EDITORIAL_STALE_EVENT_CHANGED,
        [POSTING_APPROVAL_CONTENT_CHANGED] = EDITORIAL_STALE_EVENT_CHANGED
    };
    return why > POSTING_APPROVAL_EVENT_UNKNOWN ? 0 : reasons[why];
}

static uint8_t live_reason_of(uint8_t why) {
    if (why == POSTING_APPROVAL_EVENT_MOVED) return EDITORIAL_ATTENTION_EVENT_CHANGED;
    return why == POSTING_APPROVAL_BUTTON_CHANGED ? EDITORIAL_ATTENTION_ADDRESS_CHANGED : 0;
}

static bool is_past(const posting_content_state *content, const posting_content_post *post, int64_t now_utc) {
    uint32_t slot;
    if (posting_phase_never_starts(post->event_id) || post->event_start_utc >= now_utc) return false;
    slot = posting_event_book_find(content->events, post->event_id);
    if (slot >= POSTING_CONTENT_EVENTS_CAP || content->events[slot].has_core == 0) return true;
    return content->events[slot].start_utc < now_utc;
}

static uint8_t why_of(const posting_content_approval *found) {
    return found->for_edit != 0 ? found->edit_why : found->send_why;
}

static bool approval_watch_corrects_live(const posting_content_state *content, const posting_content_post *post) {
    const posting_book_pub *online = posting_book_online(content->pubs, post->post_id);
    return online != NULL && online->revision != post->revision;
}

static bool approval_watch_text_refused(const approval_watch_sources *sources, const posting_content_post *post) {
    const posting_book_pub *online;
    if (sources->text_refused == NULL) return false;
    online = posting_book_online(sources->content->pubs, post->post_id);
    if (online != NULL && online->revision == post->revision) return false;
    if (posting_book_is_being_sent(sources->content->pubs, post->post_id, 0u)) return false;
    return sources->text_refused(sources->context, post);
}

static bool approval_watch_fill_text(const approval_watch_sources *sources, const posting_content_post *post,
                                     approval_watch_finding *out) {
    if (!approval_watch_text_refused(sources, post)) return false;
    *out = (approval_watch_finding){.revision = post->revision, .why = POSTING_APPROVAL_SETUP_CHANGED,
                                    .stale_reason = EDITORIAL_STALE_RULE_CHANGED, .live_reason = 0u};
    memcpy(out->post_id, post->post_id, EDITORIAL_ID_BYTES);
    return true;
}

static bool find_in_post(const approval_watch_sources *sources, const posting_content_post *post, int64_t now_utc,
                         approval_watch_finding *out) {
    posting_content_approval found;
    uint8_t why;
    if (!watched_state(post)) return false;
    if (is_past(sources->content, post, now_utc)) {
        return approval_watch_corrects_live(sources->content, post) && approval_watch_fill_text(sources, post, out);
    }
    if (posting_content_glance(sources->content, post, &found) && stale_reason_of(why_of(&found)) == 0) {
        return approval_watch_fill_text(sources, post, out);
    }
    if (!posting_content_approval_of(sources->content, post->post_id, &found)) {
        return approval_watch_fill_text(sources, post, out);
    }
    why = why_of(&found);
    *out = (approval_watch_finding){.revision = post->revision, .why = why, .stale_reason = stale_reason_of(why),
                                    .live_reason = live_reason_of(why)};
    memcpy(out->post_id, post->post_id, EDITORIAL_ID_BYTES);
    return out->stale_reason != 0 ? true : approval_watch_fill_text(sources, post, out);
}

bool approval_watch_has_approved(const posting_content_state *content, const uint8_t *event_id) {
    for (uint32_t index = 0; content != NULL && index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *post = &content->posts[index];
        if (!watched_state(post)) continue;
        if (event_id == NULL || posting_approval_has_no_event(post->event_id)) return true;
        if (memcmp(post->event_id, event_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool approval_watch_next_with(const approval_watch_sources *sources, approval_watch_walk *walk,
                              approval_watch_finding *out) {
    if (sources == NULL || sources->content == NULL || walk == NULL || out == NULL) return false;
    while (walk->next < POSTING_CONTENT_POSTS_CAP) {
        const posting_content_post *post = &sources->content->posts[walk->next];
        walk->next += 1u;
        if (find_in_post(sources, post, walk->now_utc, out)) return true;
    }
    return false;
}

bool approval_watch_next(const posting_content_state *content, approval_watch_walk *walk, approval_watch_finding *out) {
    const approval_watch_sources sources = {.content = content};
    return approval_watch_next_with(&sources, walk, out);
}
