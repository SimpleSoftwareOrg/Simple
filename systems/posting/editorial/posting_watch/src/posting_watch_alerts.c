#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

static size_t posting_watch_order_alerts(const posting_watch_ctx *ctx) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    size_t shown = 0u;
    posting_watch_prepare(ctx);
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row)) shown += 1u;
    return shown;
}

enum {
    POSTING_WATCH_ALERT_SCAN_PLACES = POSTING_ALERTS_CAP + POSTS_CAP + PUBLICATIONS_CAP + POSTING_WATCH_PLANNED_GROUPS
};

typedef struct posting_watch_range {
    size_t offset;
    size_t skipped;
    size_t emitted;
    size_t cap;
} posting_watch_range;

static void posting_watch_offer_alerts(const posting_watch_ctx *ctx, posting_order_page *page) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row)) {
        posting_order_key candidate = {.rank = row.rank, .stamp = row.stamp, .slot = row.slot,
                                       .kind = row.alert_kind, .active = 1u};
        memcpy(candidate.item_id, row.item_id, EDITORIAL_ID_BYTES);
        posting_order_page_offer(page, &candidate);
    }
    ctx->facts.order->looked_at += POSTING_WATCH_ALERT_SCAN_PLACES;
}

static uint32_t posting_watch_fill_alerts_page(const posting_watch_ctx *ctx, const posting_order_key *cursor,
                                               posting_order_page *page) {
    if (!posting_order_page_init(page, ctx->facts.order->pages.keys, POSTING_ORDER_PAGE_MAX, cursor)) return 0u;
    posting_watch_offer_alerts(ctx, page);
    return page->count;
}

