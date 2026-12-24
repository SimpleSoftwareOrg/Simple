#include <string.h>

#include "systems/posting/editorial/outgoing_fields/outgoing_fields.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static size_t image_name_bytes(const posts_entry *entry) {
    size_t count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : EDITORIAL_IMAGES_MAX;
    return count * EDITORIAL_IMAGE_NAME_BYTES;
}

static uint16_t shown_cuts(const posting_view_facts *facts, const posts_entry *entry) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    return drafting_shown_cuts(drafting_event_find(facts->drafting, entry->event_id), aim, entry->image_count,
                               entry->has_used_fields != 0 ? &entry->used_fields : NULL);
}

static void append_pub_step(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    const publications_record *rec = publications_by_id(facts->pubs, item->pub_id);
    if (rec == NULL || !pub_follow_is_unclear(facts->follow, rec)) return;
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, posting_view_pub_action_name(rec->state, rec->reason));
}

static void append_pub_address(posting_view_buf *buf, const publications_channel_view *item) {
    if (item->url.len == 0 || item->url.ptr == NULL) return;
    posting_view_buf_cstr(buf, " address=");
    posting_view_buf_plain(buf, item->url.ptr, item->url.len);
}

static void append_pub_row(posting_view_buf *buf, const posting_view_facts *facts,
                           const publications_channel_view *item) {
    posting_view_buf_cstr(buf, "pub ");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, item->revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, item->channel);
    posting_view_buf_cstr(buf, " state=");
    if (!posting_view_append_stopped(buf, facts, item->pub_id)) {
        posting_view_buf_cstr(buf, posting_view_pub_word(facts, item));
    }
    posting_view_put_seen(buf, facts, item);
    append_pub_step(buf, facts, item);
    posting_view_put_follow(buf, facts, item);
    append_pub_address(buf, item);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void append_show_pubs(const posting_view_ctx *ctx, posting_view_buf *buf, const posts_entry *entry) {
    size_t total = publications_by_post(ctx->facts.pubs, entry->post_id, ctx->scratch->pub_views,
                                        POSTING_VIEW_INLINE_MAX);
    size_t shown = total < POSTING_VIEW_INLINE_MAX ? total : POSTING_VIEW_INLINE_MAX;
    if (total == 0) { posting_view_buf_cstr(buf, "publications: none\n"); return; }
    posting_view_buf_cstr(buf, "publications:\n");
    for (size_t idx = 0; idx < shown; idx++) append_pub_row(buf, &ctx->facts, &ctx->scratch->pub_views[idx]);
    if (total > shown) {
        posting_view_buf_cstr(buf, "more_publications=");
        posting_view_buf_u64(buf, total - shown);
        posting_view_buf_raw(buf, "\n", 1u);
    }
}

static void append_show_head(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    posting_view_buf_cstr(buf, "post: ");
    posting_view_buf_hex(buf, entry->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "\nevent: ");
    posting_view_buf_hex(buf, entry->event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "\nchannel: ");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, "\nlang: ");
    posting_view_buf_plain(buf, entry->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_cstr(buf, "\nrevision: ");
    posting_view_buf_u64(buf, entry->revision);
    posting_view_buf_cstr(buf, "\nstate: ");
    if (missed == NULL) posting_view_put_post_state(buf, facts, entry);
    else posting_view_append_missed(buf, facts, missed);
    posting_view_buf_raw(buf, "\n", 1u);
    posting_view_put_lost_plan(buf, facts, entry);
    posting_view_put_refused(buf, facts, entry);
    posting_view_put_no_step(buf, "do: ", posting_view_no_step(facts, entry), "\n");
}

static bool is_taken_down(const posting_view_facts *facts, const posts_entry *entry) {
    const uint32_t count = publications_count(facts->pubs);
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || facts->follow == NULL) return false;
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (!pub_follow_left_of_post(record, entry)) continue;
        if (pub_follow_deletion_waits(facts->follow, record->pub_id, record->channel)) return true;
    }
    return false;
}

static void append_taken_down(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    if (!is_taken_down(facts, entry)) return;
    posting_view_buf_cstr(buf, "online: the post was withdrawn and its message is being taken down. What you approve now goes out as a new post.\n");
}

