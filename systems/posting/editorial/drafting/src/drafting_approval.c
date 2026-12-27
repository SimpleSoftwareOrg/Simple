#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static const drafting_post *watched_post(const drafting_state *state, const approval_watch_finding *finding) {
    drafting_slot slot = drafting_find_post_slot(state, finding->post_id);
    const drafting_post *post = slot.found ? &state->posts[slot.index] : NULL;
    if (post == NULL || post->revision != finding->revision) return NULL;
    return drafting_needs_stale(post->state) ? post : NULL;
}

static bool drafting_text_refused(const void *context, const posting_content_post *post) {
    const drafting_emit_ctx *ctx = context;
    core_str_t text;
    rules_post_text_req request;
    rules_text_answer answer;
    if (ctx == NULL || ctx->rules == NULL || ctx->posts == NULL) return false;
    text = posts_text_of(ctx->posts, post->post_id);
    if (text.ptr == NULL) return true;
    request = (rules_post_text_req){.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = post->channel};
    rules_check_post_text(ctx->rules, &request, &answer);
    return answer.allowed != 1u;
}

void drafting_check_approvals(drafting_emit_ctx *ctx) {
    const approval_watch_sources sources = {.content = ctx->content, .text_refused = drafting_text_refused,
                                            .context = ctx};
    approval_watch_walk walk = {.now_utc = ctx->now_utc};
    approval_watch_finding finding;
    while (approval_watch_next_with(&sources, &walk, &finding)) {
        const drafting_post *post = watched_post(ctx->state, &finding);
        if (post == NULL) continue;
        if (ctx->stales + ctx->attentions >= DRAFTING_CHECK_BATCH_MAX) {
            ctx->need_wake = true;
            return;
        }
        if (!drafting_post_has_live(ctx->state, post->post_id, post->revision)) {
            drafting_ask_stale(ctx, post, finding.stale_reason);
        } else if (finding.live_reason != 0) {
            drafting_notify_live(ctx, post->post_id, finding.live_reason);
        }
    }
}

void drafting_on_term_added(const ev_view *view, const ev_head *head, const editorial_rule_term *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}

void drafting_on_cadence(const ev_view *view, const ev_head *head, const editorial_rule_cadence_set *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}

void drafting_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}