static void posting_watch_count_drafts(const posting_view_facts *facts, need_words_drafts *drafts) {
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

static bool posting_watch_put_drafts_line(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    const posting_view_facts *facts = &ctx->facts;
    need_words_drafts drafts = {.channel = facts->order->draft_member[record - facts->alerts->records]};
    if (drafts.channel == 0) return false;
    posting_watch_count_drafts(facts, &drafts);
    need_words_put_drafts(buf, &drafts);
    posting_names_append_tail(buf, facts, posts_find(facts->posts, record->post_id), " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
    return true;
}

static void posting_watch_format_identity(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                          const posting_alert_record *record) {
    posting_answer_lines_alert_id(buf, record, posting_watch_event_of(&ctx->facts, record));
    posting_view_put_alert_reason(buf, &ctx->facts, record);
}

static void posting_watch_format_names(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                       const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason,
                                                        posting_alerts_has_post(record));
    bool numbered = record->kind == POSTING_ALERT_PUB_ATTENTION || action.arg == POSTING_ALERT_ARG_CHANNEL;
    if (!posting_alerts_has_post(record)) return;
    posting_names_append_tail(buf, &ctx->facts, posts_find(ctx->facts.posts, record->post_id),
                              numbered ? " channel_name=" : " channel=");
}

static void posting_watch_format_address(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                         const posting_alert_record *record) {
    const publications_record *pub = publications_by_id(ctx->facts.pubs, record->subject);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return;
    posting_answer_lines_alert_addr(buf, publications_url(ctx->facts.pubs, pub),
                                    publications_remote_id(ctx->facts.pubs, pub),
                                    posting_alerts_is_refusal(record->reason));
}

static void posting_watch_put_planned(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    bool lost = record->kind == POSTING_ALERT_APPROVAL_LOST;
    if (!lost && record->kind != POSTING_ALERT_POST_MISSED && record->kind != POSTING_ALERT_POST_FAILED) return;
    posting_names_append_time(buf, &ctx->facts, record->due_utc, " planned=");
    if (lost && posting_view_utc(ctx->now_us) >= record->due_utc) posting_view_buf_cstr(buf, ", the time has passed");
}

static void posting_watch_put_draft_time(posting_view_buf *buf, const posting_watch_ctx *ctx, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(ctx->facts.posts, record->post_id);
    posting_when_plan plan = {0};
    if (entry != NULL) plan = posting_facts_proposal_of(&ctx->facts, ctx->work.plan_room, ctx->now_us, entry);
    posting_answer_lines_put_proposed(buf, &plan);
}

static void posting_watch_put_stopped_planned(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                              const posting_alert_record *record) {
    uint32_t held;
    if (record->kind != POSTING_ALERT_CHANNEL_HALTED && record->kind != POSTING_ALERT_REFRESH_FAILED) return;
    if (record != posting_alerts_stop_of(ctx->facts.alerts, record->channel)) return;
    held = posting_watch_stopped_planned_count(ctx->work.planned, record);
    if (held == 0u) return;
    posting_view_buf_cstr(buf, " planned_posts=");
    posting_view_buf_u64(buf, held);
}

static void posting_watch_shut_for(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const bool is_of_channel = record->kind == POSTING_ALERT_CHANNEL_HALTED || record->kind == POSTING_ALERT_REFRESH_FAILED;
    const posts_entry *entry = !is_of_channel && posting_alerts_has_post(record) ? posts_find(facts->posts, record->post_id) : NULL;
    const uint8_t channel = record->channel != 0u || entry == NULL ? record->channel : entry->channel;
    posting_watch_shut_row(buf, facts, entry, channel);
}

static void posting_watch_format_alert(posting_view_buf *buf, const posting_watch_ctx *ctx,
                                       const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(&ctx->facts);
    posting_watch_shut_for(buf, &ctx->facts, record);
    if (posting_rows_put_not_sent(buf, &ctx->facts, record) || posting_watch_put_drafts_line(buf, ctx, record)) return;
    posting_watch_format_identity(buf, ctx, record);
    posting_alerts_put_week(buf, record);
    posting_watch_put_planned(buf, ctx, record);
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) posting_watch_put_draft_time(buf, ctx, record);
    posting_alerts_put_times(buf, record);
    posting_watch_put_stopped_planned(buf, ctx, record);
    posting_view_put_alert_action(buf, &ctx->facts, record);
    posting_watch_format_address(buf, ctx, record);
    posting_watch_format_names(buf, ctx, record);
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) approval_words_moved_button(buf, ctx->facts.content, record->post_id);
    if (posting_alerts_has_post(record)) post_known_put_side(&books, buf, posts_find(ctx->facts.posts, record->post_id));
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool posting_watch_append_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot) {
    size_t mark = buf->used;
    if (slot < POSTING_ALERTS_CAP) posting_watch_format_alert(buf, ctx, &ctx->facts.alerts->records[slot]);
    else posting_watch_more_put(buf, ctx, slot);
    buf->shut = 0u;
    posting_view_buf_drop_unread(buf);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static bool posting_watch_take_alerts_page(const posting_watch_ctx *ctx, const posting_order_page *page,
                                           posting_view_buf *buf, posting_watch_range *range) {
    for (uint32_t index = 0u; index < page->count && range->emitted < range->cap; index++) {
        const posting_order_key *item = &page->items[index];
        if (range->skipped < range->offset) {
            range->skipped += 1u;
            continue;
        }
        if (!posting_watch_append_alert(buf, ctx, item->slot)) return false;
        range->emitted += 1u;
    }
    return true;
}

static size_t posting_watch_collect_alerts(const void *raw_ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    const posting_watch_ctx *ctx = raw_ctx;
    posting_watch_range range = {.offset = offset, .cap = cap};
    posting_order_key cursor = {0};
    while (range.emitted < range.cap) {
        posting_order_page page;
        uint32_t count = posting_watch_fill_alerts_page(ctx, &cursor, &page);
        if (!posting_watch_take_alerts_page(ctx, &page, buf, &range)) break;
        if (count < POSTING_ORDER_PAGE_MAX) break;
        cursor = page.items[count - 1u];
    }
    return range.emitted;
}

static void posting_watch_alerts_head(posting_view_buf *buf, const void *raw_ctx, size_t total) {
    const posting_watch_ctx *ctx = raw_ctx;
    posting_answer_lines_put_alerts_head(buf, total, posting_alerts_dropped(ctx->facts.alerts));
}

static posting_rights_ask posting_watch_rights_ask(const posting_watch_ctx *ctx) {
    return (posting_rights_ask){.access = ctx->facts.access, .ticket = &ctx->answer->call.ticket,
                                .is_owner = posting_setup_is_owner(ctx->facts.owners, &ctx->answer->call.ticket) ? 1u : 0u};
}

static uint8_t posting_watch_lost_needs_approve(const posting_watch_ctx *ctx, const posting_alert_record *record,
                                                const posting_rights_ask *ask) {
    posting_content_approval *found = &ctx->scratch->approval;
    if (record->kind != POSTING_ALERT_APPROVAL_LOST || ctx->facts.content == NULL) return 0u;
    if (!posting_content_approval_of(ctx->facts.content, record->post_id, found)) return 0u;
    if ((found->lost_why != 0u && found->lost_why != POSTING_APPROVAL_EVENT_CANCELLED &&
         found->lost_why != POSTING_APPROVAL_EVENT_GONE) || found->place_moved != 0u) {
        return posting_rights_missing_action(ask, "approve");
    }
    return 0u;
}

static uint8_t posting_watch_rights_more_slot(const posting_watch_ctx *ctx, uint32_t slot,
                                              const posting_rights_ask *ask) {
    if (slot < POSTING_ALERTS_CAP + POSTS_CAP &&
        posting_watch_alerts_nowhere(&ctx->facts, &ctx->facts.posts->entries[slot - POSTING_ALERTS_CAP])) {
        return posting_rights_missing_action(ask, "route_ids_set");
    }
    return 0u;
}

static uint8_t posting_watch_rights_for_slot(const posting_watch_ctx *ctx, uint32_t slot,
                                             const posting_view_buf *row_buf) {
    posting_rights_ask ask = posting_watch_rights_ask(ctx);
    core_str_t action = posting_view_buf_part_of(row_buf, POSTING_PART_ACTION);
    uint8_t missing = posting_rights_missing_span(&ask, action.ptr, action.len);
    const posting_alert_record *record;
    if (slot >= POSTING_ALERTS_CAP) {
        missing |= posting_watch_rights_more_slot(ctx, slot, &ask);
        return missing;
    }
    record = &ctx->facts.alerts->records[slot];
    if (posting_rows_no_step(&ctx->facts, record) != NULL || ctx->facts.order->draft_member[slot] != 0u) return missing;
    if (action.len == 0u) {
        const char *name = posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record)).name;
        missing |= posting_rights_missing_action(&ask, name);
    }
    missing |= posting_watch_lost_needs_approve(ctx, record, &ask);
    return missing;
}

