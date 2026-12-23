#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

void schedule_fill_missed(const schedule_entry *entry, schedule_missed_item *item) {
    memset(item, 0, sizeof *item);
    memcpy(item->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    item->due_utc = entry->due_utc;
    item->revision = entry->revision;
    item->channel = entry->channel;
}

static bool never_left(const schedule_state *state, const editorial_pub_failed *event) {
    return event->actor == EDITORIAL_PUB_ACTOR_SYSTEM && event->http_status == 0 && event->outcome <= OUTCALL_OUTCOME_REFUSED &&
           schedule_channel_mode(state, event->channel) == EDITORIAL_MODE_API;
}

static bool planned_before_a_begun_start(const posts_state *posts, const schedule_entry *entry, int64_t now_utc) {
    const posts_entry *post = posts == NULL ? NULL : posts_find(posts, entry->post_id);
    if (post == NULL) return false;
    return posting_missed_past_start(entry->due_utc, posting_phase_start_of(post->event_id, post->event_start_utc), now_utc);
}

static bool is_the_late_one(const schedule_entry *entry, const editorial_pub_failed *event) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return false;
    return memcmp(pub_id, event->pub_id, EDITORIAL_ID_BYTES) == 0;
}

static bool handed_over(const schedule_entry *entry, uint8_t channel) {
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE && entry->channel == channel &&
           entry->fired == SCHEDULE_FIRED && entry->missed == 0;
}

const schedule_entry *schedule_find_refused_late(const schedule_state *state, const posts_state *posts,
                                                 const editorial_pub_failed *event, int64_t now_utc) {
    uint32_t count = schedule_safe_post_count(state);
    if (state == NULL || !never_left(state, event)) return NULL;
    for (uint32_t slot = 0; slot < count; slot++) {
        const schedule_entry *entry = &state->entries[slot];
        if (!handed_over(entry, event->channel)) continue;
        bool late = event->outcome == 0 && posting_missed_is_late(entry->due_utc, now_utc, schedule_missed_limit(state));
        if (!late && !planned_before_a_begun_start(posts, entry, now_utc)) continue;
        if (is_the_late_one(entry, event)) return entry;
    }
    return NULL;
}

static bool waits_for_a_person(const publications_book *book, const schedule_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return false;
    const publications_record *record = publications_by_id(book, pub_id);
    return record != NULL && record->state == EDITORIAL_PUB_DUE_STATE && record->mode != EDITORIAL_MODE_API &&
           record->due_utc == entry->due_utc;
}

void schedule_collect_begun(const schedule_state *state, const schedule_others *others, int64_t now_utc,
                            schedule_tick_result *result) {
    uint32_t count = schedule_safe_post_count(state);
    for (uint32_t slot = 0; slot < count && result->missed_count < SCHEDULE_DUE_BATCH_MAX; slot++) {
        const schedule_entry *entry = &state->entries[slot];
        if (!handed_over(entry, entry->channel)) continue;
        if (!planned_before_a_begun_start(others->posts, entry, now_utc)) continue;
        if (!waits_for_a_person(others->publications, entry)) continue;
        schedule_fill_missed(entry, &result->missed[result->missed_count]);
        result->missed_count += 1u;
    }
}
