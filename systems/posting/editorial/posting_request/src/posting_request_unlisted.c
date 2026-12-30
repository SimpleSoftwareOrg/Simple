#include "systems/posting/editorial/posting_request/posting_request.h"

bool posting_request_in_period(const posting_request_period *period, int64_t utc) {
    return utc >= period->from_utc && utc <= period->to_utc;
}

uint32_t posting_request_unlisted(const posts_state *posts, const posting_request_pair *pairs, const posting_request_period *period, size_t count) {
    uint32_t unlisted = 0;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &posts->entries[idx];
        if (entry->state != EDITORIAL_POST_DRAFT) continue;
        if (!posting_request_in_period(period, entry->event_start_utc)) continue;
        if (!posting_request_has_post(pairs, count, entry->post_id)) unlisted += 1u;
    }
    return unlisted;
}
