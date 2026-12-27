#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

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
    if (rec->state == EDITORIAL_PUB_LIVE_STATE) {
        if (resolve_case_seen_not_found(facts->follow, facts->alerts, rec->pub_id, rec->channel)) return POSTING_VIEW_GROUP_WAITS;
        return posting_view_held_group(facts, rec);
    }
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

static uint8_t group_of_late(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_facts_own_pub(facts, entry) != NULL ? POSTING_VIEW_GROUP_NONE : POSTING_VIEW_GROUP_BEGUN;
}

static bool own_pub_has_group(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec = posting_facts_own_pub(facts, entry);
    return rec != NULL && facts->order->pub_waits[rec - facts->pubs->records] != POSTING_VIEW_GROUP_NONE;
}

static uint8_t group_of_unscheduled(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_waits_for_its_day(facts, entry)) return POSTING_VIEW_GROUP_QUIET;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE || posting_facts_own_pub(facts, entry) != NULL) return POSTING_VIEW_GROUP_NONE;
    return posting_view_is_lost_plan(facts, entry) ? POSTING_VIEW_GROUP_LOST : POSTING_VIEW_GROUP_NO_TIME;
}

static uint8_t group_of_approved(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_is_held_back(facts, entry) && !posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_HELD_BACK;
    if (post_is_held(facts, entry)) return POSTING_VIEW_GROUP_HELD;
    if (posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_NOWHERE;
    return group_of_unscheduled(facts, entry);
}

static uint8_t group_of_post(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t group;
    if (posting_rows_too_late(facts, entry)) return group_of_late(facts, entry);
    if (posting_rows_closed(facts, entry, NULL)) return POSTING_VIEW_GROUP_NONE;
    if (posting_view_is_missed_post(facts, entry)) return begun_or(facts, entry, POSTING_VIEW_GROUP_MISSED);
    if (entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE) return group_of_text(facts, entry);
    group = group_of_approved(facts, entry);
    if (group != POSTING_VIEW_GROUP_NONE) return group;
    if (!own_pub_has_group(facts, entry) && posting_facts_not_sent(facts, entry)) return POSTING_VIEW_GROUP_NOT_SENT;
    return POSTING_VIEW_GROUP_NONE;
}

void posting_view_note_waiting(const posting_view_facts *facts) {
    posting_answer_lines_note_told(facts->alerts, facts->posts, facts->order->post_told);
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        facts->order->pub_waits[idx] = group_of_pub(facts, &facts->pubs->records[idx]);
    }
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &facts->posts->entries[idx];
        bool used = entry->state >= EDITORIAL_POST_DRAFT && entry->state <= EDITORIAL_POST_SCHEDULED_STATE;
        facts->order->post_waits[idx] = used ? group_of_post(facts, entry) : POSTING_VIEW_GROUP_NONE;
    }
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

static int64_t planned_rank(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *rec = posting_facts_own_pub(facts, entry);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || own_pub_has_group(facts, entry)) return POSTING_ORDER_HIDDEN;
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

static uint8_t posting_view_wait_scan_row(const posting_view_ctx *ctx, const posting_order_key *item,
                                          posting_view_buf *buf) {
    posting_when_plan plan = {0};
    posting_view_buf row = {.data = buf->data + buf->used, .cap = buf->cap - buf->used, .parts = &ctx->scratch->wait_parts};
    ctx->scratch->wait_parts = (posting_parts){0};
    if (item->kind == POSTING_VIEW_ROW_POST) {
        plan = posting_facts_proposal_of(&ctx->facts, &ctx->scratch->plan_room, ctx->now_us, &ctx->facts.posts->entries[item->slot]);
    }
    posting_view_fill_wait_row(&ctx->facts, item, &plan, &row);
    if (row.overflow) {
        buf->overflow = true;
        return 0u;
    }
    buf->used += row.used;
    return posting_view_rights_wait_item(ctx, item, &row);
}

