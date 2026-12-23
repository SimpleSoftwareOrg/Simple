#include <string.h>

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
        if (post == NULL || (finding.why == POSTING_APPROVAL_EVENT_OVER && drafting_may_be_online(ctx, post))) continue;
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

static bool lost_an_approval(const drafting_emit_ctx *ctx, const drafting_post *post) {
    const uint32_t slot = ctx->content == NULL ? POSTING_BOOK_POSTS : posting_book_find_post(ctx->content->posts, post->post_id);
    if (slot >= POSTING_BOOK_POSTS || !drafting_is_refreshable(post->state)) return false;
    return post->state != EDITORIAL_POST_REJECTED_STATE && ctx->content->posts[slot].earlier_why != POSTING_APPROVAL_OK;
}

bool drafting_hides_with_alert(const drafting_emit_ctx *ctx, const drafting_post *post) {
    return drafting_needs_stale(post->state) || lost_an_approval(ctx, post) || drafting_may_be_online(ctx, post);
}

void drafting_stop_approved(drafting_emit_ctx *ctx, const drafting_post *post) {
    const bool is_correction = drafting_corrects_live(ctx->state, post);
    if (!drafting_needs_stale(post->state) || drafting_post_has_live(ctx->state, post->post_id, post->revision)) return;
    drafting_ask_stale(ctx, post, is_correction ? EDITORIAL_STALE_EVENT_CHANGED : EDITORIAL_STALE_EVENT_WITHHELD);
}

void drafting_stop_completed(drafting_emit_ctx *ctx, const calendar_event_set *event) {
    if (event->start_utc <= ctx->now_utc) return;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &ctx->state->posts[index];
        if (post->used == 0 || memcmp(post->event_id, event->event_id, CALENDAR_ID_BYTES) != 0) continue;
        if (!drafting_hears_fact(ctx, post) || drafting_corrects_live(ctx->state, post) || drafting_may_be_online(ctx, post)) continue;
        drafting_stop_approved(ctx, post);
    }
}
