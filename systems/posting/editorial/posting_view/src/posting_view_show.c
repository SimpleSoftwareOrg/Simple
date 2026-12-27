#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/week_words/week_words.h"

static uint16_t shown_cuts(const posting_view_facts *facts, const posts_entry *entry) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    return drafting_shown_cuts(drafting_event_find(facts->drafting, entry->event_id), aim, entry->image_count,
                               entry->has_used_fields != 0 ? &entry->used_fields : NULL);
}

static void append_pub_step(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    const publications_record *rec = publications_by_id(facts->pubs, item->pub_id);
    if (rec != NULL && pub_follow_is_unclear(facts->follow, rec)) {
        posting_view_buf_cstr(buf, " action=");
        posting_view_buf_cstr(buf, posting_view_pub_action_name(rec->state, rec->reason));
        posting_answer_lines_put_lost_pub(buf, rec->due_utc == 0, rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE, false);
        return;
    }
    if (rec != NULL && rec->state == EDITORIAL_PUB_LIVE_STATE &&
        resolve_case_seen_not_found(facts->follow, facts->alerts, rec->pub_id, rec->channel)) {
        posting_view_buf_cstr(buf, " action=resolve");
        posting_answer_lines_put_seen_not_found(buf, true, false);
    }
}

static void append_pub_row(posting_view_buf *buf, const posting_view_facts *facts,
                           const publications_channel_view *item) {
    const pub_marks_books books = {.marks = facts->marks, .follow = facts->follow, .pubs = facts->pubs};
    const posting_answer_lines_pub_row row = {.pub_id = item->pub_id, .revision = item->revision, .channel = item->channel};
    posting_answer_lines_put_pub_prefix(buf, &row);
    if (!posting_view_append_stopped(buf, facts, item->pub_id)) {
        posting_view_buf_cstr(buf, pub_marks_pub_word(&books, item));
    }
    posting_facts_put_seen(buf, facts, item);
    append_pub_step(buf, facts, item);
    posting_facts_put_follow(buf, facts, item);
    posting_lines_put_address(buf, item->url);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void append_show_pubs(const posting_view_ctx *ctx, posting_view_buf *buf, const posts_entry *entry) {
    size_t total = publications_by_post(ctx->facts.pubs, entry->post_id, ctx->scratch->pub_views,
                                        POSTING_VIEW_INLINE_MAX);
    size_t shown = total < POSTING_VIEW_INLINE_MAX ? total : POSTING_VIEW_INLINE_MAX;
    if (total == 0) { posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "publications: ", "none"); posting_lines_put_row_end(buf); return; }
    posting_view_buf_part(buf, POSTING_PART_OTHER, "publications:");
    posting_view_buf_raw(buf, "\n", 1u);
    for (size_t idx = 0; idx < shown; idx++) append_pub_row(buf, &ctx->facts, &ctx->scratch->pub_views[idx]);
    posting_answer_lines_put_more_pubs(buf, total, shown);
}

bool posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id, const char *lead) {
    const week_words_ask ask = {.post_id = post_id, .now_utc = facts->now_utc, .lead = lead};
    return facts->alerts != NULL && week_words_put(buf, &facts->alerts->week, &ask);
}

static void append_show_notes(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_view_put_lost_plan(buf, facts, entry);
    posting_view_put_refused(buf, facts, entry);
    if (posting_view_put_week(buf, facts, entry->post_id, "week: ")) posting_view_buf_raw(buf, "\n", 1u);
}

static void append_show_head(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_view_facts *facts = &ctx->facts;
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    posting_answer_lines_put_show_head(buf, entry);
    if (missed == NULL) posting_view_put_post_state(buf, facts, entry);
    else posting_view_append_missed(buf, facts, missed);
    posting_lines_put_row_end(buf);
    if (missed == NULL && ctx->for_page == 0u) posting_facts_stands(buf, facts, entry, STANDS_NOW_SHOW);
    append_show_notes(buf, facts, entry);
    posting_view_put_no_step(buf, "do: ", posting_view_no_step(facts, entry), "\n");
}

static void append_wanted_again(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_answer_lines_put_wanted_again(buf, facts->content, posting_facts_wanted_since_us(facts, entry->post_id),
                                          posting_facts_withdrawn_for(facts, entry->post_id));
}

static void put_approval(const posting_view_ctx *ctx, const posts_entry *entry, const approval_words_post *post,
                         posting_view_buf *reply) {
    const core_str_t text = posts_text_of(ctx->facts.posts, entry->post_id);
    if (ctx->look_apart != 0u) approval_words_show_apart(reply, post, text, &ctx->scratch->look_room);
    else approval_words_show_look(reply, post, text, &ctx->scratch->look_room);
}

static void append_show_approval(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    static const posting_view_labels labels = {"needs: ", "\ndo: ", "\n", true};
    const posting_ask_outlook *after;
    if (posting_view_no_step(&ctx->facts, entry) != NULL) return;
    after = posting_view_after_approve(ctx, entry);
    posting_view_put_need(reply, &ctx->facts, entry, &labels);
    posting_view_say_proposed(reply, ctx, entry, after);
    put_approval(ctx, entry, &after->post, reply);
    posting_page_put_taken_down(reply, &after->post);
    append_wanted_again(reply, &ctx->facts, entry);
}

static void append_show_pictures(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    posting_lines_pictures pictures = {.event_id = entry->event_id,
                                       .names = {entry->images, posting_lines_image_name_bytes(entry->image_count)},
                                       .channel = entry->channel};
    approval_words_bare(reply, ctx->facts.content, entry->post_id);
    approval_words_picture_stays(reply, ctx->facts.content, entry->post_id);
    answer_words_images(reply, entry->images, entry->image_count);
    posting_lines_append_images(reply, ctx->facts.content, &pictures);
    approval_words_picture_unknown(reply, ctx->facts.content, entry->post_id);
}

