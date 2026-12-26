#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static bool waits_in_line(const posting_view_ctx *ctx, const posting_alert_record *record) {
    const posts_entry *entry = record->kind == POSTING_ALERT_DRAFT_WAIT ? posts_find(ctx->facts.posts, record->post_id) : NULL;
    return entry != NULL && !posting_view_is_near(ctx, entry);
}

static void rank_alerts(const posting_view_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry = posting_alerts_has_post(record) ? posts_find(facts->posts, record->post_id) : NULL;
        bool shown = posting_rows_alert_shown(facts, record);
        facts->order->alert_rank[slot] = shown ? posting_names_rank(facts, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        facts->order->draft_member[slot] = shown && waits_in_line(ctx, record) ? record->channel : 0u;
    }
}

static void join_drafts(posting_view_order *order, uint8_t channel) {
    posting_answer_lines_draft_join join = {.ranks = order->alert_rank, .out_ranks = order->alert_rank,
                                              .members = order->draft_member, .cap = POSTING_ALERTS_CAP, .channel = channel};
    posting_answer_lines_join_drafts(&join);
}

static size_t order_alerts(const posting_view_ctx *ctx) {
    size_t shown = posting_view_more_alerts(&ctx->facts);
    rank_alerts(ctx);
    for (uint8_t channel = 1u; channel <= EDITORIAL_CHANNELS_MAX; channel++) join_drafts(ctx->facts.order, channel);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (ctx->facts.order->alert_rank[slot] != POSTING_ORDER_HIDDEN) shown += 1u;
    }
    return shown;
}

static posting_order_key next_alert(const posting_view_facts *facts, const posting_order_key *cursor) {
    posting_order_key best = {0};
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        posting_order_key cand = {.rank = facts->order->alert_rank[slot], .stamp = -record->last_us, .slot = slot,
                                  .kind = record->kind, .active = 1u};
        memcpy(cand.item_id, record->subject, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, &best);
    }
    posting_view_more_next(facts, cursor, &best);
    return best;
}

static void count_alert_drafts(const posting_view_facts *facts, need_words_drafts *drafts) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posts_entry *entry;
        uint8_t verdict;
        if (facts->order->draft_member[slot] != drafts->channel) continue;
        entry = posts_find(facts->posts, facts->alerts->records[slot].post_id);
        drafts->count += 1u;
        if (posting_view_lacks_picture(facts, entry)) {
            drafts->no_picture += 1u;
            continue;
        }
        verdict = posting_facts_may_approve(facts, entry);
        if (verdict == POSTING_APPROVE_TAKES) drafts->can_approve += 1u;
        else if (verdict == POSTING_APPROVE_REFUSES) drafts->refused += 1u;
    }
}

static bool put_drafts_line(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    const posting_view_facts *facts = &ctx->facts;
    need_words_drafts drafts = {.channel = facts->order->draft_member[record - facts->alerts->records]};
    if (drafts.channel == 0) return false;
    count_alert_drafts(facts, &drafts);
    need_words_put_drafts(buf, &drafts);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, record->post_id), " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
    return true;
}

static void format_alert_identity(posting_view_buf *buf, const posting_view_ctx *ctx,
                                  const posting_alert_record *record) {
    posting_answer_lines_alert_id(buf, record, posting_view_event_of(&ctx->facts, record));
    posting_view_put_alert_reason(buf, &ctx->facts, record);
}

static void format_alert_names(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                         posting_alerts_has_post(record));
    bool numbered = record->kind == POSTING_ALERT_PUB_ATTENTION || action.arg == POSTING_ALERT_ARG_CHANNEL;
    if (!posting_alerts_has_post(record)) return;
    posting_names_append_tail(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id),
                                  numbered ? " channel_name=" : " channel=");
}

static void format_alert_address(posting_view_buf *buf, const posting_view_ctx *ctx,
                                 const posting_alert_record *record) {
    const publications_record *pub = publications_by_id(ctx->facts.pubs, record->subject);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return;
    posting_answer_lines_alert_addr(buf, publications_url(ctx->facts.pubs, pub),
                                        publications_remote_id(ctx->facts.pubs, pub),
                                        posting_alerts_is_refusal(record->reason));
}

static void posting_view_put_alert_planned(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_POST_FAILED) return;
    (void)posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
}

static void put_draft_time(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    posting_when_plan plan = {0};
    if (entry != NULL) plan = posting_view_proposal_of(ctx, entry);
    posting_answer_lines_put_proposed(buf, &plan);
}

static void format_alert_row(posting_view_buf *buf, const posting_view_ctx *ctx,
                             const posting_alert_record *record) {
    if (posting_rows_put_not_sent(buf, &ctx->facts, record) || put_drafts_line(buf, ctx, record)) return;
    format_alert_identity(buf, ctx, record);
    posting_alerts_put_week(buf, record);
    posting_view_put_alert_planned(buf, ctx, record);
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) put_draft_time(buf, ctx, record);
    posting_alerts_put_times(buf, record);
    posting_view_put_alert_action(buf, &ctx->facts, record);
    format_alert_address(buf, ctx, record);
    format_alert_names(buf, ctx, record);
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) approval_words_moved_button(buf, ctx->facts.content, record->post_id);
    if (posting_alerts_has_post(record)) posting_facts_put_side(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id));
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool append_whole_alert_row(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t slot) {
    size_t mark = buf->used;
    if (slot < POSTING_ALERTS_CAP) format_alert_row(buf, ctx, &ctx->facts.alerts->records[slot]);
    else posting_view_more_put(buf, &ctx->facts, slot);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static size_t collect_alert_rows(const posting_view_ctx *ctx, size_t offset, size_t cap,
                                 posting_view_buf *buf) {
    posting_order_key cursor = {0};
    size_t emitted = 0;
    for (size_t step = 0; emitted < cap; step++) {
        cursor = next_alert(&ctx->facts, &cursor);
        if (cursor.active == 0) break;
        if (step < offset) continue;
        if (!append_whole_alert_row(buf, ctx, cursor.slot)) break;
        emitted += 1u;
    }
    return emitted;
}

static void append_alerts_header(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total) {
    posting_answer_lines_put_alerts_head(buf, total, posting_alerts_dropped(ctx->facts.alerts));
}

void posting_view_render_alerts(const posting_view_ctx *ctx) {
    posting_view_pages pages = {.head = append_alerts_header, .rows = collect_alert_rows};
    pages.total = order_alerts(ctx);
    posting_view_render_pages(ctx, &pages);
}
