#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_waits/posting_waits.h"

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

static int64_t planned_rank(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec = posting_facts_own_pub(facts, entry);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || posting_waits_own_pub(facts, entry)) return POSTING_ORDER_HIDDEN;
    if (rec == NULL || rec->state == EDITORIAL_PUB_DUE_STATE || posting_facts_leaves_again(facts, entry)) return entry->due_utc;
    return POSTING_ORDER_HIDDEN;
}

static int64_t rank_in_list(const posting_view_facts *facts, uint8_t list, uint32_t slot) {
    const posts_entry *entry = &facts->posts->entries[slot];
    const uint8_t group = facts->order->post_waits[slot];
    if (list == POSTING_VIEW_LIST_NOT_SENT) {
        return group == POSTING_VIEW_GROUP_NOT_SENT ? posting_names_rank(facts, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
    }
    if (list == POSTING_VIEW_LIST_PLANNED) return group == POSTING_VIEW_GROUP_NONE ? planned_rank(facts, entry) : POSTING_ORDER_HIDDEN;
    return group == POSTING_VIEW_GROUP_NOT_SENT ? POSTING_ORDER_HIDDEN : facts->order->post_rank[slot];
}

static void order_list(const posting_view_facts *facts, uint8_t list) {
    order_waiting(facts, facts->now_utc);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) facts->order->post_rank[slot] = rank_in_list(facts, list, slot);
    if (list == POSTING_VIEW_LIST_WAITING) return;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) facts->order->pub_rank[slot] = POSTING_ORDER_HIDDEN;
}