static uint8_t posting_watch_scan_one_alert(const posting_watch_ctx *ctx, uint32_t slot,
                                            posting_view_buf *list) {
    posting_parts *parts = &ctx->scratch->parts;
    posting_view_buf row;
    *parts = (posting_parts){0};
    row = (posting_view_buf){.data = list->data + list->used, .cap = list->cap - list->used, .parts = parts};
    if (slot < POSTING_ALERTS_CAP) posting_watch_format_alert(&row, ctx, &ctx->facts.alerts->records[slot]);
    else posting_watch_more_put(&row, ctx, slot);
    if (row.overflow) {
        list->overflow = true;
        return 0u;
    }
    list->used += row.used;
    return posting_watch_rights_for_slot(ctx, slot, &row);
}

static uint8_t posting_watch_scan_alerts_page(const posting_watch_ctx *ctx, const posting_order_page *page,
                                              posting_view_buf *list, posting_watch_range *range) {
    uint8_t missing = 0u;
    for (uint32_t index = 0u; index < page->count && range->emitted < range->cap; index++) {
        const posting_order_key *item = &page->items[index];
        if (range->skipped < range->offset) {
            range->skipped += 1u;
            continue;
        }
        missing |= posting_watch_scan_one_alert(ctx, item->slot, list);
        if (list->overflow) break;
        range->emitted += 1u;
    }
    return missing;
}

static uint8_t posting_watch_scan_rights(const posting_watch_ctx *ctx, size_t offset, size_t cap) {
    posting_watch_range range = {.offset = offset, .cap = cap};
    posting_order_key cursor = {0};
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_WATCH_LIST_CAP};
    uint8_t missing = 0u;
    while (range.emitted < range.cap) {
        posting_order_page page;
        uint32_t count = posting_watch_fill_alerts_page(ctx, &cursor, &page);
        missing |= posting_watch_scan_alerts_page(ctx, &page, &list, &range);
        if (list.overflow || count < POSTING_ORDER_PAGE_MAX) break;
        cursor = page.items[count - 1u];
    }
    return missing;
}