static void emit_show_hash(const posting_view_ctx *ctx, const unsigned char *bytes, uint32_t text_len) {
    if (ctx->out != NULL) (void)posting_reply_pages_emit_blob(ctx->reply_io, bytes, text_len, ctx->scratch->blob_hash);
    else (void)sha256_of(bytes, text_len, ctx->scratch->blob_hash);
}

static void append_show_tail(const posting_view_ctx *ctx, const posts_entry *entry,
                             posting_view_buf *reply, core_str_t text) {
    uint32_t text_len = 0;
    if (!posting_view_narrow_u32(text.len, &text_len)) return;
    posting_names_append_show(reply, &ctx->facts, entry);
    posting_lines_put_blob_ref(reply, "text_blob", ctx->scratch->blob_hash, text_len);
    posting_lines_put_row_end(reply);
    append_show_pictures(ctx, entry, reply);
    answer_words_cuts(reply, shown_cuts(&ctx->facts, entry));
    append_show_pubs(ctx, reply, entry);
    posting_answer_lines_put_written(reply, ctx->facts.content, entry);
    posting_view_append_kept(reply, ctx, entry, text);
    answer_words_text(reply, text, text_len);
}

void posting_view_render_show_found(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    core_str_t text = posts_text_of(ctx->facts.posts, entry->post_id);
    uint32_t text_len = 0;
    size_t bounded = text.len <= EDITORIAL_TEXT_MAX ? text.len : EDITORIAL_TEXT_MAX;
    if (!posting_view_narrow_u32(bounded, &text_len)) return;
    emit_show_hash(ctx, (const unsigned char *)(text.ptr != NULL ? text.ptr : ""), text_len);
    append_show_head(reply, ctx, entry);
    append_show_approval(ctx, entry, reply);
    append_show_tail(ctx, entry, reply, (core_str_t){text.ptr, text_len});
    if (ctx->out != NULL) {
        posting_view_append_rights(ctx, reply, posting_view_rights_show(ctx, entry, reply));
        posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply->data, reply->used}, 0);
    }
}

bool posting_view_show_sheet(const posting_view_facts *facts, posting_view_scratch *scratch,
                             const uint8_t post_id[EDITORIAL_ID_BYTES], posting_view_buf *reply) {
    const posts_entry *entry = posts_find(facts->posts, post_id);
    posting_view_ctx ctx = {.facts = *facts, .scratch = scratch, .now_us = facts->now_utc * 1000000};
    if (entry == NULL) return false;
    ctx.facts.approve_ask = &scratch->approve_ask;
    posting_approve_reset(&scratch->approve_ask);
    posting_view_render_show_found(&ctx, entry, reply);
    return true;
}

void posting_view_fill_show_sheet(const posting_view_ctx *ctx, const posts_entry *entry,
                                 posting_view_buf *sheet, uint8_t *deed_kind) {
    posting_view_ctx sheet_ctx = *ctx;
    sheet_ctx.out = NULL;
    sheet_ctx.for_page = 1u;
    ctx->scratch->wait_parts = (posting_parts){0};
    posting_view_note_waiting(&ctx->facts);
    posting_view_render_show_found(&sheet_ctx, entry, sheet);
    if (posting_view_no_step(&ctx->facts, entry) == NULL) {
        *deed_kind = ctx->scratch->judge_room.after.post.will.kind;
    }
}

void posting_view_visit_show_page(const posting_view_ctx *ctx, posting_view_buf *sheet,
                                  const posting_page_show_input *input, const posting_view_show_cbs *cbs) {
    posting_view_scratch *scratch = ctx->scratch;
    posting_page_show_room room = {
        .wait = {.row_text = scratch->wait_text, .row_text_cap = sizeof scratch->wait_text,
                 .channel = scratch->wait_channel, .channel_cap = sizeof scratch->wait_channel,
                 .beginning = scratch->wait_beginning, .beginning_cap = sizeof scratch->wait_beginning,
                 .moment = scratch->wait_moment, .moment_cap = sizeof scratch->wait_moment,
                 .lang = scratch->wait_lang, .picture = &scratch->wait_picture, .parts = &scratch->wait_parts},
        .place_ctx = ctx, .get_place = cbs->get_place, .get_ticket = cbs->get_ticket,
        .prices = ctx->show_prices, .prices_cap = POSTING_PAGE_PRICES_MAX,
        .ticket = scratch->show_ticket, .ticket_cap = sizeof scratch->show_ticket,
        .pic_addr = scratch->show_pic_addr[0], .pic_addr_cap = sizeof scratch->show_pic_addr[0],
        .place_chan = scratch->show_place_chan[0], .place_chan_cap = sizeof scratch->show_place_chan[0],
        .work = ctx->show_work};
    posting_page_show_source src = {.input = input, .sheet = sheet, .room = &room};
    cbs->visit(&src, cbs->user);
}

void posting_view_render_show(const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    posting_view_buf reply = {.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
    if (entry == NULL) {
        posting_view_buf_cstr(&reply, posting_view_reason_text(POSTING_REASON_POST_NOT_FOUND));
        posting_view_buf_raw(&reply, "\n", 1u);
        posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, 1u);
        return;
    }
    if (rows_looked(ctx->answer->call.ticket.conn)) {
        posting_view_render_show_page(ctx, entry);
        return;
    }
    posting_view_render_show_found(ctx, entry, &reply);
}
