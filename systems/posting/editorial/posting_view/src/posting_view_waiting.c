#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void note_missed_posts(const posting_view_facts *facts) {
    memset(facts->order->post_missed, 0, sizeof facts->order->post_missed);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry;
        if (record->active == 0 || record->kind != POSTING_ALERT_POST_MISSED) continue;
        entry = posts_find(facts->posts, record->post_id);
        if (entry == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) continue;
        facts->order->post_missed[entry - facts->posts->entries] = 1u;
    }
}

static bool is_missed_post(const posting_view_facts *facts, const posts_entry *entry) {
    return facts->order->post_missed[entry - facts->posts->entries] != 0;
}

static bool is_waiting_post(const posting_view_facts *facts, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE ||
           is_missed_post(facts, entry);
}

static bool settled_by_post(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (entry->revision != rec->revision || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return entry->due_utc != rec->due_utc || is_missed_post(facts, entry);
}

static bool is_waiting_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_DUE_STATE || rec->state == EDITORIAL_PUB_IN_FLIGHT_STATE) {
        return posting_view_pub_stopped(facts, rec->pub_id);
    }
    if (settled_by_post(facts, rec)) return false;
    return rec->state == EDITORIAL_PUB_FAILED_STATE || rec->state == EDITORIAL_PUB_UNKNOWN_STATE ||
           rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE;
}

static void note_waiting(const posting_view_facts *facts) {
    note_missed_posts(facts);
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        facts->order->pub_waits[idx] = is_waiting_pub(facts, &facts->pubs->records[idx]) ? 1u : 0u;
    }
}

static int cmp_wait_key(const posting_view_wait_key *left, const posting_view_wait_key *right) {
    if (left->rank != right->rank) return left->rank < right->rank ? -1 : 1;
    if (left->stamp_us != right->stamp_us) return left->stamp_us < right->stamp_us ? -1 : 1;
    if (left->is_pub != right->is_pub) return left->is_pub < right->is_pub ? -1 : 1;
    return memcmp(left->item_id, right->item_id, EDITORIAL_ID_BYTES);
}

static bool post_is_held(const posting_view_facts *facts, const posts_entry *entry) {
    week_batch_counts counts;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) {
        return false;
    }
    return posting_view_facts_post_held(facts, entry, &counts);
}

static size_t count_waiting(const posting_view_facts *facts) {
    size_t total = 0;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &facts->posts->entries[idx];
        if (is_waiting_post(facts, entry) || post_is_held(facts, entry)) total += 1u;
    }
    for (size_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        total += facts->order->pub_waits[idx];
    }
    return total;
}

static void consider_wait(const posting_view_wait_key *cand, const posting_view_wait_key *cursor,
                          posting_view_wait_key *best) {
    if (cursor->active != 0 && cmp_wait_key(cand, cursor) <= 0) return;
    if (best->active == 0 || cmp_wait_key(cand, best) < 0) *best = *cand;
}

static void order_waiting(const posting_view_facts *facts, int64_t now_utc) {
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &facts->posts->entries[idx];
        if (!is_waiting_post(facts, entry)) entry = NULL;
        facts->order->post_rank[idx] = posting_names_rank(facts, entry, now_utc);
    }
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const publications_record *rec = &facts->pubs->records[idx];
        const posts_entry *entry = facts->order->pub_waits[idx] != 0 ? posts_find(facts->posts, rec->post_id) : NULL;
        facts->order->pub_rank[idx] = posting_names_rank(facts, entry, now_utc);
    }
}

static bool post_wait_candidate(const posting_view_facts *facts, const posts_entry *entry, uint32_t idx,
                                posting_view_wait_key *cand) {
    memset(cand, 0, sizeof *cand);
    cand->slot = idx;
    cand->active = 1u;
    cand->rank = facts->order->post_rank[idx];
    if (is_waiting_post(facts, entry)) {
        cand->is_pub = 0u;
        cand->stamp_us = entry->state == EDITORIAL_POST_DRAFT ? entry->created_us : entry->updated_us;
        memcpy(cand->item_id, entry->post_id, EDITORIAL_ID_BYTES);
        return true;
    }
    if (!post_is_held(facts, entry)) return false;
    if (!posting_view_facts_pub_id(entry, cand->item_id)) return false;
    cand->is_pub = 2u;
    cand->stamp_us = entry->updated_us;
    return true;
}

static void scan_waiting_posts(const posting_view_facts *facts, const posting_view_wait_key *cursor,
                               posting_view_wait_key *best) {
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        posting_view_wait_key cand;
        if (!post_wait_candidate(facts, &facts->posts->entries[idx], idx, &cand)) continue;
        consider_wait(&cand, cursor, best);
    }
}

static void scan_waiting_pubs(const posting_view_facts *facts, const posting_view_wait_key *cursor,
                              posting_view_wait_key *best) {
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const publications_record *rec = &facts->pubs->records[idx];
        posting_view_wait_key cand = {.stamp_us = rec->changed_us, .slot = idx, .is_pub = 1u, .active = 1u};
        if (facts->order->pub_waits[idx] == 0) continue;
        cand.rank = facts->order->pub_rank[idx];
        memcpy(cand.item_id, rec->pub_id, EDITORIAL_ID_BYTES);
        consider_wait(&cand, cursor, best);
    }
}

