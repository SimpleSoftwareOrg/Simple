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

static int64_t lift_urgent_rank(const posting_view_left_index *left, const uint8_t *post_id, int64_t rank, uint8_t state) {
    const uint8_t word = rank == POSTING_ORDER_HIDDEN ? POSTING_COLUMNS_STATE_NONE : posting_view_left_word(left, post_id, state);
    if (word != POSTING_COLUMNS_STATE_NOT_SURE && word != POSTING_COLUMNS_STATE_NEEDS_HELP) return rank;
    return rank - 2 * POSTING_ORDER_ENDED;
}

static void lift_waiting_urgent(const posting_view_facts *facts, const posting_view_left_index *left) {
    posting_view_order *order = facts->order;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        const uint8_t state = posting_page_state_of_group(order->post_waits[slot], 0u);
        order->post_rank[slot] = lift_urgent_rank(left, facts->posts->entries[slot].post_id, order->post_rank[slot], state);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        const uint8_t state = posting_page_state_of_group(order->pub_waits[slot], rec->reason);
        order->pub_rank[slot] = lift_urgent_rank(left, rec->post_id, order->pub_rank[slot], state);
    }
}

static void order_list(const posting_view_facts *facts, uint8_t list, const posting_view_left_index *left) {
    order_waiting(facts, facts->now_utc);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) facts->order->post_rank[slot] = rank_in_list(facts, list, slot);
    if (list == POSTING_VIEW_LIST_WAITING) {
        lift_waiting_urgent(facts, left);
        return;
    }
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) facts->order->pub_rank[slot] = POSTING_ORDER_HIDDEN;
}

static size_t count_listed(const posting_view_facts *facts) {
    return posting_answer_lines_count_ranked(facts->order->post_rank, POSTS_CAP, facts->order->pub_rank, PUBLICATIONS_CAP);
}

_Static_assert(POSTING_ORDER_PAGE_MAX == ROWS_PAGE_ROWS + 1, "page buffer fits one rows page plus one");

typedef struct posting_view_waiting_pass {
    const uint8_t *after;
    posting_order_key *match;
    posting_order_page *page;
    const posting_order_key *before_of;
    const posting_view_left_index *left;
    uint32_t before;
    uint32_t reserved;
} posting_view_waiting_pass;

static bool posting_view_waiting_post_key(const posting_view_facts *facts, uint32_t slot, posting_order_key *key) {
    const posts_entry *entry = &facts->posts->entries[slot];
    const int64_t rank = facts->order->post_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = posting_view_wait_stamp(entry), .slot = slot,
                               .kind = POSTING_VIEW_ROW_POST, .active = 1u};
    memcpy(key->item_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (facts->order->post_waits[slot] != POSTING_VIEW_GROUP_HELD) return true;
    key->kind = POSTING_VIEW_ROW_HELD;
    return posting_view_facts_pub_id(entry, key->item_id);
}

static bool posting_view_waiting_pub_key(const posting_view_facts *facts, uint32_t slot, posting_order_key *key) {
    const publications_record *rec = &facts->pubs->records[slot];
    const int64_t rank = facts->order->pub_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = rec->changed_us, .slot = slot,
                               .kind = POSTING_VIEW_ROW_PUB, .active = 1u};
    memcpy(key->item_id, rec->pub_id, EDITORIAL_ID_BYTES);
    return true;
}

static void posting_view_waiting_note_key(const posting_order_key *cand, posting_view_waiting_pass *pass) {
    if (pass->page != NULL) posting_order_page_offer(pass->page, cand);
    if (pass->before_of != NULL && posting_order_before(cand, pass->before_of)) pass->before += 1u;
    if (pass->after == NULL || memcmp(cand->item_id, pass->after, EDITORIAL_ID_BYTES) != 0) return;
    if (pass->match->active == 0u || posting_order_before(cand, pass->match)) *pass->match = *cand;
}

static void posting_view_waiting_scan_all(const posting_view_facts *facts, posting_view_waiting_pass *pass) {
    posting_order_key cand;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (posting_view_waiting_post_key(facts, slot, &cand)) posting_view_waiting_note_key(&cand, pass);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (posting_view_waiting_pub_key(facts, slot, &cand)) posting_view_waiting_note_key(&cand, pass);
    }
    facts->order->looked_at += POSTS_CAP + PUBLICATIONS_CAP;
    if (pass->left == NULL || pass->left->count == 0u) return;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (posting_view_left_key(pass->left, slot, &cand)) posting_view_waiting_note_key(&cand, pass);
    }
    facts->order->looked_at += POSTING_CONTENT_POSTS_CAP;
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

