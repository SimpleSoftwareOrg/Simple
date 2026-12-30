#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

_Static_assert(POSTING_ORDER_PAGE_MAX == ROWS_PAGE_ROWS + 1, "page buffer fits one rows page plus one");

static posting_pick_lists lists_of(const posting_view_facts *facts) {
    posting_view_order *order = facts->order;
    return (posting_pick_lists){.posts = facts->posts, .pubs = facts->pubs, .post_rank = order->post_rank, .pub_rank = order->pub_rank,
                                .post_waits = order->post_waits, .pages = &order->pages, .looked_at = &order->looked_at};
}

static void order_waiting(const posting_view_facts *facts, int64_t now_utc) {
    const post_known_books books = posting_facts_books(facts);
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        bool waits = facts->order->post_waits[idx] != POSTING_VIEW_GROUP_NONE;
        facts->order->post_rank[idx] = waits ? post_known_rank(&books, &facts->posts->entries[idx], now_utc) : POSTING_ORDER_HIDDEN;
    }
    for (uint32_t idx = 0; idx < PUBLICATIONS_CAP; idx++) {
        const posts_entry *entry = NULL;
        facts->order->pub_rank[idx] = POSTING_ORDER_HIDDEN;
        if (facts->order->pub_waits[idx] == POSTING_VIEW_GROUP_NONE) continue;
        entry = posts_find(facts->posts, facts->pubs->records[idx].post_id);
        facts->order->pub_rank[idx] = post_known_rank(&books, entry, now_utc);
    }
}

static int64_t planned_rank(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = post_known_own_pub(&books, entry);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || posting_view_own_pub_has_group(facts, entry)) return POSTING_ORDER_HIDDEN;
    if (rec == NULL || rec->state == EDITORIAL_PUB_DUE_STATE || posting_facts_leaves_again(facts, entry)) return entry->due_utc;
    return POSTING_ORDER_HIDDEN;
}

static int64_t rank_in_list(const posting_view_facts *facts, uint8_t list, uint32_t slot) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = &facts->posts->entries[slot];
    const uint8_t group = facts->order->post_waits[slot];
    if (list == POSTING_VIEW_LIST_NOT_SENT) {
        return group == POSTING_VIEW_GROUP_NOT_SENT ? post_known_rank(&books, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
    }
    if (list == POSTING_VIEW_LIST_PLANNED) return group == POSTING_VIEW_GROUP_NONE ? planned_rank(facts, entry) : POSTING_ORDER_HIDDEN;
    return group == POSTING_VIEW_GROUP_NOT_SENT ? POSTING_ORDER_HIDDEN : facts->order->post_rank[slot];
}

static const int64_t POSTING_ORDER_URGENT_SPAN = 2;

static int64_t lift_urgent_rank(const posting_left_index *left, const uint8_t *post_id, int64_t rank, uint8_t state) {
    const uint8_t word = rank == POSTING_ORDER_HIDDEN ? POSTING_COLUMNS_STATE_NONE : posting_left_word(left, post_id, state);
    if (word != POSTING_COLUMNS_STATE_NOT_SURE && word != POSTING_COLUMNS_STATE_NEEDS_HELP) return rank;
    return rank - POSTING_ORDER_URGENT_SPAN * POSTING_ORDER_ENDED;
}