static void append_wanted_again(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const int64_t since_us = posting_facts_wanted_since_us(facts, entry->post_id);
    if (since_us == 0) return;
    posting_view_buf_cstr(buf, posting_facts_withdrawn_for(facts, entry->post_id) == EDITORIAL_FOLLOW_ALERT_PERSON ? "online: this post was withdrawn and"
                                                                                                               : "online: this post was to be taken down and");
    posting_view_buf_cstr(buf, " is wanted again since the text approved on ");
    approval_words_moment(buf, facts->content, posting_view_utc(since_us));
    posting_view_buf_cstr(buf, ". To take it down after all, call withdraw.\n");
}

static void append_show_fields(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    const outgoing_facts facts = {.content = ctx->facts.content, .rules = ctx->facts.rules};
    const outgoing_post post = {.event_id = entry->event_id, .text = posts_text_of(ctx->facts.posts, entry->post_id),
                                .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    outgoing_refusal refusal;
    if (!outgoing_fields_refused(&facts, &post, &refusal)) return;
    posting_view_buf_cstr(reply, "cannot be approved: ");
    posting_view_buf_cstr(reply, outgoing_fields_words(&refusal));
    posting_view_buf_cstr(reply, ".\n");
}

static void append_show_approval(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    static const posting_view_labels labels = {"needs: ", "\ndo: ", "\n", true};
    approval_words_post post = {.content = ctx->facts.content, .post_id = entry->post_id, .event_id = entry->event_id,
                                .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                .channel = entry->channel, .state = entry->state, .reason = entry->reason,
                                .next = posting_facts_next_change(&ctx->facts, entry)};
    if (posting_view_no_step(&ctx->facts, entry) != NULL) return;
    posting_view_put_need(reply, &ctx->facts, entry, &labels);
    posting_view_say_proposed(reply, ctx, entry);
    approval_words_show(reply, &post);
    append_taken_down(reply, &ctx->facts, entry);
    append_wanted_again(reply, &ctx->facts, entry);
}

static void append_show_pictures(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    posting_lines_pictures pictures = {.event_id = entry->event_id, .names = {entry->images, image_name_bytes(entry)},
                                       .channel = entry->channel};
    approval_words_bare(reply, ctx->facts.content, entry->post_id);
    approval_words_picture_stays(reply, ctx->facts.content, entry->post_id);
    answer_words_images(reply, entry->images, entry->image_count);
    posting_lines_append_images(reply, ctx->facts.content, &pictures);
    approval_words_picture_unknown(reply, ctx->facts.content, entry->post_id);
}

static void render_show_found(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    core_str_t text = posts_text_of(ctx->facts.posts, entry->post_id);
    uint32_t text_len = 0;
    size_t bounded = text.len <= EDITORIAL_TEXT_MAX ? text.len : EDITORIAL_TEXT_MAX;
    if (!posting_view_narrow_u32(bounded, &text_len)) return;
    (void)posting_view_emit_blob(ctx, (const unsigned char *)(text.ptr != NULL ? text.ptr : ""),
                                 text_len, ctx->scratch->blob_hash);
    append_show_head(reply, &ctx->facts, entry);
    append_show_fields(ctx, entry, reply);
    append_show_approval(ctx, entry, reply);
    posting_names_append_show(reply, &ctx->facts, entry);
    posting_view_put_blob_ref(reply, "text_blob", ctx->scratch->blob_hash, text_len);
    posting_view_buf_raw(reply, "\n", 1u);
    append_show_pictures(ctx, entry, reply);
    answer_words_cuts(reply, shown_cuts(&ctx->facts, entry));
    append_show_pubs(ctx, reply, entry);
    posting_view_put_written(reply, ctx, entry);
    posting_view_append_kept(reply, ctx, entry, (core_str_t){text.ptr, text_len});
    answer_words_text(reply, text, text_len);
    posting_view_send_text(ctx, (core_str_t){reply->data, reply->used}, 0);
}

void posting_view_render_show(const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    posting_view_buf reply = {.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
    if (entry == NULL) {
        posting_view_buf_cstr(&reply, posting_view_reason_text(POSTING_REASON_POST_NOT_FOUND));
        posting_view_buf_raw(&reply, "\n", 1u);
        posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 1u);
        return;
    }
    render_show_found(ctx, entry, &reply);
}
