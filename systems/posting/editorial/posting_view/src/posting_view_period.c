#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"

static void say_nowhere(posting_view_buf *buf, const posting_view_ctx *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(ctx->facts.posts, post_id);
    approval_words_post post = {.content = ctx->facts.content, .post_id = post_id};
    if (entry != NULL) post.channel = entry->channel;
    approval_words_put_nowhere_note(buf, &post);
}

static void say_own(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved) {
    posting_view_say_approved(buf, ctx, own, approved);
    say_nowhere(buf, ctx, ctx->scratch->approved_ids[own]);
}

static bool say_new_place(posting_view_buf *buf, const posting_view_ctx *ctx, const unsigned char *line, size_t len) {
    static const char refused[] = " 0 57";
    const size_t head = 32u + sizeof refused - 1u;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_lines_moved moved;
    const posts_entry *entry;
    if (len <= head + 1u || memcmp(line + 32u, refused, sizeof refused - 1u) != 0 || line[head] != ' ') return false;
    if (!posting_fields_parse_hex((core_str_t){(const char *)line, 32u}, post_id, sizeof post_id)) return false;
    if (!posting_lines_read_moved((core_str_t){(const char *)line + head + 1u, len - head - 1u}, &moved)) return false;
    entry = posts_find(ctx->facts.posts, post_id);
    posting_view_buf_plain(buf, (const char *)line, 32u);
    posting_view_buf_cstr(buf, " refused: ");
    posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_PLACE_CHANGED));
    posting_lines_put_moved(buf, &moved, entry == NULL ? (core_str_t){NULL, 0} : drafting_channel_name(ctx->facts.drafting, entry->channel));
    posting_view_buf_raw(buf, "\n", 1u);
    return true;
}

static void say_shown_day(posting_view_buf *buf, ev_bytes tail, size_t start, size_t end) {
    posting_when_moment shown;
    int32_t day = 0;
    if (!posting_lines_is_moved_line(tail, start, end - start)) return;
    for (size_t idx = start + 37u; idx < end; idx++) day = day * 10 + (tail.bytes[idx] - '0');
    if (day == 0) return;
    shown = schedule_choice_day(day);
    posting_view_buf_cstr(buf, ", and its sheet said ");
    posting_when_put_day(buf, &shown);
}

static void format_period_line(posting_view_buf *buf, const posting_view_ctx *ctx, const unsigned char *line, size_t len) {
    if (!posting_page_say_changed_setup(buf, ctx->facts.content, line, len) && !say_new_place(buf, ctx, line, len)) {
        answer_words_period_line(buf, line, len);
    }
}

static void format_period_lines(posting_view_buf *buf, const posting_view_ctx *ctx, bool moved) {
    ev_bytes tail = ctx->tail;
    const uint32_t approved = answer_words_approved(tail, ctx->scratch->approved_ids[0]);
    uint32_t own = 0u;
    size_t start = 0;
    for (size_t idx = 0; tail.bytes != NULL && idx < tail.len; idx++) {
        const bool is_approved = idx - start >= 36u && tail.bytes[start + 33u] == '1';
        if (tail.bytes[idx] != '\n') continue;
        if (posting_lines_is_moved_line(tail, start, idx - start) == moved) {
            format_period_line(buf, ctx, tail.bytes + start, idx - start);
            if (is_approved && own < approved) say_own(buf, ctx, own, approved);
            say_shown_day(buf, tail, start, idx);
            if (is_approved) posting_view_buf_raw(buf, "\n", 1u);
        }
        if (is_approved) own += 1u;
        start = idx + 1u;
    }
}

static void put_period_lines(posting_view_buf *buf, const posting_view_ctx *ctx) {
    format_period_lines(buf, ctx, true);
    format_period_lines(buf, ctx, false);
}

static bool put_period_list(const posting_view_ctx *ctx, posting_view_buf *reply) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    uint32_t list_len = 0;
    put_period_lines(&list, ctx);
    if (!posting_view_narrow_u32(list.used, &list_len)) return false;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    posting_lines_put_blob_ref(reply, "list_blob", ctx->scratch->blob_hash, list_len);
    posting_view_buf_raw(reply, "\n", 1u);
    return true;
}

void posting_view_render_period(const posting_view_ctx *ctx) {
    size_t total = (size_t)ctx->answer->count + (size_t)ctx->answer->refused_count;
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t is_error = ctx->answer->outcome == POSTING_OUTCOME_OK ? 0u : 1u;
    size_t head;
    answer_words_period_head(&reply, ctx->answer);
    if (ctx->answer->refused_count != 0) posting_view_say_waiting(&reply, ctx);
    head = reply.used;
    if (total <= POSTING_VIEW_INLINE_MAX) put_period_lines(&reply, ctx);
    if (total > POSTING_VIEW_INLINE_MAX || reply.overflow) {
        reply.used = head;
        reply.overflow = false;
        if (!put_period_list(ctx, &reply)) return;
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, is_error);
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
    posting_page_put_answer_words(buf, ctx->tail);
    if (posting_view_say_scheduled(buf, ctx)) return;
    answer_words_scheduled(buf, ctx->answer);
}

static void render_decision(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const approval_words_post post = answered_post(ctx);
    const bool is_approved = ctx->answer->action == POSTING_TOOL_APPROVE;
    if (is_approved) approval_words_put_nowhere(buf, &post);
    if (is_approved) posting_page_put_held_back(buf, &post);
    answer_words_decided(buf, ctx->answer);
    if (ctx->answer->action == POSTING_TOOL_REJECT && posting_page_old_post_stays(&post)) posting_view_buf_cstr(buf, "; the old post stays online");
    memcpy(ctx->scratch->approved_ids[0], ctx->answer->post_id, EDITORIAL_ID_BYTES);
    if (is_approved) {
        approval_words_approved_for(buf, &post);
        posting_view_say_approved(buf, ctx, 0u, 1u);
        (void)posting_view_put_week(buf, &ctx->facts, ctx->answer->post_id,
                                    "\nChanged in its week since this text was written: ");
    }
    posting_view_buf_raw(buf, "\n", 1u);
    posting_page_put_answer_words(buf, ctx->tail);
}

static bool is_sent_right_now(const posting_view_ctx *ctx) {
    return approval_words_is_being_sent(ctx->facts.content, ctx->answer->post_id, EDITORIAL_POST_DRAFT, ctx->answer->revision);
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) {
        reply = (posting_view_buf){.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
        answer_words_edited(&reply, ctx->answer, ctx->tail, is_sent_right_now(ctx));
        posting_view_put_replaced(&reply, ctx);
        answer_words_changed_text(&reply, ctx->answer, ctx->tail);
    } else if (action == POSTING_TOOL_SCHEDULE) {
        render_schedule(&reply, ctx);
    } else if (action == POSTING_TOOL_RESOLVE) {
        posting_page_put_answer_words(&reply, ctx->tail);
    } else if (action == POSTING_TOOL_CLEAR) {
        answer_words_cleared(&reply, ctx->answer);
    } else {
        render_decision(&reply, ctx);
    }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
