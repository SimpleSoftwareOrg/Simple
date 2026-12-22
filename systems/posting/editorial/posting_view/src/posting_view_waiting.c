#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static bool is_waiting_post(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE;
}

static bool is_waiting_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_DUE_STATE || rec->state == EDITORIAL_PUB_IN_FLIGHT_STATE) {
        return posting_view_pub_stopped(facts, rec->pub_id);
    }
    return rec->state == EDITORIAL_PUB_FAILED_STATE || rec->state == EDITORIAL_PUB_UNKNOWN_STATE ||
           rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE;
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
        if (is_waiting_post(entry->state) || post_is_held(facts, entry)) total += 1u;
    }
    for (size_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        if (is_waiting_pub(facts, &facts->pubs->records[idx])) total += 1u;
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
        if (!is_waiting_post(entry->state)) entry = NULL;
        facts->order->post_rank[idx] = posting_names_rank(facts, entry, now_utc);
    }
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const publications_record *rec = &facts->pubs->records[idx];
        const posts_entry *entry = is_waiting_pub(facts, rec) ? posts_find(facts->posts, rec->post_id) : NULL;
        facts->order->pub_rank[idx] = posting_names_rank(facts, entry, now_utc);
    }
}

static bool post_wait_candidate(const posting_view_facts *facts, const posts_entry *entry, uint32_t idx,
                                posting_view_wait_key *cand) {
    memset(cand, 0, sizeof *cand);
    cand->slot = idx;
    cand->active = 1u;
    cand->rank = facts->order->post_rank[idx];
    if (is_waiting_post(entry->state)) {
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
        if (!is_waiting_pub(facts, rec)) continue;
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

static void format_wait_post(const posting_view_facts *facts, const posts_entry *entry, int64_t stamp_us,
                             posting_view_buf *buf) {
    const char *action = entry->state == EDITORIAL_POST_DRAFT ? "approve" : "edit";
    posting_view_buf_id(buf, "post ", entry->post_id);
    format_wait_head(buf, entry->revision, entry->channel, posting_view_post_state_name(entry->state));
    posting_view_buf_cstr(buf, " ts=");
    posting_view_buf_i64(buf, stamp_us / 1000000);
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, action);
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
    posting_view_buf_cstr(buf, " action=approve ");
    posting_view_append_held_reason(buf, &counts);
    posting_names_append_tail(buf, facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
}

static void fill_wait_row(const posting_view_facts *facts, const posting_view_wait_key *item, posting_view_buf *buf) {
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

static size_t collect_waiting_rows(const posting_view_facts *facts, size_t offset, size_t cap,
                                   posting_view_buf *buf) {
    posting_view_wait_key cursor = {0};
    posting_view_wait_key best;
    size_t step = 0;
    size_t emitted = 0;
    while (emitted < cap && next_wait(facts, &cursor, &best)) {
        if (step >= offset) {
            if (!append_whole_wait_row(facts, &best, buf)) break;
            emitted += 1u;
        }
        cursor = best;
        step += 1u;
    }
    return emitted;
}

static void append_waiting_head(posting_view_buf *buf, size_t total) {
    posting_view_buf_cstr(buf, "waiting: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void send_waiting_part(const posting_view_ctx *ctx, size_t total, size_t offset, size_t limit) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint32_t list_len = 0;
    size_t shown;
    size_t listed = collect_waiting_rows(&ctx->facts, offset, POSTING_VIEW_BLOB_ROWS_MAX, &list);
    if (!posting_view_narrow_u32(list.used, &list_len)) return;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    append_waiting_head(&reply, total);
    posting_view_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
    if (offset + listed < total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    reply.cap = POSTING_VIEW_REPLY_MAX - POSTING_VIEW_MORE_ROOM;
    shown = collect_waiting_rows(&ctx->facts, offset, limit, &reply);
    reply.cap = POSTING_VIEW_REPLY_MAX;
    reply.overflow = false;
    posting_view_put_more(&reply, total - offset - shown, offset + shown);
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    size_t total = count_waiting(&ctx->facts);
    size_t offset = ctx->answer->revision;
    size_t limit = ctx->answer->count;
    size_t shown;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    if (limit == 0 || limit > POSTING_VIEW_INLINE_MAX) limit = POSTING_VIEW_INLINE_MAX;
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    append_waiting_head(&reply, total);
    if (offset > 0 && offset >= total) posting_view_put_past_end(&reply, offset, total);
    shown = collect_waiting_rows(&ctx->facts, offset, limit, &reply);
    if (offset < total && offset + shown < total) {
        send_waiting_part(ctx, total, offset, limit);
        return;
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
