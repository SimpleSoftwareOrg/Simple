#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static bool say_changed_setup(posting_view_buf *buf, const posting_view_ctx *ctx, const unsigned char *line, size_t len) {
    static const char refused[] = " 0 54";
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf words = {.data = buf->data + buf->used, .cap = buf->cap - buf->used};
    if (len != 32u + sizeof refused - 1u || memcmp(line + 32u, refused, sizeof refused - 1u) != 0) return false;
    if (!posting_fields_parse_hex((core_str_t){(const char *)line, 32u}, post_id, sizeof post_id)) return false;
    posting_view_buf_plain(&words, (const char *)line, 32u);
    posting_view_buf_cstr(&words, " refused: ");
    if (!approval_words_on_its_own(&words, ctx->facts.content, post_id)) return false;
    buf->used += words.used;
    buf->overflow = buf->overflow || words.overflow;
    return true;
}

static void say_nowhere(posting_view_buf *buf, const posting_view_ctx *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(ctx->facts.posts, post_id);
    approval_words_post post = {.content = ctx->facts.content, .post_id = post_id};
    if (entry != NULL) post.channel = entry->channel;
    approval_words_put_nowhere_note(buf, &post);
}

static void format_period_lines(posting_view_buf *buf, const posting_view_ctx *ctx) {
    ev_bytes tail = ctx->tail;
    uint32_t approved = answer_words_approved(tail, ctx->scratch->approved_ids[0]);
    uint32_t own = 0u;
    size_t start = 0;
    for (size_t idx = 0; tail.bytes != NULL && idx < tail.len; idx++) {
        if (tail.bytes[idx] != '\n') continue;
        if (!say_changed_setup(buf, ctx, tail.bytes + start, idx - start)) answer_words_period_line(buf, tail.bytes + start, idx - start);
        if (idx - start >= 36u && tail.bytes[start + 33u] == '1') {
            if (own < approved) posting_view_say_approved(buf, ctx, own, approved);
            if (own < approved) say_nowhere(buf, ctx, ctx->scratch->approved_ids[own]);
            posting_view_buf_raw(buf, "\n", 1u);
            own += 1u;
        }
        start = idx + 1u;
    }
}

static bool put_period_list(const posting_view_ctx *ctx, posting_view_buf *reply) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    uint32_t list_len = 0;
    format_period_lines(&list, ctx);
    if (!posting_view_narrow_u32(list.used, &list_len)) return false;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    posting_view_put_blob_ref(reply, "list_blob", ctx->scratch->blob_hash, list_len);
    posting_view_buf_raw(reply, "\n", 1u);
    return true;
}

void posting_view_render_period(const posting_view_ctx *ctx) {
    size_t total = (size_t)ctx->answer->count + (size_t)ctx->answer->refused_count;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t is_error = ctx->answer->outcome == POSTING_OUTCOME_OK ? 0u : 1u;
    size_t head;
    answer_words_period_head(&reply, ctx->answer);
    head = reply.used;
    if (total <= POSTING_VIEW_INLINE_MAX) format_period_lines(&reply, ctx);
    if (total > POSTING_VIEW_INLINE_MAX || reply.overflow) {
        reply.used = head;
        reply.overflow = false;
        if (!put_period_list(ctx, &reply)) return;
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, is_error);
}

static void put_answer_words(posting_view_buf *buf, const posting_view_ctx *ctx) {
    if (ctx->tail.len == 0u || ctx->tail.bytes == NULL) return;
    posting_view_buf_plain(buf, (const char *)ctx->tail.bytes, ctx->tail.len);
    posting_view_buf_raw(buf, "\n", 1u);
}

static approval_words_post answered_post(const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    approval_words_post post = {.content = ctx->facts.content, .post_id = ctx->answer->post_id};
    if (entry == NULL) return post;
    post.channel = entry->channel;
    post.state = entry->state;
    post.next = posting_facts_next_change(&ctx->facts, entry);
    return post;
}

static void render_schedule(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const approval_words_post post = answered_post(ctx);
    approval_words_put_nowhere(buf, &post);
    put_answer_words(buf, ctx);
    if (posting_view_say_scheduled(buf, ctx)) return;
    answer_words_scheduled(buf, ctx->answer);
}

static void render_decision(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const approval_words_post post = answered_post(ctx);
    const bool is_approved = ctx->answer->action == POSTING_TOOL_APPROVE;
    if (is_approved) approval_words_put_nowhere(buf, &post);
    answer_words_decided(buf, ctx->answer);
    memcpy(ctx->scratch->approved_ids[0], ctx->answer->post_id, EDITORIAL_ID_BYTES);
    if (is_approved) {
        approval_words_approved_for(buf, &post);
        posting_view_say_approved(buf, ctx, 0u, 1u);
    }
    posting_view_buf_raw(buf, "\n", 1u);
    put_answer_words(buf, ctx);
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) {
        reply = (posting_view_buf){.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
        answer_words_edited(&reply, ctx->answer, ctx->tail);
        posting_view_put_replaced(&reply, ctx);
    } else if (action == POSTING_TOOL_SCHEDULE) {
        render_schedule(&reply, ctx);
    } else if (action == POSTING_TOOL_RESOLVE) {
        put_answer_words(&reply, ctx);
    } else if (action == POSTING_TOOL_CLEAR) {
        answer_words_cleared(&reply, ctx->answer);
    } else {
        render_decision(&reply, ctx);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
