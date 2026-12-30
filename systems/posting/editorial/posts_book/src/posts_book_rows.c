#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/editorial/posts_book/src/posts_book_internal.h"

posting_event_fact posts_event_fact(const ev_head *head, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                    posting_event_fact_kind kind) {
    return (posting_event_fact){.event_id = event_id, .source_seq = ev_source_seq(head), .time_us = head->time_us, .kind = kind};
}

size_t posts_find_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 &&
            memcmp(state->events[idx].event_id, event_id, EDITORIAL_ID_BYTES) == 0) {
            return idx;
        }
    }
    return POSTS_EVENTS_CAP;
}

void posts_refresh_event_hashes(posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        if (state->entries[idx].state == 0) continue;
        if (memcmp(state->entries[idx].event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!posts_entry_hash(state, idx, state->entries[idx].content_hash)) memset(state->entries[idx].content_hash, 0, EDITORIAL_HASH_BYTES);
    }
}

uint32_t posts_known_end(int64_t end_utc) {
    uint32_t seconds = 0;
    if (end_utc < 1) return 1u;
    if (end_utc > UINT32_MAX) return UINT32_MAX;
    memcpy(&seconds, &end_utc, sizeof seconds);
    return seconds;
}
