#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static const drafting_post *watched_post(const drafting_state *state, const approval_watch_finding *finding) {
    drafting_slot slot = drafting_find_post_slot(state, finding->post_id);
    const drafting_post *post = slot.found ? &state->posts[slot.index] : NULL;
    if (post == NULL || post->revision != finding->revision) return NULL;
    return drafting_needs_stale(post->state) ? post : NULL;
}

void drafting_check_approvals(drafting_emit_ctx *ctx) {
    approval_watch_walk walk = {.now_utc = ctx->now_utc};
    approval_watch_finding finding;
    while (approval_watch_next(ctx->content, &walk, &finding)) {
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