static bool append_whole_wait_row(const posting_view_ctx *ctx, const posting_order_key *item, posting_view_buf *buf) {
    size_t mark = buf->used;
    posting_when_plan plan = {0};
    if (item->kind == POSTING_VIEW_ROW_POST) {
        plan = posting_facts_proposal_of(&ctx->facts, &ctx->scratch->plan_room, ctx->now_us, &ctx->facts.posts->entries[item->slot]);
    }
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

static size_t collect_waiting_rows(const void *raw_ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    const posting_view_ctx *ctx = raw_ctx;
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
    if (entry->state != EDITORIAL_POST_DRAFT && ctx->scratch->judge_room.gate.approval.approve_again == 0u) return false;
    if (after->post.will.kind == APPROVAL_WORDS_NOT_ASKED || after->post.will.kind == APPROVAL_WORDS_CANNOT) return false;
    if (!approval_words_sheet_hash(&after->post, &ctx->scratch->judge_room.gate.approval, hash)) return false;
    return approval_words_sheet_why(&after->post, &ctx->scratch->judge_room.gate.approval, hash) == POSTING_REASON_OK;
}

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
    row->refuse_found = &ctx->scratch->judge_room.gate.approval;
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
    if (item->kind == POSTING_VIEW_ROW_POST) row->plan = posting_facts_proposal_of(facts, &ctx->scratch->plan_room, ctx->now_us, entry);
    if (rec != NULL) row->wait_reason = rec->reason;
    if (entry != NULL) posting_view_fill_wait_entry(ctx, entry, row);
    else if (rec != NULL) row->channel = rec->channel;
    posting_view_put_due(ctx, entry, rec, row);
    fill_wait_number(item, rec, row);
    posting_view_fill_wait_row(facts, item, &row->plan, text_buf);
    row->step_is_general = posting_answer_lines_is_deny_do(posting_view_buf_part_of(text_buf, POSTING_PART_DO)) ? 1u : 0u;
    gather_wait_refuse(ctx, item, entry, row);
}

static void visit_waiting_page(const posting_view_ctx *ctx, posting_page_wait_source *source,
                               posting_view_waiting_fn visit, const void *user) {
    posting_page_room room = {
        .row_text = ctx->scratch->wait_text, .row_text_cap = sizeof ctx->scratch->wait_text,
        .channel = ctx->scratch->wait_channel, .channel_cap = sizeof ctx->scratch->wait_channel,
        .beginning = ctx->scratch->wait_beginning, .beginning_cap = sizeof ctx->scratch->wait_beginning,
        .moment = ctx->scratch->wait_moment, .moment_cap = sizeof ctx->scratch->wait_moment,
        .lang = ctx->scratch->wait_lang, .picture = &ctx->scratch->wait_picture, .parts = &ctx->scratch->wait_parts};
    source->ctx = ctx;
    source->room = &room;
    source->gather = gather_wait_row;
    visit(source, user);
}

static void send_waiting_page(const posting_page_wait_source *source, const void *user) {
    const posting_view_ctx *ctx = user;
    const rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = source, .table = &posting_columns_waiting_table};
    posting_view_send_reply(ctx->reply_io, &reply);
}

static uint32_t take_waiting(const posting_view_facts *facts, posting_order_key *cursor, uint32_t rows_wanted, posting_order_key *chosen) {
    const uint32_t most = rows_wanted < ROWS_PAGE_ROWS ? rows_wanted : ROWS_PAGE_ROWS;
    uint32_t count = 0u;
    while (count < most && next_waiting(facts, cursor)) {
        chosen[count] = *cursor;
        count += 1u;
    }
    return count;
}

static void render_waiting_page(const posting_view_ctx *ctx, size_t total) {
    posting_page_wait_source source = {.chosen = ctx->scratch->wait_chosen, .offset = ctx->answer->revision, .total = total};
    posting_order_key cursor = {0};
    for (size_t step = 0; step < source.offset && next_waiting(&ctx->facts, &cursor); step++) continue;
    source.chosen_count = take_waiting(&ctx->facts, &cursor, ROWS_PAGE_ROWS, ctx->scratch->wait_chosen);
    visit_waiting_page(ctx, &source, send_waiting_page, ctx);
}

static uint32_t skip_waiting(const posting_view_facts *facts, const uint8_t *after, posting_order_key *cursor) {
    uint32_t before = 0u;
    while (after != NULL && next_waiting(facts, cursor)) {
        before += 1u;
        if (memcmp(cursor->item_id, after, EDITORIAL_ID_BYTES) == 0) return before;
    }
    *cursor = (posting_order_key){0};
    return 0u;
}

void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch, const posting_view_waiting_ask *ask) {
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * 1000000};
    posting_page_wait_source source = {.chosen = scratch->wait_chosen};
    posting_order_key cursor = {0};
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
    posting_view_note_waiting(&ctx.facts);
    order_list(&ctx.facts, ask->list);
    source.total = count_listed(&ctx.facts);
    source.offset = skip_waiting(&ctx.facts, ask->after, &cursor);
    if (source.offset >= source.total) {
        cursor = (posting_order_key){0};
        source.offset = 0u;
    }
    source.chosen_count = take_waiting(&ctx.facts, &cursor, ask->rows, scratch->wait_chosen);
    visit_waiting_page(&ctx, &source, ask->visit, ask->user);
}

