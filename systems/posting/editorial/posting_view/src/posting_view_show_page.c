#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

_Static_assert((int)PUB_MARKS_WORD_STORED == (int)POSTING_PAGE_WORD_STORED &&
               (int)PUB_MARKS_WORD_WITHDRAWN == (int)POSTING_PAGE_WORD_WITHDRAWN &&
               (int)PUB_MARKS_WORD_GONE_CHANNEL == (int)POSTING_PAGE_WORD_GONE_CHANNEL &&
               (int)PUB_MARKS_WORD_GONE_SERVICE == (int)POSTING_PAGE_WORD_GONE_SERVICE &&
               (int)PUB_MARKS_WORD_TYPED_UNSEEN == (int)POSTING_PAGE_WORD_TYPED_UNSEEN, "word kinds match");

static void show_note_channel(const posting_view_facts *facts, const posts_entry *entry, posting_page_show_input *input) {
    const publications_channel *pub_chan = publications_channel_of(facts->pubs, entry->channel);
    if (pub_chan == NULL || pub_chan->enabled == 0u) input->pub_disabled = 1u;
    if (facts->alerts == NULL) return;
    if (posting_alerts_stop_of(facts->alerts, entry->channel) != NULL ||
        posting_stops_pause_left_s(&facts->alerts->stops, entry->channel, facts->now_utc) > 0u) {
        input->pub_stopped = 1u;
    }
}

static void show_note_cur_pub(const posting_view_facts *facts, const publications_record *cur_pub, posting_page_show_input *input) {
    const post_known_books books = posting_facts_books(facts);
    const pub_marks_books mark_books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    size_t cur_slot = (size_t)(cur_pub - facts->pubs->records);
    input->base.group = 0u;
    input->pub_state = cur_pub->state;
    input->base.wait_reason = cur_pub->reason;
    input->pub_word_kind = pub_marks_gone_word_kind(&mark_books, cur_pub);
    if (!post_known_pub_stopped(&books, cur_pub->pub_id, facts->now_utc) || cur_slot >= PUBLICATIONS_CAP) return;
    input->base.group = facts->order->pub_waits[cur_slot];
    if (input->base.group != POSTING_VIEW_GROUP_DISABLED && input->switched_off == 0u) input->pub_stopped = 1u;
}

static void show_scan_pubs(const posting_view_facts *facts, const posts_entry *entry,
                           const publications_record *cur_pub, posting_page_show_input *input) {
    const post_known_books books = posting_facts_books(facts);
    size_t post_slot = (size_t)(entry - facts->posts->entries);
    bool sent = entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
    input->base.group = post_slot < POSTS_CAP ? posting_groups_on_page(facts->order->post_waits[post_slot], entry->state) : 0u;
    input->pub_state = 0u;
    show_note_channel(facts, entry, input);
    if (post_known_missed_of(&books, entry) != NULL) {
        input->base.group = POSTING_VIEW_GROUP_MISSED;
        return;
    }
    if (posting_view_is_old_version(facts, entry)) {
        input->pub_word_kind = POSTING_PAGE_WORD_OLD_CHANGE;
        return;
    }
    if (sent && cur_pub != NULL) show_note_cur_pub(facts, cur_pub, input);
}

static void show_fill_event(const posting_view_facts *facts, const posts_entry *entry, posting_page_show_input *input) {
    static const rules_zone_set utc_zone = {0};
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    const drafting_event *draft = drafting_event_find(facts->drafting, entry->event_id);
    rules_local_time local;
    int32_t day = 0;
    const rules_zone_set *zone = facts->rules->zone_set != 0u ? &facts->rules->zone : &utc_zone;
    if (event != NULL && event->has_core != 0u) {
        input->has_event = 1u;
        input->base.event_start_utc = event->start_utc;
        input->event_end_utc = event->end_utc;
        if (rules_utc_to_local(zone, event->start_utc, &local) &&
            rules_day_from_ymd((int32_t)local.year, local.month, local.day, &day)) {
            input->has_day = 1u;
            input->day = day;
        }
    }
    if (draft != NULL && draft->has_tickets != 0u) input->ticket_count = draft->tickets_count;
}