static void posting_watch_append_rights(const posting_watch_ctx *ctx, posting_view_buf *buf, uint8_t missing) {
    posting_rights_ask ask = posting_watch_rights_ask(ctx);
    const core_str_t note = posting_rights_note(missing);
    if (note.len == 0u || buf == NULL || buf->overflow) return;
    if (posting_ask_authorize(ask.access, ask.ticket, POSTING_TOOL_SHOW) != POSTING_REASON_OK) return;
    if (buf->used > 0u && buf->data[buf->used - 1u] != '\n') posting_view_buf_raw(buf, "\n", 1u);
    posting_view_buf_raw(buf, note.ptr, note.len);
}

static void posting_watch_blob_head(const posting_watch_ctx *ctx, const posting_reply_pages_spec *pages,
                                    posting_view_buf *reply, uint32_t list_len) {
    posting_watch_alerts_head(reply, ctx, pages->total);
    posting_lines_put_blob_ref(reply, "list_blob", ctx->scratch->blob_hash, list_len);
}

static void posting_watch_blob_with_rights(const posting_watch_ctx *ctx, const posting_reply_pages_spec *pages,
                                           size_t limit, uint8_t missing) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_WATCH_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_WATCH_REPLY_MAX};
    uint32_t list_len = 0u;
    size_t listed = posting_watch_collect_alerts(ctx, pages->offset, POSTING_REPLY_PAGES_BLOB_ROWS_MAX, &list);
    size_t shown;
    if (!core_narrow_u32(list.used, &list_len)) return;
    if (!posting_reply_pages_emit_blob(&ctx->reply_io, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash)) return;
    posting_watch_blob_head(ctx, pages, &reply, list_len);
    if (pages->offset + listed < pages->total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    reply.cap = POSTING_WATCH_REPLY_MAX - POSTING_REPLY_PAGES_MORE_ROOM - posting_rights_note(missing).len;
    shown = posting_watch_collect_alerts(ctx, pages->offset, limit, &reply);
    reply.cap = POSTING_WATCH_REPLY_MAX;
    reply.overflow = false;
    posting_view_put_more(&reply, pages->total - pages->offset - shown, pages->offset + shown);
    posting_watch_append_rights(ctx, &reply, missing);
    posting_reply_pages_send_text(&ctx->reply_io, (core_str_t){reply.data, reply.used}, 0u);
}

static void posting_watch_render_with_rights(const posting_watch_ctx *ctx, const posting_reply_pages_spec *pages,
                                             uint8_t missing) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_WATCH_REPLY_MAX};
    size_t limit = pages->limit == 0u || pages->limit > POSTING_REPLY_PAGES_INLINE_MAX ? POSTING_REPLY_PAGES_INLINE_MAX : pages->limit;
    size_t shown;
    posting_watch_alerts_head(&reply, ctx, pages->total);
    if (pages->offset > 0u && pages->offset >= pages->total) posting_view_put_past_end(&reply, pages->offset, pages->total);
    reply.cap = POSTING_WATCH_REPLY_MAX - posting_rights_note(missing).len;
    shown = posting_watch_collect_alerts(ctx, pages->offset, limit, &reply);
    reply.cap = POSTING_WATCH_REPLY_MAX;
    reply.overflow = false;
    if (pages->offset < pages->total && pages->offset + shown < pages->total) {
        posting_watch_blob_with_rights(ctx, pages, limit, missing);
        return;
    }
    posting_watch_append_rights(ctx, &reply, missing);
    posting_reply_pages_send_text(&ctx->reply_io, (core_str_t){reply.data, reply.used}, 0u);
}

void posting_watch_render_alerts(const posting_watch_ctx *ctx) {
    posting_reply_buffers buffers = {
        .list_buf = ctx->scratch->list_buf, .list_cap = POSTING_WATCH_LIST_CAP,
        .reply_buf = ctx->scratch->reply_buf, .reply_cap = POSTING_WATCH_REPLY_MAX,
        .blob_hash = ctx->scratch->blob_hash,
    };
    posting_reply_pages_spec pages = {
        .ctx = ctx, .head = posting_watch_alerts_head, .rows = posting_watch_collect_alerts,
        .total = posting_watch_order_alerts(ctx), .offset = ctx->answer->revision, .limit = ctx->answer->count,
    };
    uint8_t missing = posting_watch_scan_rights(ctx, pages.offset, POSTING_REPLY_PAGES_BLOB_ROWS_MAX);
    if (missing != 0u) {
        posting_watch_render_with_rights(ctx, &pages, missing);
        return;
    }
    posting_reply_pages_render(&ctx->reply_io, &buffers, &pages);
}
