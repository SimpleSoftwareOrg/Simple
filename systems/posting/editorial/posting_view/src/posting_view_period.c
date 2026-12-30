#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"

enum {
    LINE_POST_SIGNS = EDITORIAL_ID_BYTES * CORE_HEX_SIGNS_OF_BYTE,
    LINE_DONE_AT = LINE_POST_SIGNS + 1,
    LINE_REASON_BLANK_AT = LINE_DONE_AT + 1,
    LINE_REASON_AT = LINE_REASON_BLANK_AT + 1,
    LINE_REASON_END_AT = LINE_REASON_AT + 1,
    LINE_DAY_AT = LINE_REASON_END_AT + 1
};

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
    return posting_answer_lines_say_new_place(buf, ctx->facts.posts, ctx->facts.drafting,
                                              (core_str_t){(const char *)line, len});
}

static void say_shown_day(posting_view_buf *buf, ev_bytes tail, size_t start, size_t end) {
    posting_when_moment shown;
    int32_t day = 0;
    if (!posting_lines_is_moved_line(tail, start, end - start)) return;
    for (size_t idx = start + LINE_DAY_AT; idx < end; idx++) day = day * CORE_DECIMAL_BASE + (tail.bytes[idx] - '0');
    if (day == 0) return;
    shown = schedule_choice_day(day);
    posting_answer_lines_put_shown_day(buf, &shown);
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
        const bool is_approved = idx - start >= LINE_REASON_END_AT && tail.bytes[start + LINE_DONE_AT] == '1';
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
    (void)posting_reply_pages_emit_blob(ctx->reply_io, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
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
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, is_error);
}

static approval_words_post answered_post(const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    approval_words_post post = {.content = ctx->facts.content, .post_id = ctx->answer->post_id};
    if (entry == NULL) return post;
    post.channel = entry->channel;
    post.state = entry->state;
    post.next = posting_facts_next_change(&ctx->facts, entry->post_id, entry->channel);
    return post;
}

bool posting_view_put_withdrawn_refusal(const posting_view_ctx *ctx, posting_view_buf *buf) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    if (entry == NULL || ctx->answer->action != POSTING_TOOL_APPROVE) return false;
    approval_words_post post = answered_post(ctx);
    post.revision = entry->revision;
    return approval_words_refuse_withdrawn(buf, &post, &ctx->scratch->judge_room.gate.approval);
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
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    if (is_approved) approval_words_put_nowhere(buf, &post);
    if (is_approved) posting_page_put_held_back(buf, &post);
    answer_words_decided(buf, ctx->answer);
    if (ctx->answer->action == POSTING_TOOL_REJECT && posting_page_old_post_stays(&post)) posting_view_buf_cstr(buf, "; the old post stays online");
    memcpy(ctx->scratch->approved_ids[0], ctx->answer->post_id, EDITORIAL_ID_BYTES);
    if (is_approved) {
        approval_words_approved_for(buf, &post);
        if (entry != NULL) posting_facts_stands(buf, &ctx->facts, entry, STANDS_NOW_APPROVED);
        posting_view_say_approved(buf, ctx, 0u, 1u);
        (void)posting_view_put_week(buf, &ctx->facts, ctx->answer->post_id, "\n");
    }
    posting_view_buf_raw(buf, "\n", 1u);
    posting_page_put_answer_words(buf, ctx->tail);
}

static bool is_sent_right_now(const posting_view_ctx *ctx) {
    return approval_words_is_being_sent(ctx->facts.content, ctx->answer->post_id, EDITORIAL_POST_DRAFT, ctx->answer->revision);
}

_Static_assert((int)POSTING_APPROVE_NOT_ASKED == (int)ANSWER_WORDS_APPROVE_NOT_ASKED &&
               (int)POSTING_APPROVE_TAKES == (int)ANSWER_WORDS_APPROVE_TAKES &&
               (int)POSTING_APPROVE_REFUSES == (int)ANSWER_WORDS_APPROVE_REFUSES, "edited verdicts match");

static posting_view_buf render_edit_answer(const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    posting_view_buf reply = {.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
    uint8_t verdict = entry != NULL && entry->revision == ctx->answer->revision
                          ? posting_facts_may_approve(&ctx->facts, entry)
                          : POSTING_APPROVE_NOT_ASKED;
    if (is_sent_right_now(ctx)) verdict = ANSWER_WORDS_APPROVE_BEING_SENT;
    answer_words_edited(&reply, ctx->answer, ctx->tail, verdict);
    posting_answer_lines_put_replaced(&reply, ctx->facts.content, ctx->facts.posts, ctx->answer);
    answer_words_changed_text(&reply, ctx->answer, ctx->tail);
    return reply;
}

void posting_view_render_simple(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    uint8_t action = ctx->answer->action;
    if (action == POSTING_TOOL_EDIT) reply = render_edit_answer(ctx);
    else if (action == POSTING_TOOL_SCHEDULE) render_schedule(&reply, ctx);
    else if (action == POSTING_TOOL_RESOLVE) posting_page_put_answer_words(&reply, ctx->tail);
    else if (action == POSTING_TOOL_CLEAR) answer_words_cleared(&reply, ctx->answer);
    else render_decision(&reply, ctx);
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, 0);
}
