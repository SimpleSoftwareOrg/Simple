#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void note_alerts(const posting_view_facts *facts) {
    memset(facts->order->post_told, 0, sizeof facts->order->post_told);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry;
        if (record->active == 0) continue;
        if (record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_APPROVAL_LOST) continue;
        entry = posts_find(facts->posts, record->post_id);
        if (entry == NULL) continue;
        if ((record->kind == POSTING_ALERT_POST_MISSED) != (entry->state == EDITORIAL_POST_SCHEDULED_STATE)) continue;
        facts->order->post_told[entry - facts->posts->entries] = record->kind;
    }
}

static bool settled_by_post(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (rec->mode != EDITORIAL_MODE_MANUAL && rec->actor == EDITORIAL_PUB_ACTOR_PERSON) return true;
    if (entry->revision != rec->revision || entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return true;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return entry->due_utc != rec->due_utc || posting_view_is_missed_post(facts, entry);
}

static bool is_closed_pub(const posting_view_facts *facts, const publications_record *rec) {
    return posting_rows_closed(facts, posts_find(facts->posts, rec->post_id), rec);
}

static uint8_t begun_or(const posting_view_facts *facts, const posts_entry *entry, uint8_t group) {
    return posting_rows_ahead(facts, entry) ? group : POSTING_VIEW_GROUP_BEGUN;
}

static uint8_t group_of_unsent(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_LIVE_STATE) return posting_view_held_group(facts, rec);
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return POSTING_VIEW_GROUP_NONE;
    return is_closed_pub(facts, rec) ? POSTING_VIEW_GROUP_NONE : posting_view_held_group(facts, rec);
}

static uint8_t group_of_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (pub_follow_lost_is_moot(facts->follow, rec)) return POSTING_VIEW_GROUP_NONE;
    if (rec->state == EDITORIAL_PUB_UNKNOWN_STATE) return POSTING_VIEW_GROUP_UNKNOWN;
    if (rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        return rec->reason == EDITORIAL_WAIT_MANUAL ? POSTING_VIEW_GROUP_PACKS : POSTING_VIEW_GROUP_WAITS;
    }
    if (rec->state != EDITORIAL_PUB_FAILED_STATE) return group_of_unsent(facts, rec);
    if (settled_by_post(facts, rec) || is_closed_pub(facts, rec)) return POSTING_VIEW_GROUP_NONE;
    if (posting_facts_is_held_back(facts, posts_find(facts->posts, rec->post_id))) return POSTING_VIEW_GROUP_NONE;
    return begun_or(facts, posts_find(facts->posts, rec->post_id), POSTING_VIEW_GROUP_FAILED);
}

static bool post_is_held(const posting_view_facts *facts, const posts_entry *entry) {
    week_batch_counts counts;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) {
        return false;
    }
    return posting_view_facts_post_held(facts, entry, &counts);
}

static uint8_t group_of_text(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_only_the_place_changed(facts, entry)) return POSTING_VIEW_GROUP_NONE;
    if (posting_view_lacks_picture(facts, entry)) return POSTING_VIEW_GROUP_PICTURES;
    if (posting_facts_lost_its_place(facts, entry)) return POSTING_VIEW_GROUP_NOWHERE;
    if (posting_view_is_lost_plan(facts, entry)) return POSTING_VIEW_GROUP_LOST;
    if (posting_view_is_kept(facts, entry)) return POSTING_VIEW_GROUP_KEPT;
    return entry->state == EDITORIAL_POST_DRAFT ? POSTING_VIEW_GROUP_DRAFTS : POSTING_VIEW_GROUP_STALE;
}

static bool was_handed_over(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    return posting_view_facts_pub_id(entry, pub_id) && publications_by_id(facts->pubs, pub_id) != NULL;
}

static uint8_t group_of_late(const posting_view_facts *facts, const posts_entry *entry) {
    return was_handed_over(facts, entry) ? POSTING_VIEW_GROUP_NONE : POSTING_VIEW_GROUP_BEGUN;
}

static uint8_t group_of_approved(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_is_held_back(facts, entry) && !posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_HELD_BACK;
    if (post_is_held(facts, entry)) return POSTING_VIEW_GROUP_HELD;
    if (posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_NOWHERE;
    if (posting_facts_waits_for_its_day(facts, entry)) return POSTING_VIEW_GROUP_QUIET;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE || was_handed_over(facts, entry)) return POSTING_VIEW_GROUP_NONE;
    return posting_view_is_lost_plan(facts, entry) ? POSTING_VIEW_GROUP_LOST : POSTING_VIEW_GROUP_NO_TIME;
}

