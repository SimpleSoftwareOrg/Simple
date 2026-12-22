#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static void append_images(posting_view_buf *buf, const posts_entry *entry) {
    uint8_t count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : EDITORIAL_IMAGES_MAX;
    posting_view_buf_cstr(buf, "images: ");
    if (count == 0) { posting_view_buf_cstr(buf, "none\n"); return; }
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = entry->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t len = 0;
        while (len < EDITORIAL_IMAGE_NAME_BYTES && slot[len] != '\0') len += 1u;
        if (idx > 0) posting_view_buf_raw(buf, ",", 1u);
        posting_view_buf_plain(buf, slot, len);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static size_t image_name_bytes(const posts_entry *entry) {
    size_t count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : EDITORIAL_IMAGES_MAX;
    return count * EDITORIAL_IMAGE_NAME_BYTES;
}

static const char *cut_reason_of(uint16_t bit) {
    if (bit < 7u) return " (over byte bound)";
    return bit == 7u ? " (over item or name bound)" : " (over limit or invalid url/variant)";
}

static uint16_t effective_cut_mask(const posting_view_facts *facts, const posts_entry *entry) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event = drafting_event_find(facts->drafting, entry->event_id);
    uint16_t mask;
    uint16_t used = entry->used_fields;
    uint16_t out = 0u;
    uint32_t masked;
    if (event == NULL) return 0u;
    mask = drafting_has_field_lengths(event) ? drafting_event_cut_mask(event) : drafting_cut_mask_for_lang(event, entry->lang);
    if (entry->has_used_fields == 0) {
        if (!drafting_has_field_lengths(event)) return mask;
        used = drafting_used_fields(event, aim, entry->image_count);
    }
    masked = (uint32_t)mask & (uint32_t)used;
    memcpy(&out, &masked, sizeof out);
    return out;
}

static void append_cuts(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    static const char *const names[9] = {
        "djs", "description_en", "description_bg", "short_description_en",
        "short_description_bg", "dress_code", "dress_code_bg", "tickets", "images"};
    uint16_t mask = effective_cut_mask(facts, entry);
    bool first = true;
    posting_view_buf_cstr(buf, "cut: ");
    if (mask == 0) { posting_view_buf_cstr(buf, "none\n"); return; }
    for (uint16_t bit = 0; bit < 9u; bit++) {
        if (((mask >> bit) & 1u) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, ", ");
        posting_view_buf_cstr(buf, names[bit]);
        posting_view_buf_cstr(buf, cut_reason_of(bit));
        first = false;
    }
    posting_view_buf_raw(buf, "\n", 1u);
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
    posting_view_buf_cstr(buf, " confirmed=");
    posting_view_buf_u64(buf, item->confirmed);
    posting_view_put_follow(buf, facts, item);
    if (item->url.len > 0 && item->url.ptr != NULL) {
        posting_view_buf_cstr(buf, " address=");
        posting_view_buf_plain(buf, item->url.ptr, item->url.len);
    }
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
}

static char show_text_byte(char stored) {
    unsigned char byte = (unsigned char)stored;
    if (byte == 0x0Au) return stored;
    if (byte < 0x20u || byte == 0x7Fu) return ' ';
    return stored;
}

static void append_show_text(posting_view_buf *buf, core_str_t text, uint32_t text_len) {
    if (text_len == 0 || text.ptr == NULL) {
        posting_view_buf_cstr(buf, "text: none\n");
        return;
    }
    posting_view_buf_cstr(buf, "text:\n");
    for (uint32_t idx = 0; idx < text_len; idx++) {
        char shown = show_text_byte(text.ptr[idx]);
        posting_view_buf_raw(buf, &shown, 1u);
    }
}

static void append_show_approval(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    approval_words_post post = {.content = ctx->facts.content, .post_id = entry->post_id, .event_id = entry->event_id,
                                .event_start_utc = entry->event_start_utc, .revision = entry->revision,
                                .channel = entry->channel, .state = entry->state, .reason = entry->reason};
    approval_words_show(reply, &post);
}

static void append_show_pictures(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    posting_lines_pictures pictures = {.event_id = entry->event_id, .names = {entry->images, image_name_bytes(entry)},
                                       .channel = entry->channel};
    append_images(reply, entry);
    posting_lines_append_images(reply, ctx->facts.content, &pictures);
}

static void render_show_found(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply) {
    core_str_t text = posts_text_of(ctx->facts.posts, entry->post_id);
    uint32_t text_len = 0;
    size_t bounded = text.len <= EDITORIAL_TEXT_MAX ? text.len : EDITORIAL_TEXT_MAX;
    if (!posting_view_narrow_u32(bounded, &text_len)) return;
    (void)posting_view_emit_blob(ctx, (const unsigned char *)(text.ptr != NULL ? text.ptr : ""),
                                 text_len, ctx->scratch->blob_hash);
    append_show_head(reply, &ctx->facts, entry);
    append_show_approval(ctx, entry, reply);
    posting_names_append_show(reply, &ctx->facts, entry);
    posting_view_put_blob_ref(reply, "text_blob", ctx->scratch->blob_hash, text_len);
    posting_view_buf_raw(reply, "\n", 1u);
    append_show_pictures(ctx, entry, reply);
    append_cuts(reply, &ctx->facts, entry);
    append_show_pubs(ctx, reply, entry);
    append_show_text(reply, text, text_len);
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
