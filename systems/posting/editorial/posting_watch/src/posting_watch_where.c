#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

static void posting_watch_where_prefix(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_answer_lines_where_head(buf, entry);
    posting_view_put_post_state(buf, facts, entry);
}

static void posting_watch_where_stop(posting_view_buf *buf, const posting_alert_record *alert) {
    posting_answer_lines_where_stop(buf, alert->reason, alert->site_id);
}

static void posting_watch_where_wait(const posting_watch_ctx *ctx, posting_view_buf *buf,
                                     const publications_channel_view *item, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *alert = ctx->facts.alerts == NULL ? NULL : posting_alerts_desk_of(ctx->facts.alerts, post_id);
    const publications_record *record = publications_by_id(ctx->facts.pubs, item->pub_id);
    if (record != NULL && pub_follow_lost_is_moot(ctx->facts.follow, record)) return;
    if (item->state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        posting_view_buf_cstr(buf, " waits for a person");
        if (alert != NULL) { posting_watch_where_stop(buf, alert); return; }
        uint8_t reason = record != NULL ? record->reason : 0u;
        posting_view_buf_cstr(buf, " reason=");
        posting_view_buf_cstr(buf, posting_alerts_reason_text(POSTING_ALERT_PUB_WAIT, reason));
        return;
    }
    if (item->state == EDITORIAL_PUB_FAILED_STATE && alert != NULL) {
        posting_view_buf_cstr(buf, " waits for a person");
        posting_watch_where_stop(buf, alert);
    }
}

static void posting_watch_where_marks(const posting_watch_ctx *ctx, posting_view_buf *buf,
                                      const publications_channel_view *item, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(&ctx->facts);
    int64_t gone_utc = 0;
    posting_watch_where_wait(ctx, buf, item, post_id);
    if (item->state != EDITORIAL_PUB_LIVE_STATE) return;
    if (pub_marks_gone_utc(ctx->facts.marks, item->pub_id, item->channel, &gone_utc)) {
        posting_answer_lines_where_gone(buf, post_known_typed_number(&books, item->pub_id).len > 0u, gone_utc);
        return;
    }
    posting_view_put_old_version(buf, &ctx->facts, posts_find(ctx->facts.posts, post_id), " online=");
    if (!posting_watch_is_watched(&ctx->facts, item->channel)) {
        posting_view_buf_cstr(buf, " watch=unwatched (channel cannot be asked)");
    }
}

static bool posting_watch_where_held(const posting_watch_ctx *ctx, posting_view_buf *buf, const posts_entry *entry) {
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(&ctx->facts, entry, &counts) || !posting_view_facts_pub_id(entry, pub_id)) {
        return false;
    }
    posting_view_buf_id(buf, " pub=", pub_id);
    posting_view_buf_cstr(buf, " state=held reason=");
    posting_when_put_held(buf, counts.approved, counts.total);
    return true;
}

static void posting_watch_where_published(const posting_watch_ctx *ctx, posting_view_buf *buf, const posts_entry *entry,
                                          const publications_channel_view *item) {
    const post_known_books books = posting_facts_books(&ctx->facts);
    const pub_marks_books mark_books = {.marks = ctx->facts.marks, .follow = ctx->facts.follow, .pubs = ctx->facts.pubs};
    posting_view_buf_id(buf, " pub=", item->pub_id);
    posting_view_buf_cstr(buf, " state=");
    if (!post_known_append_stopped(&books, buf, item->pub_id, ctx->facts.now_utc)) {
        posting_view_buf_cstr(buf, pub_marks_pub_word(&mark_books, item));
    }
    posting_facts_put_seen(buf, &ctx->facts, item);
    post_known_put_follow(&books, buf, item);
    posting_watch_where_marks(ctx, buf, item, entry->post_id);
    posting_lines_put_address(buf, item->url);
}

