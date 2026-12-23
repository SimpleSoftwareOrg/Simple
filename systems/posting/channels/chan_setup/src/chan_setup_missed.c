#include <string.h>

#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static const posting_content_event *missed_event(const posting_content_state *content, const posting_content_post *post) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &content->events[slot];
        if (event->used == 0) continue;
        if (memcmp(event->event_id, post->event_id, sizeof event->event_id) == 0) return event;
    }
    return NULL;
}

static bool missed_is_open(const posting_content_state *content, const posting_content_post *post, int64_t now_utc) {
    const posting_content_event *event = missed_event(content, post);
    if (event == NULL || event->has_core == 0) {
        return posting_phase_of(posting_phase_start_of(post->event_id, post->event_start_utc), 0, now_utc) != POSTING_PHASE_OVER;
    }
    return posting_phase_of(event->start_utc, event->end_utc, now_utc) != POSTING_PHASE_OVER;
}

uint32_t chan_setup_missed_count(const chan_setup_facts *facts, uint8_t channel) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &facts->content->posts[slot];
        if (post->used == 0 || post->missed == 0 || post->channel != channel) continue;
        if (post->state == EDITORIAL_POST_SCHEDULED_STATE && missed_is_open(facts->content, post, facts->now_utc)) count += 1u;
    }
    return count;
}
