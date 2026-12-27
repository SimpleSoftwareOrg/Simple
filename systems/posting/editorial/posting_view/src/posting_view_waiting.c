#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

static bool is_urgent_group(uint8_t group, uint8_t wait_reason) {
    const uint8_t state = posting_page_state_of_group(group, wait_reason);
    return state == POSTING_COLUMNS_STATE_NOT_SURE || state == POSTING_COLUMNS_STATE_NEEDS_HELP;
}

static int64_t lift_urgent_rank(int64_t rank, uint8_t group, uint8_t wait_reason) {
    if (rank == POSTING_ORDER_HIDDEN || !is_urgent_group(group, wait_reason)) return rank;
    return rank - 2 * POSTING_ORDER_ENDED;
}

static void lift_waiting_urgent(const posting_view_facts *facts) {
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        facts->order->post_rank[slot] = lift_urgent_rank(facts->order->post_rank[slot], facts->order->post_waits[slot], 0u);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        facts->order->pub_rank[slot] = lift_urgent_rank(facts->order->pub_rank[slot], facts->order->pub_waits[slot],
                                                        facts->pubs->records[slot].reason);
    }
}

static void order_list(const posting_view_facts *facts, uint8_t list) {
    order_waiting(facts, facts->now_utc);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) facts->order->post_rank[slot] = rank_in_list(facts, list, slot);
    if (list == POSTING_VIEW_LIST_WAITING) {
        lift_waiting_urgent(facts);
        return;
    }
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) facts->order->pub_rank[slot] = POSTING_ORDER_HIDDEN;
}

size_t posting_view_count_listed(const posting_view_facts *facts) {
    return posting_answer_lines_count_ranked(facts->order->post_rank, POSTS_CAP, facts->order->pub_rank, PUBLICATIONS_CAP);
}

uint32_t posting_view_count_urgent(const posting_view_facts *facts) {
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (facts->order->post_rank[slot] < -POSTING_ORDER_ENDED) count += 1u;
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (facts->order->pub_rank[slot] < -POSTING_ORDER_ENDED) count += 1u;
    }
    return count;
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
    facts->order->looked_at += POSTS_CAP + PUBLICATIONS_CAP;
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
    const posting_view_ctx *ctx = user;
    const rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = source, .table = &posting_columns_waiting_table};
    posting_view_send_reply(ctx->reply_io, &reply);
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

void posting_view_dedup_waiting(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask) {
    const posting_page_dedup_table table = {.buf = ctx->scratch->list_buf, .ctx = &ctx->facts, .ops = &wait_dedup_ops,
                                            .post_rank = ctx->facts.order->post_rank, .pub_rank = ctx->facts.order->pub_rank};
    const bool has_left = ctx->left != NULL && ctx->left->count > 0u;
    posting_page_dedup_skip_fn skip = ask->with_left != 0u ? (has_left ? posting_view_left_skip : NULL) : ask->skip_post;
    const void *skip_ctx = ask->with_left != 0u ? (const void *)ctx : ask->skip_ctx;
    posting_page_dedup_list(&table, skip, skip_ctx);
}

static bool next_visit_cb(const void *raw, posting_order_key *cursor) {
    const posting_view_ctx *ctx = raw;
    posting_order_key best = {0};
    if (ctx->left == NULL || ctx->left->count == 0u || ctx->left->waiting_count > 0u) {
        scan_waiting_posts(&ctx->facts, cursor, &best);
        scan_waiting_pubs(&ctx->facts, cursor, &best);
    }
    posting_view_left_consider(ctx->left, cursor, ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES, &best);
    if (best.active == 0u) return false;
    *cursor = best;
    return true;
}

void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch, const posting_view_waiting_ask *ask) {
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * 1000000,
                            .dedup_on = ask->list == POSTING_VIEW_LIST_WAITING ? 1u : 0u};
    const posting_page_cursor scan = {.ctx = &ctx, .next = next_visit_cb};
    posting_page_wait_source source = {.chosen = scratch->wait_chosen};
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
    posting_view_note_waiting(&ctx.facts);
    order_list(&ctx.facts, ask->list);
    posting_view_left_pick_page(&ctx, ask, &scan, &source);
    visit_waiting_page(&ctx, &source, ask->visit, ask->user);
}

static void append_waiting_head(posting_view_buf *buf, const void *raw_ctx, size_t total) {
    const posting_view_ctx *ctx = raw_ctx;
    posting_answer_lines_put_waiting_head(buf, total);
    answer_words_drafts_soon(buf, drafting_count_soon(ctx->facts.drafting, ctx->facts.content,
                                                      posting_view_utc(ctx->now_us)));
    posting_facts_put_unseen(buf, &ctx->facts);
}

void posting_view_render_waiting(const posting_view_ctx *ctx) {
    posting_reply_buffers buffers = {
        .list_buf = ctx->scratch->list_buf, .list_cap = POSTING_VIEW_LIST_CAP,
        .reply_buf = ctx->scratch->reply_buf, .reply_cap = POSTING_VIEW_REPLY_MAX,
        .blob_hash = ctx->scratch->blob_hash,
    };
    posting_reply_pages_spec pages = {
        .ctx = ctx, .head = append_waiting_head, .rows = collect_waiting_rows,
        .offset = ctx->answer->revision, .limit = ctx->answer->count,
    };
    posting_view_note_waiting(&ctx->facts);
    order_waiting(&ctx->facts, posting_view_utc(ctx->now_us));
    pages.total = posting_view_count_listed(&ctx->facts);
    if (rows_looked(ctx->answer->call.ticket.conn)) {
        render_waiting_page(ctx, pages.total);
        return;
    }
    posting_reply_pages_render(ctx->reply_io, &buffers, &pages);
}