static uint8_t group_of_post(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_rows_too_late(facts, entry)) return group_of_late(facts, entry);
    if (posting_rows_closed(facts, entry, NULL)) return POSTING_VIEW_GROUP_NONE;
    if (posting_view_is_missed_post(facts, entry)) return begun_or(facts, entry, POSTING_VIEW_GROUP_MISSED);
    if (entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE) return group_of_text(facts, entry);
    return group_of_approved(facts, entry);
}

void posting_view_note_waiting(const posting_view_facts *facts) {
    note_alerts(facts);
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &facts->posts->entries[idx];
        bool used = entry->state >= EDITORIAL_POST_DRAFT && entry->state <= EDITORIAL_POST_SCHEDULED_STATE;
        facts->order->post_waits[idx] = used ? group_of_post(facts, entry) : POSTING_VIEW_GROUP_NONE;
    }
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        facts->order->pub_waits[idx] = group_of_pub(facts, &facts->pubs->records[idx]);
    }
}

static size_t count_waiting(const posting_view_facts *facts) {
    size_t total = 0;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        if (facts->order->post_waits[idx] != POSTING_VIEW_GROUP_NONE) total += 1u;
    }
    for (size_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        if (facts->order->pub_waits[idx] != POSTING_VIEW_GROUP_NONE) total += 1u;
    }
    return total;
}

static void order_waiting(const posting_view_facts *facts, int64_t now_utc) {
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        bool waits = facts->order->post_waits[idx] != POSTING_VIEW_GROUP_NONE;
        facts->order->post_rank[idx] = waits ? posting_names_rank(facts, &facts->posts->entries[idx], now_utc) : POSTING_ORDER_HIDDEN;
    }
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const posts_entry *entry = NULL;
        facts->order->pub_rank[idx] = POSTING_ORDER_HIDDEN;
        if (facts->order->pub_waits[idx] == POSTING_VIEW_GROUP_NONE) continue;
        entry = posts_find(facts->posts, facts->pubs->records[idx].post_id);
        facts->order->pub_rank[idx] = posting_names_rank(facts, entry, now_utc);
    }
}

static void scan_waiting_posts(const posting_view_facts *facts, const posting_order_key *cursor, posting_order_key *best) {
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &facts->posts->entries[idx];
        posting_order_key cand = {.rank = facts->order->post_rank[idx], .stamp = posting_view_wait_stamp(entry), .slot = idx,
                                  .kind = POSTING_VIEW_ROW_POST, .active = 1u};
        if (cand.rank == POSTING_ORDER_HIDDEN) continue;
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        if (facts->order->post_waits[idx] == POSTING_VIEW_GROUP_HELD) {
            cand.kind = POSTING_VIEW_ROW_HELD;
            if (!posting_view_facts_pub_id(entry, cand.item_id)) continue;
        }
        posting_order_consider(&cand, cursor, best);
    }
}

static void scan_waiting_pubs(const posting_view_facts *facts, const posting_order_key *cursor, posting_order_key *best) {
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const publications_record *rec = &facts->pubs->records[idx];
        posting_order_key cand = {.rank = facts->order->pub_rank[idx], .stamp = rec->changed_us, .slot = idx,
                                  .kind = POSTING_VIEW_ROW_PUB, .active = 1u};
        if (cand.rank == POSTING_ORDER_HIDDEN) continue;
        memcpy(cand.item_id, rec->pub_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
}

static bool append_whole_wait_row(const posting_view_ctx *ctx, const posting_order_key *item, posting_view_buf *buf) {
    size_t mark = buf->used;
    posting_when_plan plan = {0};
    if (item->kind == POSTING_VIEW_ROW_POST) plan = posting_view_proposal_of(ctx, &ctx->facts.posts->entries[item->slot]);
    posting_view_fill_wait_row(&ctx->facts, item, &plan, buf);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static size_t collect_waiting_rows(const posting_view_ctx *ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    posting_order_key cursor = {0};
    size_t emitted = 0;
    for (size_t step = 0; emitted < cap; step++) {
        posting_order_key best = {0};
        scan_waiting_posts(&ctx->facts, &cursor, &best);
        scan_waiting_pubs(&ctx->facts, &cursor, &best);
        if (best.active == 0) break;
        cursor = best;
        if (step < offset) continue;
        if (!append_whole_wait_row(ctx, &best, buf)) break;
        emitted += 1u;
    }
    return emitted;
}

static void append_waiting_head(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total) {
    posting_view_buf_cstr(buf, "waiting: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
    answer_words_drafts_soon(buf, posting_view_drafts_soon(ctx));
    posting_view_put_unseen(buf, &ctx->facts);
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    posting_view_pages pages = {.head = append_waiting_head, .rows = collect_waiting_rows};
    posting_view_note_waiting(&ctx->facts);
    pages.total = count_waiting(&ctx->facts);
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    posting_view_render_pages(ctx, &pages);
}