static void format_wait_head(posting_view_buf *buf, uint32_t revision, uint8_t channel, const char *state) {
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " state=");
    posting_view_buf_cstr(buf, state);
}

static void format_wait_ids(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                            const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_id(buf, "pub ", pub_id);
    posting_view_buf_id(buf, " post=", post_id);
}

static void format_wait_missed(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    if (missed == NULL) return;
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "");
    posting_view_append_missed(buf, facts, missed);
    posting_alerts_put_action(buf, missed);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_post(const posting_view_facts *facts, const posts_entry *entry, int64_t stamp_us,
                             posting_view_buf *buf) {
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_view_buf_cstr(buf, " ts=");
    posting_view_buf_i64(buf, stamp_us / 1000000);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, lost_words_next(facts->content, entry->post_id, entry->state).action);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub_reason(posting_view_buf *buf, const publications_book *pubs,
                                   const publications_record *rec) {
    core_str_t note;
    if (rec->state != EDITORIAL_PUB_WAITS_PERSON_STATE || rec->reason != EDITORIAL_WAIT_DESK_CONTENT) return;
    note = publications_text(pubs, rec);
    posting_view_buf_cstr(buf, " reason=desk_content");
    if (note.len > 0u && note.ptr != NULL) {
        posting_view_buf_cstr(buf, " (");
        posting_view_buf_plain(buf, note.ptr, note.len);
        posting_view_buf_raw(buf, ")", 1u);
    }
}

static void format_wait_stopped(const posting_view_facts *facts, const publications_record *rec,
                                posting_view_buf *buf) {
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, "");
    (void)posting_view_append_stopped(buf, facts, rec->pub_id);
    posting_view_buf_cstr(buf, " action=switch_set channel=");
    posting_view_buf_u64(buf, rec->channel);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_pub(const posting_view_facts *facts, const publications_record *rec,
                            posting_view_buf *buf) {
    if (posting_view_pub_stopped(facts, rec->pub_id)) {
        format_wait_stopped(facts, rec, buf);
        return;
    }
    format_wait_ids(buf, rec->pub_id, rec->post_id);
    format_wait_head(buf, rec->revision, rec->channel, posting_view_pub_state_name(rec->state));
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_view_pub_action_name(rec->state, rec->reason));
    format_wait_pub_reason(buf, facts->pubs, rec);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, rec->post_id), " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void format_wait_held(const posting_view_facts *facts, const posts_entry *entry, posting_view_buf *buf) {
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(facts, entry, &counts) ||
        !posting_view_facts_pub_id(entry, pub_id)) return;
    format_wait_ids(buf, pub_id, entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, "held");
    posting_view_buf_cstr(buf, " action=approve reason=");
    posting_view_append_held_reason(buf, &counts);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void fill_wait_row(const posting_view_facts *facts, const posting_view_wait_key *item, posting_view_buf *buf) {
    if (item->is_pub == 0u && is_missed_post(facts, &facts->posts->entries[item->slot])) {
        format_wait_missed(facts, &facts->posts->entries[item->slot], buf);
        return;
    }
    if (item->is_pub == 0u) {
        format_wait_post(facts, &facts->posts->entries[item->slot], item->stamp_us, buf);
        return;
    }
    if (item->is_pub == 2u) {
        format_wait_held(facts, &facts->posts->entries[item->slot], buf);
        return;
    }
    format_wait_pub(facts, &facts->pubs->records[item->slot], buf);
}

static bool next_wait(const posting_view_facts *facts, const posting_view_wait_key *cursor,
                      posting_view_wait_key *best) {
    memset(best, 0, sizeof *best);
    scan_waiting_posts(facts, cursor, best);
    scan_waiting_pubs(facts, cursor, best);
    return best->active != 0;
}

static bool append_whole_wait_row(const posting_view_facts *facts, const posting_view_wait_key *item,
                                  posting_view_buf *buf) {
    size_t mark = buf->used;
    fill_wait_row(facts, item, buf);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static size_t collect_waiting_rows(const posting_view_ctx *ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    posting_view_wait_key cursor = {0};
    posting_view_wait_key best;
    size_t step = 0;
    size_t emitted = 0;
    while (emitted < cap && next_wait(&ctx->facts, &cursor, &best)) {
        if (step >= offset) {
            if (!append_whole_wait_row(&ctx->facts, &best, buf)) break;
            emitted += 1u;
        }
        cursor = best;
        step += 1u;
    }
    return emitted;
}

static void append_waiting_head(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total) {
    posting_view_buf_cstr(buf, "waiting: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
    answer_words_drafts_soon(buf, posting_view_drafts_soon(ctx));
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    posting_view_pages pages = {.head = append_waiting_head, .rows = collect_waiting_rows};
    note_waiting(&ctx->facts);
    pages.total = count_waiting(&ctx->facts);
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    posting_view_render_pages(ctx, &pages);
}