static void posting_watch_where_pub(const posting_watch_ctx *ctx, posting_view_buf *buf, const posts_entry *entry,
                                    const publications_channel_view *item) {
    const post_known_books books = posting_facts_books(&ctx->facts);
    static const posting_view_labels labels = {" needs=", " do=", "", false};
    const char *no_step = posting_view_no_step(&ctx->facts, entry);
    size_t mark = buf->used;
    if (buf->overflow) return;
    posting_watch_where_prefix(buf, &ctx->facts, entry);
    if (item != NULL) posting_watch_where_published(ctx, buf, entry, item);
    else if (!posting_watch_where_held(ctx, buf, entry)) posting_view_buf_cstr(buf, " pub=none state=none");
    posting_view_put_no_step(buf, " do=", no_step, "");
    if (no_step == NULL) posting_view_put_need(buf, &ctx->facts, entry, &labels);
    if (post_known_missed_of(&books, entry) == NULL) posting_facts_stands(buf, &ctx->facts, entry, STANDS_NOW_WHERE);
    posting_names_append_tail(buf, &ctx->facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
    if (buf->overflow) buf->used = mark;
}

typedef struct posting_watch_where_count {
    size_t rows;
    size_t most;
} posting_watch_where_count;

static void posting_watch_where_later(const posting_watch_ctx *ctx, const posts_entry *entry, posting_view_buf *buf, size_t rows) {
    publications_channel_view item = ctx->scratch->pub_views[POSTING_WATCH_INLINE_MAX - 1];
    for (size_t row = 0; row < rows; row++) {
        if (!publications_next_view(ctx->facts.pubs, entry->post_id, &item)) return;
        posting_watch_where_pub(ctx, buf, entry, &item);
    }
}

static size_t posting_watch_append_post_pubs(const posting_watch_ctx *ctx, const posts_entry *entry,
                                             posting_view_buf *buf, posting_watch_where_count count) {
    const size_t max_rows = count.most;
    const size_t total = count.rows;
    size_t pcount = publications_by_post(ctx->facts.pubs, entry->post_id, ctx->scratch->pub_views,
                                         POSTING_WATCH_INLINE_MAX);
    if (pcount == 0) {
        if (total < max_rows) posting_watch_where_pub(ctx, buf, entry, NULL);
        return total + 1u;
    }
    for (size_t idx = 0; idx < pcount && idx < POSTING_WATCH_INLINE_MAX; idx++) {
        if (total + idx < max_rows) posting_watch_where_pub(ctx, buf, entry, &ctx->scratch->pub_views[idx]);
    }
    if (pcount > POSTING_WATCH_INLINE_MAX && total + POSTING_WATCH_INLINE_MAX < max_rows) {
        posting_watch_where_later(ctx, entry, buf, max_rows - total - POSTING_WATCH_INLINE_MAX);
    }
    return total + pcount;
}

static void posting_watch_where_append_page(const posting_watch_ctx *ctx, const posting_order_page *page,
                                            posting_view_buf *buf, posting_watch_where_count *count) {
    for (uint32_t index = 0; index < page->count; index++) {
        const posts_entry *entry = &ctx->facts.posts->entries[page->items[index].slot];
        count->rows = posting_watch_append_post_pubs(ctx, entry, buf, *count);
    }
}

static size_t posting_watch_collect_where(const posting_watch_ctx *ctx, posting_view_buf *buf, size_t max_rows,
                                          bool *truncated) {
    posting_order_key cursor = {0};
    posting_watch_where_count count = {.rows = 0u, .most = max_rows & UINT16_MAX};
    *truncated = ctx->facts.order == NULL;
    while (ctx->facts.order != NULL) {
        posting_order_page page;
        if (!posting_order_page_init(&page, ctx->facts.order->page_keys, POSTING_ORDER_PAGE_MAX, &cursor)) break;
        posting_answer_lines_offer_of_event(ctx->facts.posts, ctx->answer->event_id, &page);
        ctx->facts.order->looked_at += POSTS_CAP;
        posting_watch_where_append_page(ctx, &page, buf, &count);
        if (buf->overflow) *truncated = true;
        if (page.count < page.cap) break;
        cursor = page.items[page.count - 1u];
    }
    if (count.rows > max_rows) *truncated = true;
    return count.rows;
}

static void posting_watch_send_where_blob(const posting_watch_ctx *ctx) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_WATCH_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_WATCH_REPLY_MAX};
    bool truncated = false;
    uint32_t list_len = 0;
    const size_t total = posting_watch_collect_where(ctx, &list, POSTING_WATCH_BLOB_ROWS_MAX, &truncated);
    if (!core_narrow_u32(list.used, &list_len)) return;
    if (!posting_reply_pages_emit_blob(&ctx->reply_io, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash)) return;
    posting_answer_lines_where_blob(&reply, ctx->answer->event_id, total);
    posting_answer_lines_where_ref(&reply, ctx->scratch->blob_hash, list_len, truncated);
    drafting_put_undrafted(&reply, ctx->facts.drafting, ctx->facts.content, ctx->answer->event_id);
    posting_reply_pages_send_text(&ctx->reply_io, (core_str_t){reply.data, reply.used}, 0);
}

void posting_watch_render_where(const posting_watch_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_WATCH_REPLY_MAX};
    bool truncated = false;
    size_t total;
    posting_view_buf_cstr(&reply, "where: ");
    posting_view_buf_hex(&reply, ctx->answer->event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_raw(&reply, "\n", 1u);
    total = posting_watch_collect_where(ctx, &reply, POSTING_WATCH_INLINE_MAX, &truncated);
    if (total > POSTING_WATCH_INLINE_MAX || truncated) { posting_watch_send_where_blob(ctx); return; }
    drafting_put_undrafted(&reply, ctx->facts.drafting, ctx->facts.content, ctx->answer->event_id);
    posting_reply_pages_send_text(&ctx->reply_io, (core_str_t){reply.data, reply.used}, 0);
}