static void append_waiting_head(posting_view_buf *buf, const void *raw_ctx, size_t total) {
    const posting_view_ctx *ctx = raw_ctx;
    posting_answer_lines_put_waiting_head(buf, total);
    answer_words_drafts_soon(buf, drafting_count_soon(ctx->facts.drafting, ctx->facts.content,
                                                      posting_view_utc(ctx->now_us)));
    posting_facts_put_unseen(buf, &ctx->facts);
}

static uint8_t scan_waiting_rights(const posting_view_ctx *ctx, size_t offset, size_t cap) {
    posting_order_key cursor = {0};
    size_t emitted = 0u;
    uint8_t missing = 0u;
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    for (size_t step = 0u; emitted < cap && next_waiting(&ctx->facts, &cursor); step++) {
        if (step < offset) continue;
        missing |= posting_view_wait_scan_row(ctx, &cursor, &list);
        if (list.overflow) break;
        emitted += 1u;
    }
    return missing;
}

static void put_waiting_blob_head(const posting_view_ctx *ctx, const posting_reply_pages_spec *pages,
                                  posting_view_buf *reply, uint32_t list_len) {
    append_waiting_head(reply, ctx, pages->total);
    posting_lines_put_blob_ref(reply, "list_blob", ctx->scratch->blob_hash, list_len);
}

static void render_waiting_blob_with_rights(const posting_view_ctx *ctx, const posting_reply_pages_spec *pages,
                                            size_t limit, uint8_t missing) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint32_t list_len = 0u;
    size_t listed = collect_waiting_rows(ctx, pages->offset, POSTING_REPLY_PAGES_BLOB_ROWS_MAX, &list);
    size_t shown;
    if (!posting_view_narrow_u32(list.used, &list_len)) return;
    (void)posting_reply_pages_emit_blob(ctx->reply_io, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    put_waiting_blob_head(ctx, pages, &reply, list_len);
    if (pages->offset + listed < pages->total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    reply.cap = POSTING_VIEW_REPLY_MAX - POSTING_REPLY_PAGES_MORE_ROOM - posting_rights_note(missing).len;
    shown = collect_waiting_rows(ctx, pages->offset, limit, &reply);
    reply.cap = POSTING_VIEW_REPLY_MAX;
    reply.overflow = false;
    posting_view_put_more(&reply, pages->total - pages->offset - shown, pages->offset + shown);
    posting_view_append_rights(ctx, &reply, missing);
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, 0u);
}

static void render_waiting_with_rights(const posting_view_ctx *ctx, const posting_reply_pages_spec *pages, uint8_t missing) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    size_t limit = pages->limit == 0u || pages->limit > POSTING_REPLY_PAGES_INLINE_MAX ? POSTING_REPLY_PAGES_INLINE_MAX : pages->limit;
    size_t reserve = posting_rights_note(missing).len;
    size_t shown;
    append_waiting_head(&reply, ctx, pages->total);
    if (pages->offset > 0u && pages->offset >= pages->total) posting_view_put_past_end(&reply, pages->offset, pages->total);
    reply.cap = POSTING_VIEW_REPLY_MAX - reserve;
    shown = collect_waiting_rows(ctx, pages->offset, limit, &reply);
    reply.cap = POSTING_VIEW_REPLY_MAX;
    reply.overflow = false;
    if (pages->offset < pages->total && pages->offset + shown < pages->total) {
        render_waiting_blob_with_rights(ctx, pages, limit, missing);
        return;
    }
    posting_view_append_rights(ctx, &reply, missing);
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, 0u);
}

static void send_waiting_list(const posting_view_ctx *ctx, const posting_reply_pages_spec *pages) {
    posting_reply_buffers buffers = {
        .list_buf = ctx->scratch->list_buf, .list_cap = POSTING_VIEW_LIST_CAP,
        .reply_buf = ctx->scratch->reply_buf, .reply_cap = POSTING_VIEW_REPLY_MAX,
        .blob_hash = ctx->scratch->blob_hash,
    };
    uint8_t missing = scan_waiting_rights(ctx, pages->offset, POSTING_REPLY_PAGES_BLOB_ROWS_MAX);
    if (missing != 0u) {
        render_waiting_with_rights(ctx, pages, missing);
        return;
    }
    posting_reply_pages_render(ctx->reply_io, &buffers, pages);
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    posting_reply_pages_spec pages = {
        .ctx = ctx, .head = append_waiting_head, .rows = collect_waiting_rows,
        .offset = ctx->answer->revision, .limit = ctx->answer->count,
    };
    posting_view_note_waiting(&ctx->facts);
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    pages.total = count_listed(&ctx->facts);
    if (rows_looked(ctx->answer->call.ticket.conn)) {
        render_waiting_page(ctx, pages.total);
        return;
    }
    send_waiting_list(ctx, &pages);
}