static posting_page_ticket show_ticket_of(const calendar_ticket_row *row) {
    const size_t en_len = row->en_len <= sizeof row->name_en ? row->en_len : sizeof row->name_en;
    const size_t bg_len = row->bg_len <= sizeof row->name_bg ? row->bg_len : sizeof row->name_bg;
    return (posting_page_ticket){.name_en = {row->name_en, en_len}, .name_bg = {row->name_bg, bg_len},
                                 .price = row->price, .per_couple = row->per_couple};
}

static void show_put_tickets(const posting_view_ctx *ctx, posting_page_show_input *input) {
    const drafting_event *draft = drafting_event_find(ctx->facts.drafting, ctx->scratch->show_event_id);
    posting_page_ticket *tickets = ctx->show_work->tickets;
    for (uint32_t index = 0u; index < POSTING_PAGE_TICKETS_MAX; index++) {
        const bool is_there = draft != NULL && index < draft->tickets_count && index < CALENDAR_TICKETS_MAX;
        tickets[index] = is_there ? show_ticket_of(&draft->tickets[index]) : (posting_page_ticket){0};
    }
    input->tickets = tickets;
}

static uint8_t show_place_word(const pub_marks_books *books, const publications_channel_view *item,
                               const publications_record *rec) {
    uint8_t kind = pub_marks_pub_word_kind(books, item);
    return kind == PUB_MARKS_WORD_STORED ? pub_marks_gone_word_kind(books, rec) : kind;
}

static void show_get_place(const void *raw, uint32_t index, posting_page_show_place *place) {
    const posting_view_ctx *ctx = raw;
    const posting_view_facts *facts = &ctx->facts;
    const post_known_books books = posting_facts_books(facts);
    const pub_marks_books mark_books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const publications_channel_view *pub_view = &ctx->scratch->pub_views[index];
    const publications_record *rec = publications_by_id(facts->pubs, pub_view->pub_id);
    size_t slot = rec != NULL ? (size_t)(rec - facts->pubs->records) : PUBLICATIONS_CAP;
    bool stopped = post_known_pub_stopped(&books, pub_view->pub_id, facts->now_utc);
    *place = (posting_page_show_place){.channel_name = post_names_channel(facts->drafting, pub_view->channel),
                                       .address = pub_view->url,
                                       .since = rec != NULL ? posting_view_utc(rec->changed_us) : 0,
                                       .version = pub_view->revision,
                                       .channel = pub_view->channel,
                                       .group = stopped && slot < PUBLICATIONS_CAP ? facts->order->pub_waits[slot] : 0u,
                                       .pub_state = pub_view->state, .wait_reason = rec != NULL ? rec->reason : 0u,
                                       .word_kind = stopped ? 0u : show_place_word(&mark_books, pub_view, rec)};
    memcpy(place->pub_id, pub_view->pub_id, EDITORIAL_ID_BYTES);
}

static void show_put_pub_and_due(const posting_view_ctx *ctx, const posts_entry *entry,
                                 const publications_record *cur_pub, posting_page_show_input *input) {
    const posting_view_facts *facts = &ctx->facts;
    size_t total = publications_by_post(facts->pubs, entry->post_id, ctx->scratch->pub_views, POSTING_VIEW_INLINE_MAX);
    uint32_t total_u32 = 0u;
    uint32_t shown = 0u;
    (void)posting_view_narrow_u32(total, &total_u32);
    (void)posting_view_narrow_u32(total < POSTING_VIEW_INLINE_MAX ? total : POSTING_VIEW_INLINE_MAX, &shown);
    input->place_count = shown;
    input->place_total = total_u32 >= shown ? total_u32 : shown;
    posting_view_put_due(ctx, entry, cur_pub, &input->base);
    if (cur_pub == NULL) return;
    input->base.has_pub_id = 1u;
    memcpy(input->base.pub_id, cur_pub->pub_id, EDITORIAL_ID_BYTES);
}