static uint32_t posting_view_waiting_fill_page(const posting_view_facts *facts, const posting_order_key *cursor, uint32_t wanted) {
    posting_order_page *page = &facts->order->page_state;
    posting_view_waiting_pass pass;
    if (!posting_order_page_init(page, facts->order->page_keys, wanted, cursor)) return 0u;
    pass = (posting_view_waiting_pass){.page = page};
    posting_view_waiting_scan_all(facts, &pass);
    return page->count;
}

static uint32_t posting_view_waiting_batch(size_t left) {
    uint32_t batch = 0u;
    while (batch < left && batch < POSTING_ORDER_PAGE_MAX) batch++;
    return batch;
}

static bool posting_view_waiting_skip_offset(const posting_view_facts *facts, size_t offset, posting_order_key *cursor) {
    size_t skipped = 0u;
    while (skipped < offset) {
        uint32_t batch = posting_view_waiting_batch(offset - skipped);
        uint32_t count = posting_view_waiting_fill_page(facts, cursor, batch);
        if (count == 0u) return false;
        *cursor = facts->order->page_keys[count - 1u];
        skipped += count;
        if (count < batch) return skipped >= offset;
    }
    return true;
}

static bool posting_view_waiting_append_batch(const posting_view_ctx *ctx, uint32_t count, posting_view_buf *buf, size_t *emitted) {
    for (uint32_t slot = 0u; slot < count; slot++) {
        if (!append_whole_wait_row(ctx, &ctx->facts.order->page_keys[slot], buf)) return false;
        *emitted += 1u;
    }
    return count > 0u;
}

