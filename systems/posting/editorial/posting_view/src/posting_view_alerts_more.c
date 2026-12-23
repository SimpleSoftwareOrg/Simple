#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

uint32_t posting_view_more_alerts(const posting_view_facts *facts) {
    uint32_t shown = 0;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        const bool is_shown = posting_facts_goes_nowhere(facts, entry);
        facts->order->post_rank[slot] = is_shown ? posting_names_rank(facts, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

void posting_view_more_next(const posting_view_facts *facts, const posting_order_key *cursor, posting_order_key *best) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        posting_order_key cand = {.rank = facts->order->post_rank[slot], .stamp = -entry->updated_us, .slot = POSTING_ALERTS_CAP + slot,
                                  .kind = POSTING_ALERT_POST_MISSED, .active = 1u};
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
}

void posting_view_more_put(posting_view_buf *buf, const posting_view_facts *facts, uint32_t slot) {
    posting_view_put_nowhere_alert(buf, facts, &facts->posts->entries[slot - POSTING_ALERTS_CAP]);
}
