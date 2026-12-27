#include <string.h>

#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

enum {
    POSTING_WATCH_FIRST_POST = POSTING_ALERTS_CAP,
    POSTING_WATCH_FIRST_PUB = POSTING_ALERTS_CAP + POSTS_CAP,
    POSTING_WATCH_FIRST_PLANNED = POSTING_ALERTS_CAP + POSTS_CAP + PUBLICATIONS_CAP
};

static uint32_t posting_watch_rank_posts(const posting_view_facts *facts) {
    uint32_t shown = 0;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        const bool is_shown = posting_watch_alerts_nowhere(facts, entry) || posting_facts_alerts_held_back(facts, entry);
        facts->order->post_rank[slot] = is_shown ? posting_names_rank(facts, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

static bool posting_watch_held_too_late(const posting_view_facts *facts, const publications_record *rec) {
    const uint8_t group = posting_view_held_group(facts, rec);
    if (rec->due_utc == 0 || (group != POSTING_VIEW_GROUP_STOPPED && group != POSTING_VIEW_GROUP_DISABLED)) return false;
    if (rec->state == EDITORIAL_PUB_LIVE_STATE || posting_rows_closed(facts, posts_find(facts->posts, rec->post_id), rec)) return false;
    if (group == POSTING_VIEW_GROUP_STOPPED && posting_alerts_stop_of(facts->alerts, rec->channel) != NULL) return false;
    return posting_facts_has_begun(facts, rec) || posting_missed_is_late(rec->due_utc, facts->now_utc, facts->alerts->missed_limit_s);
}

static bool posting_watch_leads_channel(const posting_view_facts *facts, const publications_record *rec, uint32_t *told) {
    const uint32_t mark = 1u << (rec->channel % 32u);
    if ((*told & mark) != 0 || !posting_watch_held_too_late(facts, rec)) return false;
    *told |= mark;
    return true;
}

static void posting_watch_put_held_too_late(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *first) {
    missed_words_held held = {.channel = first->channel, .is_disabled = posting_view_held_group(facts, first) == POSTING_VIEW_GROUP_DISABLED};
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        if (rec->channel != first->channel || !posting_watch_held_too_late(facts, rec)) continue;
        held.count += 1u;
        held.ahead += posting_facts_has_begun(facts, rec) ? 0u : 1u;
    }
    missed_words_too_late(buf, &held);
}

static uint32_t posting_watch_rank_pubs(const posting_view_facts *facts) {
    uint32_t shown = 0;
    uint32_t told = 0;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        const bool is_shown = posting_watch_is_leaving(facts, rec) || posting_watch_leads_channel(facts, rec, &told);
        facts->order->pub_rank[slot] = is_shown ? posting_names_rank(facts, posts_find(facts->posts, rec->post_id), facts->now_utc)
                                                : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

uint32_t posting_watch_more_alerts(const posting_watch_ctx *ctx) {
    const uint32_t posts = posting_watch_rank_posts(&ctx->facts);
    const uint32_t pubs = posting_watch_rank_pubs(&ctx->facts);
    return posts + pubs + posting_watch_rank_planned(ctx);
}

void posting_watch_more_next(const posting_watch_ctx *ctx, const posting_order_key *cursor, posting_order_key *best) {
    const posting_view_facts *facts = &ctx->facts;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        posting_order_key cand = {.rank = facts->order->post_rank[slot], .stamp = -entry->updated_us,
                                  .slot = POSTING_WATCH_FIRST_POST + slot,
                                  .kind = POSTING_ALERT_POST_MISSED, .active = 1u};
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        posting_order_key cand = {.rank = facts->order->pub_rank[slot], .stamp = -rec->changed_us,
                                  .slot = POSTING_WATCH_FIRST_PUB + slot,
                                  .kind = POSTING_ALERT_PUB_ATTENTION, .active = 1u};
        memcpy(cand.item_id, rec->pub_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
    posting_watch_planned_next(ctx, POSTING_WATCH_FIRST_PLANNED, cursor, best);
}

static void posting_watch_put_pub(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    if (posting_watch_is_leaving(facts, rec)) posting_watch_put_leaving_alert(buf, facts, rec);
    else posting_watch_put_held_too_late(buf, facts, rec);
}

void posting_watch_more_put(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot) {
    const posting_view_facts *facts = &ctx->facts;
    const posts_entry *entry;
    if (slot >= POSTING_WATCH_FIRST_PLANNED) {
        posting_watch_put_planned_alert(buf, ctx, slot - POSTING_WATCH_FIRST_PLANNED);
        return;
    }
    if (slot >= POSTING_WATCH_FIRST_PUB) {
        posting_watch_put_pub(buf, facts, &facts->pubs->records[slot - POSTING_WATCH_FIRST_PUB]);
        return;
    }
    entry = &facts->posts->entries[slot - POSTING_WATCH_FIRST_POST];
    if (posting_watch_alerts_nowhere(facts, entry)) posting_watch_put_nowhere_alert(buf, facts, entry);
    else posting_watch_put_held_back_alert(buf, facts, entry);
}