static size_t collect_waiting_rows(const void *raw_ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    const posting_view_ctx *ctx = raw_ctx;
    posting_order_key cursor = {0};
    size_t emitted = 0u;
    if (!posting_view_waiting_skip_offset(&ctx->facts, offset, &cursor)) return 0u;
    while (emitted < cap) {
        uint32_t batch = posting_view_waiting_batch(cap - emitted);
        uint32_t count = posting_view_waiting_fill_page(&ctx->facts, &cursor, batch);
        if (!posting_view_waiting_append_batch(ctx, count, buf, &emitted)) break;
        if (count < batch) break;
        cursor = ctx->facts.order->page_keys[count - 1u];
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

static uint8_t channel_of_wait(const void *raw, const posting_order_key *item) {
    const posting_view_ctx *ctx = raw;
    const posts_entry *entry;
    if (item->kind != POSTING_VIEW_ROW_PUB) return ctx->facts.posts->entries[item->slot].channel;
    entry = posts_find(ctx->facts.posts, ctx->facts.pubs->records[item->slot].post_id);
    return entry != NULL ? entry->channel : ctx->facts.pubs->records[item->slot].channel;
}

static void visit_waiting_page(const posting_view_ctx *ctx, posting_page_wait_source *source,
                               posting_view_waiting_fn visit, const void *user) {
    posting_page_room room;
    posting_view_wait_room(ctx->scratch, &room);
    source->ctx = ctx;
    source->room = &room;
    source->gather = gather_wait_row;
    source->channel_of = channel_of_wait;
    visit(source, user);
}

static void send_waiting_page(const posting_page_wait_source *source, const void *user) {
    const posting_view_ctx *ctx = user;
    const rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = source, .table = &posting_columns_waiting_table};
    posting_view_send_reply(ctx->reply_io, &reply);
}

typedef struct posting_view_waiting_out {
    const posting_view_left_index *left;
    posting_order_key *chosen;
    size_t offset;
    size_t total;
    uint32_t rows;
    uint32_t first_rows;
} posting_view_waiting_out;

static void posting_view_waiting_copy_keys(posting_order_key *dest, const posting_order_page *page) {
    if (page->count > 0u) memcpy(dest, page->items, (size_t)page->count * sizeof(posting_order_key));
}

static uint32_t posting_view_waiting_finish_after(const posting_view_facts *facts, const posting_order_key *match,
                                                  const posting_order_page *first_page, posting_view_waiting_out *target) {
    posting_order_page *next_page = &facts->order->page_state;
    posting_view_waiting_pass pass;
    if (!posting_order_page_init(next_page, facts->order->page_keys, target->rows, match)) return 0u;
    pass = (posting_view_waiting_pass){.page = next_page, .before_of = match, .left = target->left};
    posting_view_waiting_scan_all(facts, &pass);
    if (pass.before + 1u >= target->total) {
        posting_view_waiting_copy_keys(target->chosen, first_page);
        return first_page->count;
    }
    target->offset = pass.before + 1u;
    posting_view_waiting_copy_keys(target->chosen, next_page);
    return next_page->count;
}

static uint32_t posting_view_waiting_select(const posting_view_facts *facts, const uint8_t *after, posting_view_waiting_out *target) {
    posting_order_page *first_page = &facts->order->first_state;
    posting_order_key *match = &facts->order->match_key;
    posting_view_waiting_pass pass;
    *match = (posting_order_key){0};
    if (!posting_order_page_init(first_page, facts->order->first_keys, target->first_rows, NULL)) return 0u;
    pass = (posting_view_waiting_pass){.after = after, .match = match, .page = first_page, .left = target->left};
    posting_view_waiting_scan_all(facts, &pass);
    if (match->active != 0u) return posting_view_waiting_finish_after(facts, match, first_page, target);
    posting_view_waiting_copy_keys(target->chosen, first_page);
    return first_page->count;
}

static void render_waiting_page(const posting_view_ctx *ctx, size_t total) {
    posting_page_wait_source source = {.chosen = ctx->scratch->wait_chosen, .offset = ctx->answer->revision, .total = total};
    posting_order_key cursor = {0};
    if (posting_view_waiting_skip_offset(&ctx->facts, source.offset, &cursor)) {
        uint32_t count = posting_view_waiting_fill_page(&ctx->facts, &cursor, ROWS_PAGE_ROWS);
        if (count > 0u) memcpy(ctx->scratch->wait_chosen, ctx->facts.order->page_keys, (size_t)count * sizeof(posting_order_key));
        source.chosen_count = count;
    }
    visit_waiting_page(ctx, &source, send_waiting_page, ctx);
}

static void dedup_waiting(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask, const posting_view_left_index *left) {
    const posting_page_dedup_table table = {.buf = ctx->scratch->list_buf, .ctx = &ctx->facts, .ops = &wait_dedup_ops,
                                            .post_rank = ctx->facts.order->post_rank, .pub_rank = ctx->facts.order->pub_rank};
    if (ctx->dedup_on == 0u) return;
    if (ask->with_left == 0u) posting_page_dedup_list(&table, ask->skip_post, ask->skip_ctx);
    else posting_page_dedup_list(&table, left->count > 0u ? posting_view_left_skip : NULL, left);
}

static uint32_t rows_with_left(uint32_t rows, uint32_t left_count) {
    const uint32_t most = left_count > POSTING_PAGE_LEFT_FIRST || rows >= ROWS_PAGE_ROWS ? rows : rows + left_count;
    return most < ROWS_PAGE_ROWS ? most : ROWS_PAGE_ROWS;
}

__attribute__((noinline)) static void choose_waiting(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask, posting_page_wait_source *source) {
    posting_view_left_index left = {0};
    posting_view_waiting_out target = {.left = &left, .chosen = ctx->scratch->wait_chosen};
    if (ask->with_left != 0u) posting_view_left_init(ask->skip_ctx, ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES, &left);
    order_list(&ctx->facts, ask->list, &left);
    dedup_waiting(ctx, ask, &left);
    target.total = count_listed(&ctx->facts) + left.count;
    target.rows = rows_with_left(ask->rows, 0u);
    target.first_rows = rows_with_left(ask->rows, left.count);
    source->chosen_count = posting_view_waiting_select(&ctx->facts, ask->after, &target);
    source->offset = target.offset;
    source->total = target.total;
}

void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch, const posting_view_waiting_ask *ask) {
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * 1000000,
                            .dedup_on = ask->list == POSTING_VIEW_LIST_WAITING ? 1u : 0u};
    posting_page_wait_source source = {.chosen = scratch->wait_chosen};
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
    posting_view_note_waiting(&ctx.facts);
    choose_waiting(&ctx, ask, &source);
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
    pages.total = count_listed(&ctx->facts);
    if (rows_looked(ctx->answer->call.ticket.conn)) {
        render_waiting_page(ctx, pages.total);
        return;
    }
    posting_reply_pages_render(ctx->reply_io, &buffers, &pages);
}