static void lift_waiting_urgent(const posting_view_facts *facts, const posting_left_index *left) {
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

static void order_list(const posting_view_facts *facts, uint8_t list, const posting_left_index *left) {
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

static bool posting_view_waiting_append_batch(const posting_view_ctx *ctx, uint32_t count, posting_view_buf *buf, size_t *emitted) {
    for (uint32_t slot = 0u; slot < count; slot++) {
        if (!append_whole_wait_row(ctx, &ctx->facts.order->pages.keys[slot], buf)) return false;
        *emitted += 1u;
    }
    return count > 0u;
}

static size_t collect_waiting_rows(const void *raw_ctx, size_t offset, size_t cap, posting_view_buf *buf) {
    const posting_view_ctx *ctx = raw_ctx;
    const posting_pick_lists lists = lists_of(&ctx->facts);
    posting_order_key cursor = {0};
    size_t emitted = 0u;
    if (!posting_pick_skip(&lists, offset, &cursor)) return 0u;
    while (emitted < cap) {
        uint32_t batch = posting_pick_batch(cap - emitted);
        uint32_t count = posting_pick_fill(&lists, &cursor, batch);
        if (!posting_view_waiting_append_batch(ctx, count, buf, &emitted)) break;
        if (count < batch) break;
        cursor = ctx->facts.order->pages.keys[count - 1u];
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
        *row = (posting_page_dedup_row){.post_id = facts->posts->entries[slot].post_id, .slot = slot,
                                        .group = posting_groups_on_page(facts->order->post_waits[slot], facts->posts->entries[slot].state)};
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

_Static_assert(POSTING_PAGE_DEDUP_BYTES + POSTING_LEFT_WORK_BYTES <= POSTING_VIEW_LIST_CAP, "the index lies behind the table of doubles");
_Static_assert(POSTS_CAP + PUBLICATIONS_CAP < POSTING_PAGE_DEDUP_SLOTS, "every row has a slot");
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
    const uint8_t group = rec == NULL ? posting_groups_on_page(facts->order->post_waits[item->slot], entry->state) : facts->order->pub_waits[item->slot];
    *row = (posting_page_wait_row){.content = facts->content,
                                   .group = group,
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

static void render_waiting_page(const posting_view_ctx *ctx, size_t total) {
    const posting_pick_lists lists = lists_of(&ctx->facts);
    posting_page_wait_source source = {.chosen = ctx->scratch->wait_chosen, .offset = ctx->answer->revision, .total = total};
    posting_order_key cursor = {0};
    if (posting_pick_skip(&lists, source.offset, &cursor)) {
        uint32_t count = posting_pick_fill(&lists, &cursor, ROWS_PAGE_ROWS);
        if (count > 0u) memcpy(ctx->scratch->wait_chosen, ctx->facts.order->pages.keys, (size_t)count * sizeof(posting_order_key));
        source.chosen_count = count;
    }
    visit_waiting_page(ctx, &source, send_waiting_page, ctx);
}

static void dedup_waiting(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask, const posting_left_index *left) {
    const posting_page_dedup_table table = {.buf = ctx->scratch->list_buf, .ctx = &ctx->facts, .ops = &wait_dedup_ops,
                                            .post_rank = ctx->facts.order->post_rank, .pub_rank = ctx->facts.order->pub_rank};
    if (ctx->dedup_on == 0u) return;
    if (ask->with_left == 0u) posting_page_dedup_list(&table, ask->skip_post, ask->skip_ctx);
    else posting_page_dedup_list(&table, left->count > 0u ? posting_left_skip : NULL, left);
}

static uint32_t rows_with_left(uint32_t rows, uint32_t left_count) {
    const uint32_t most = left_count > POSTING_PAGE_LEFT_FIRST || rows >= ROWS_PAGE_ROWS ? rows : rows + left_count;
    return most < ROWS_PAGE_ROWS ? most : ROWS_PAGE_ROWS;
}

static size_t posting_view_prepare_waiting_list(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask,
                                                posting_left_index *left) {
    posting_view_note_waiting(&ctx->facts);
    if (ask->with_left != 0u) posting_left_init(ask->skip_ctx, ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES, left);
    order_list(&ctx->facts, ask->list, left);
    dedup_waiting(ctx, ask, left);
    return count_listed(&ctx->facts) + left->count;
}

__attribute__((noinline)) static void choose_waiting(const posting_view_ctx *ctx, const posting_view_waiting_ask *ask,
                                                     posting_page_wait_source *source) {
    const posting_pick_lists lists = lists_of(&ctx->facts);
    posting_left_index left = {0};
    posting_pick_target target = {.left = &left, .chosen = ctx->scratch->wait_chosen};
    target.total = posting_view_prepare_waiting_list(ctx, ask, &left);
    target.rows = rows_with_left(ask->rows, 0u);
    target.first_rows = rows_with_left(ask->rows, left.count);
    source->chosen_count = posting_pick_select(&lists, ask->after, &target);
    source->offset = target.offset;
    source->total = target.total;
}

bool posting_view_count_waiting(const posting_view_facts *facts, posting_view_scratch *scratch,
                                const posting_sheets_viewer *viewer, uint32_t *count) {
    posting_view_ctx ctx = {.dedup_on = 1u};
    const posting_view_waiting_ask ask = {.list = POSTING_VIEW_LIST_WAITING, .skip_ctx = viewer, .with_left = 1u};
    posting_left_index left = {0};
    size_t total;
    if (facts == NULL || scratch == NULL || viewer == NULL || count == NULL) return false;
    if (viewer->goes.content == NULL || !posting_facts_all_present(facts)) return false;
    ctx.facts = *facts;
    ctx.scratch = scratch;
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
    total = posting_view_prepare_waiting_list(&ctx, &ask, &left);
    return core_narrow_u32(total, count);
}

void posting_view_visit_waiting(const posting_view_facts *facts, posting_view_scratch *scratch, const posting_view_waiting_ask *ask) {
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * CORE_MICROS_PER_SECOND,
                            .dedup_on = ask->list == POSTING_VIEW_LIST_WAITING ? 1u : 0u};
    posting_page_wait_source source = {.chosen = scratch->wait_chosen};
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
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

static uint8_t scan_waiting_rights(const posting_view_ctx *ctx, size_t offset, size_t cap) {
    const posting_pick_lists lists = lists_of(&ctx->facts);
    posting_order_key cursor = {0};
    size_t left = cap;
    uint8_t missing = 0u;
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    if (!posting_pick_skip(&lists, offset, &cursor)) return 0u;
    while (left > 0u) {
        const uint32_t batch = posting_pick_batch(left);
        const uint32_t count = posting_pick_fill(&lists, &cursor, batch);
        for (uint32_t slot = 0u; slot < count && !list.overflow; slot++) {
            missing |= posting_view_wait_scan_row(ctx, &ctx->facts.order->pages.keys[slot], &list);
        }
        if (count < batch || list.overflow) break;
        cursor = ctx->facts.order->pages.keys[count - 1u];
        left -= count;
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
    if (!core_narrow_u32(list.used, &list_len)) return;
    if (!posting_reply_pages_emit_blob(ctx->reply_io, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash)) return;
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
