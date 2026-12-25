#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

enum { FIRST_POST = POSTING_ALERTS_CAP, FIRST_PUB = POSTING_ALERTS_CAP + POSTS_CAP };

static uint32_t rank_posts(const posting_view_facts *facts) {
    uint32_t shown = 0;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        const bool is_shown = posting_facts_alerts_nowhere(facts, entry) || posting_facts_alerts_held_back(facts, entry);
        facts->order->post_rank[slot] = is_shown ? posting_names_rank(facts, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

static uint32_t rank_pubs(const posting_view_facts *facts) {
    uint32_t shown = 0;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        const bool is_shown = posting_facts_is_leaving(facts, rec);
        facts->order->pub_rank[slot] = is_shown ? posting_names_rank(facts, posts_find(facts->posts, rec->post_id), facts->now_utc)
                                                : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

uint32_t posting_view_more_alerts(const posting_view_facts *facts) {
    const uint32_t posts = rank_posts(facts);
    return posts + rank_pubs(facts);
}

void posting_view_more_next(const posting_view_facts *facts, const posting_order_key *cursor, posting_order_key *best) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        posting_order_key cand = {.rank = facts->order->post_rank[slot], .stamp = -entry->updated_us, .slot = FIRST_POST + slot,
                                  .kind = POSTING_ALERT_POST_MISSED, .active = 1u};
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        posting_order_key cand = {.rank = facts->order->pub_rank[slot], .stamp = -rec->changed_us, .slot = FIRST_PUB + slot,
                                  .kind = POSTING_ALERT_PUB_ATTENTION, .active = 1u};
        memcpy(cand.item_id, rec->pub_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
}

void posting_view_more_put(posting_view_buf *buf, const posting_view_facts *facts, uint32_t slot) {
    const posts_entry *entry;
    if (slot >= FIRST_PUB) {
        posting_view_put_leaving_alert(buf, facts, &facts->pubs->records[slot - FIRST_PUB]);
        return;
    }
    entry = &facts->posts->entries[slot - FIRST_POST];
    if (posting_facts_alerts_nowhere(facts, entry)) posting_view_put_nowhere_alert(buf, facts, entry);
    else posting_view_put_held_back_alert(buf, facts, entry);
}
