#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"

void schedule_fill_missed(const schedule_entry *entry, schedule_missed_item *item) {
    memset(item, 0, sizeof *item);
    memcpy(item->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    item->due_utc = entry->due_utc;
    item->revision = entry->revision;
    item->channel = entry->channel;
}

static bool never_left(const schedule_state *state, const editorial_pub_failed *event) {
    return event->actor == EDITORIAL_PUB_ACTOR_SYSTEM && event->http_status == 0 && event->outcome == 0 &&
           schedule_channel_mode(state, event->channel) == EDITORIAL_MODE_API;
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

const schedule_entry *schedule_find_refused_late(const schedule_state *state, const editorial_pub_failed *event,
                                                 int64_t now_utc) {
    uint32_t count = schedule_safe_post_count(state);
    if (state == NULL || !never_left(state, event)) return NULL;
    for (uint32_t slot = 0; slot < count; slot++) {
        const schedule_entry *entry = &state->entries[slot];
        if (!handed_over(entry, event->channel)) continue;
        if (!posting_missed_is_late(entry->due_utc, now_utc, schedule_missed_limit(state))) continue;
        if (is_the_late_one(entry, event)) return entry;
    }
    return NULL;
}