static size_t count_listed(const posting_view_facts *facts) {
    return posting_answer_lines_count_ranked(facts->order->post_rank, POSTS_CAP, facts->order->pub_rank, PUBLICATIONS_CAP);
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

static void note_row_refused(const posting_view_ctx *ctx, const posting_order_key *item) {
    const posts_entry *entry = item->kind == POSTING_VIEW_ROW_POST ? &ctx->facts.posts->entries[item->slot] : NULL;
    if (item->kind == POSTING_VIEW_ROW_HELD) {
        entry = posts_find(ctx->facts.posts, posting_facts_missing_beside(&ctx->facts, &ctx->facts.posts->entries[item->slot]).post_id);
    }
    posting_view_note_refused(ctx, entry);
}

static bool append_whole_wait_row(const posting_view_ctx *ctx, const posting_order_key *item, posting_view_buf *buf) {
    size_t mark = buf->used;
    posting_when_plan plan = {0};
    if (item->kind == POSTING_VIEW_ROW_POST) plan = posting_view_proposal_of(ctx, &ctx->facts.posts->entries[item->slot]);
    note_row_refused(ctx, item);
    posting_view_fill_wait_row(&ctx->facts, item, &plan, buf);
    if (!buf->overflow) return true;
    buf->used = mark;
    return false;
}

static bool next_waiting(const posting_view_facts *facts, posting_order_key *cursor) {
    posting_order_key best = {0};
    scan_waiting_posts(facts, cursor, &best);
    scan_waiting_pubs(facts, cursor, &best);
    if (best.active == 0) return false;
    *cursor = best;
    return true;
}

static size_t collect_waiting_rows(const posting_view_ctx *ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    posting_order_key cursor = {0};
    size_t emitted = 0;
    for (size_t step = 0; emitted < cap && next_waiting(&ctx->facts, &cursor); step++) {
        if (step < offset) continue;
        if (!append_whole_wait_row(ctx, &cursor, buf)) break;
        emitted += 1u;
    }
    return emitted;
}

bool posting_view_can_approve_post(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_ask_outlook *after;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (entry == NULL || entry->channel == 0u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    after = posting_view_after_approve(ctx, entry);
    if (entry->state != EDITORIAL_POST_DRAFT && ctx->scratch->judge_room.approval.approve_again == 0u) return false;
    if (after->post.will.kind == APPROVAL_WORDS_NOT_ASKED || after->post.will.kind == APPROVAL_WORDS_CANNOT) return false;
    if (!approval_words_sheet_hash(&after->post, &ctx->scratch->judge_room.approval, hash)) return false;
    return approval_words_sheet_why(&after->post, &ctx->scratch->judge_room.approval, hash) == POSTING_REASON_OK;
}

static bool dedup_read(const void *raw, uint8_t is_pub, uint32_t slot, posting_page_dedup_row *row) {
    const posting_view_facts *facts = raw;
    const publications_record *rec;
    if (is_pub == 0u) {
        *row = (posting_page_dedup_row){.post_id = facts->posts->entries[slot].post_id, .slot = slot, .group = facts->order->post_waits[slot]};
        return true;
    }
    rec = &facts->pubs->records[slot];
    *row = (posting_page_dedup_row){.post_id = rec->post_id, .pub_id = rec->pub_id, .changed_us = rec->changed_us, .revision = rec->revision,
                                    .slot = slot, .is_pub = 1u, .group = facts->order->pub_waits[slot], .pub_state = rec->state,
                                    .wait_reason = rec->reason, .is_paused = facts->order->pub_waits[slot] == POSTING_VIEW_GROUP_PAUSED ? 1u : 0u};
    return true;
}

static void dedup_hide(const void *raw, uint8_t is_pub, uint32_t slot) {
    const posting_view_facts *facts = raw;
    if (is_pub != 0u) facts->order->pub_rank[slot] = POSTING_ORDER_HIDDEN;
    else facts->order->post_rank[slot] = POSTING_ORDER_HIDDEN;
}

_Static_assert(POSTING_PAGE_DEDUP_BYTES <= POSTING_VIEW_LIST_CAP && POSTS_CAP + PUBLICATIONS_CAP < POSTING_PAGE_DEDUP_SLOTS, "every row has a slot");
static const posting_page_dedup_ops wait_dedup_ops = {dedup_read, dedup_hide, POSTS_CAP, PUBLICATIONS_CAP};

void posting_view_fill_wait_entry(const posting_view_ctx *ctx, const posts_entry *entry, posting_page_wait_row *row) {
    const posting_view_facts *facts = &ctx->facts;
    row->has_post_id = 1u;
    memcpy(row->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    row->event_id = entry->event_id;
    row->title = post_names_title(facts->content, entry);
    row->channel = entry->channel;
    row->post_state = entry->state;
    row->channel_name = post_names_channel(facts->drafting, entry->channel);
    row->text = posts_text_of(facts->posts, entry->post_id);
    row->image_count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : EDITORIAL_IMAGES_MAX;
    row->image_names = (core_str_t){entry->images, (size_t)row->image_count * EDITORIAL_IMAGE_NAME_BYTES};
    row->event_start_utc = entry->event_start_utc;
    memcpy(row->lang, entry->lang, EDITORIAL_LANG_BYTES);
    row->can_approve = posting_view_can_approve_post(ctx, entry) ? 1u : 0u;
    if (ctx->dedup_on == 0u) return;
    const posting_page_dedup_table table = {.buf = ctx->scratch->list_buf, .ctx = facts, .ops = &wait_dedup_ops};
    row->dropped_warnings = posting_page_dedup_flags(&table, row->post_id);
}

static void fill_wait_number(const posting_order_key *item, const publications_record *rec, posting_page_wait_row *row) {
    if (rec != NULL || item->kind == POSTING_VIEW_ROW_HELD) row->has_pub_id = 1u;
    if (row->has_pub_id != 0u) memcpy(row->pub_id, item->item_id, EDITORIAL_ID_BYTES);
}

static void gather_wait_refuse(const posting_view_ctx *ctx, const posting_order_key *item,
                               const posts_entry *entry, posting_page_wait_row *row) {
    if (item->kind != POSTING_VIEW_ROW_POST || entry == NULL || entry->state != EDITORIAL_POST_DRAFT) return;
    if (entry->channel == 0u || entry->channel > EDITORIAL_CHANNELS_MAX || row->can_approve != 0u) return;
    row->refuse_post = &ctx->scratch->judge_room.after.post;
    row->refuse_found = &ctx->scratch->judge_room.approval;
}

static void gather_wait_row(const void *raw, const posting_order_key *item,
                            posting_page_wait_row *row, posting_view_buf *text_buf) {
    const posting_view_ctx *ctx = raw;
    const posting_view_facts *facts = &ctx->facts;
    const publications_record *rec = item->kind == POSTING_VIEW_ROW_PUB ? &facts->pubs->records[item->slot] : NULL;
    const posts_entry *entry = rec == NULL ? &facts->posts->entries[item->slot] : posts_find(facts->posts, rec->post_id);
    *row = (posting_page_wait_row){.content = facts->content,
                                   .group = rec != NULL ? facts->order->pub_waits[item->slot] : facts->order->post_waits[item->slot],
                                   .base_offset_s = facts->rules->zone_set != 0 ? facts->rules->zone.std_offset_s : 0};
    memcpy(row->item_id, item->item_id, EDITORIAL_ID_BYTES);
    if (item->kind == POSTING_VIEW_ROW_POST) row->plan = posting_view_proposal_of(ctx, entry);
    if (rec != NULL) row->wait_reason = rec->reason;
    if (entry != NULL) posting_view_fill_wait_entry(ctx, entry, row);
    else if (rec != NULL) row->channel = rec->channel;
    posting_view_put_due(ctx, entry, rec, row);
    fill_wait_number(item, rec, row);
    note_row_refused(ctx, item);
    posting_view_fill_wait_row(facts, item, &row->plan, text_buf);
    row->step_is_general = posting_answer_lines_is_deny_do(posting_view_buf_part_of(text_buf, POSTING_PART_DO)) ? 1u : 0u;
    gather_wait_refuse(ctx, item, entry, row);
}

void posting_view_wait_room(posting_view_scratch *scratch, posting_page_room *room) {
    *room = (posting_page_room){
        .row_text = scratch->wait_text, .row_text_cap = sizeof scratch->wait_text,
        .channel = scratch->wait_channel, .channel_cap = sizeof scratch->wait_channel,
        .beginning = scratch->wait_beginning, .beginning_cap = sizeof scratch->wait_beginning,
        .moment = scratch->wait_moment, .moment_cap = sizeof scratch->wait_moment,
        .lang = scratch->wait_lang, .picture = &scratch->wait_picture, .parts = &scratch->wait_parts};
}

static void visit_waiting_page(const posting_view_ctx *ctx, posting_page_wait_source *source,
                               posting_view_waiting_fn visit, const void *user) {
    posting_page_room room;
    posting_view_wait_room(ctx->scratch, &room);
    source->ctx = ctx;
    source->room = &room;
    source->gather = gather_wait_row;
    visit(source, user);
}

static void send_waiting_page(const posting_page_wait_source *source, const void *user) {
    const rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = source, .table = &posting_columns_waiting_table};
    posting_view_send_reply(user, &reply);
}

static bool next_waiting_cb(const void *raw, posting_order_key *cursor) {
    return next_waiting(raw, cursor);
}

static void render_waiting_page(const posting_view_ctx *ctx, size_t total) {
    const posting_page_cursor scan = {.ctx = &ctx->facts, .next = next_waiting_cb};
    posting_page_wait_source source = {.chosen = ctx->scratch->wait_chosen, .offset = ctx->answer->revision, .total = total};
    posting_order_key cursor = {0};
    for (size_t step = 0; step < source.offset && next_waiting(&ctx->facts, &cursor); step++) continue;
    source.chosen_count = posting_page_take_items(&scan, &cursor, ROWS_PAGE_ROWS, ctx->scratch->wait_chosen);
    visit_waiting_page(ctx, &source, send_waiting_page, ctx);
}

static void one_row_a_post(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask) {
    const posting_page_dedup_table table = {.buf = ctx->scratch->list_buf, .ctx = &ctx->facts, .ops = &wait_dedup_ops,
                                            .post_rank = ctx->facts.order->post_rank, .pub_rank = ctx->facts.order->pub_rank};
    posting_page_dedup_list(&table, ask->skip_post, ask->skip_ctx);
}

void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch, const posting_view_waiting_ask *ask) {
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * 1000000,
                            .dedup_on = ask->list == POSTING_VIEW_LIST_WAITING ? 1u : 0u};
    const posting_page_cursor scan = {.ctx = &ctx.facts, .next = next_waiting_cb};
    posting_page_wait_source source = {.chosen = scratch->wait_chosen};
    posting_order_key cursor = {0};
    ctx.facts.order = &scratch->order;
    posting_view_note_waiting(&ctx.facts);
    order_list(&ctx.facts, ask->list);
    if (ctx.dedup_on != 0u) one_row_a_post(&ctx, ask);
    source.total = count_listed(&ctx.facts);
    source.offset = posting_page_skip_items(&scan, ask->after, &cursor);
    if (source.offset >= source.total) {
        cursor = (posting_order_key){0};
        source.offset = 0u;
    }
    source.chosen_count = posting_page_take_items(&scan, &cursor, ask->rows, scratch->wait_chosen);
    visit_waiting_page(&ctx, &source, ask->visit, ask->user);
}

static void append_waiting_head(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total) {
    posting_answer_lines_put_waiting_head(buf, total);
    answer_words_drafts_soon(buf, drafting_count_soon(ctx->facts.drafting, ctx->facts.content,
                                                      posting_view_utc(ctx->now_us)));
    posting_view_put_unseen(buf, &ctx->facts);
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    posting_view_pages pages = {.head = append_waiting_head, .rows = collect_waiting_rows};
    posting_view_note_waiting(&ctx->facts);
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    pages.total = count_listed(&ctx->facts);
    if (rows_looked(ctx->answer->call.ticket.conn)) {
        render_waiting_page(ctx, pages.total);
        return;
    }
    posting_view_render_pages(ctx, &pages);
}