static void show_gather_input(const posting_view_ctx *ctx, const posts_entry *entry,
                              uint8_t deed_kind, posting_page_show_input *input) {
    const posting_view_facts *facts = &ctx->facts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *cur_pub = posting_view_facts_pub_id(entry, pub_id) ? publications_by_id(facts->pubs, pub_id) : NULL;
    lost_words_step list_step = posting_facts_list_step(facts, entry);
    if (list_step.todo != NULL && posting_answer_lines_is_deny_do(core_str_from_cstr(list_step.todo))) list_step.todo = NULL;
    uint8_t off = facts->alerts != NULL && posting_alerts_switched_off(facts->alerts, entry->channel) ? 1u : 0u;
    *input = (posting_page_show_input){
        .base = {.content = facts->content, .base_offset_s = facts->rules->zone_set != 0 ? facts->rules->zone.std_offset_s : 0},
        .list_action = list_step.action, .list_todo = list_step.todo,
        .revision = entry->revision, .raw_image_count = entry->image_count, .post_state = entry->state,
        .deed_kind = deed_kind, .switched_off = off};
    memcpy(input->base.item_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(ctx->scratch->show_event_id, entry->event_id, EDITORIAL_ID_BYTES);
    posting_view_fill_wait_entry(ctx, entry, &input->base);
    input->base.plan = posting_facts_proposal_of(facts, &ctx->scratch->plan_room, ctx->now_us, entry);
    show_put_pub_and_due(ctx, entry, cur_pub, input);
    show_scan_pubs(facts, entry, cur_pub, input);
    show_fill_event(facts, entry, input);
}

static void show_page_visit(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_show_fn visit,
                            const void *user) {
    const posting_view_show_cbs cbs = {.get_place = show_get_place, .visit = visit, .user = user};
    posting_view_buf sheet = {.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX,
                              .parts = &ctx->scratch->wait_parts};
    posting_page_show_input *input = ctx->show_input;
    uint8_t deed_kind = APPROVAL_WORDS_NOT_ASKED;
    *input = (posting_page_show_input){0};
    posting_view_fill_show_sheet(ctx, entry, &sheet, &deed_kind);
    show_gather_input(ctx, entry, deed_kind, input);
    show_put_tickets(ctx, input);
    posting_view_visit_show_page(ctx, &sheet, input, &cbs);
}

static void show_page_send(const posting_page_show_source *source, const void *user) {
    const posting_view_ctx *ctx = user;
    const rows_reply reply = {.fill_data = posting_page_fill_show, .subject = source, .table = &posting_columns_show_table};
    posting_view_send_reply(ctx->reply_io, &reply);
}

void posting_view_render_show_page(const posting_view_ctx *ctx, const posts_entry *entry) {
    show_page_visit(ctx, entry, show_page_send, ctx);
}

bool posting_view_visit_show(const posting_view_facts *facts, void *room, const posting_view_show_ask *ask) {
    posting_view_scratch *scratch = room;
    posting_view_show_scratch *area = room;
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .show_work = &area->work,
                            .show_input = &area->show_input,
                            .show_prices = area->show_prices, .now_us = facts->now_utc * 1000000};
    const posts_entry *entry = posts_find(facts->posts, ask->post_id);
    if (entry == NULL) return false;
    ctx.facts.order = &scratch->order;
    ctx.facts.approve_ask = &scratch->approve_ask;
    ctx.look_apart = 1u;
    scratch->look_room = (text_look_out){0};
    posting_approve_reset(&scratch->approve_ask);
    show_page_visit(&ctx, entry, ask->visit, ask->user);
    return true;
}
