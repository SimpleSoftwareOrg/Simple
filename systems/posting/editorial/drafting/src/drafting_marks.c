#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static void mark_sends_out(drafting_state *data, const drafting_post *post) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        drafting_pub *pub = &data->pubs[index];
        if (pub->used == 0 || pub->state == EDITORIAL_PUB_LIVE_STATE) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) pub->attention_mask |= DRAFTING_PUB_OVERTAKEN;
    }
}

static bool is_past_asking(const drafting_post *post, posting_event_fact_kind kind) {
    if (kind == POSTING_EVENT_IMAGES || (post->event_known == 0 && post->made_seq != 0)) return false;
    return post->state == EDITORIAL_POST_STALE_STATE || post->state == EDITORIAL_POST_REJECTED_STATE;
}

void drafting_note_change(drafting_state *data, const drafting_event *event, posting_event_fact_kind kind, uint64_t before) {
    if (draft_event_digest(event, kind) == before) return;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        drafting_post *post = &data->posts[index];
        if (post->used == 0 || memcmp(post->event_id, event->event_id, CALENDAR_ID_BYTES) != 0) continue;
        if (is_past_asking(post, kind)) mark_sends_out(data, post);
        if ((post->touched & DRAFTING_TOUCH_EDITED) != 0) post->changed |= draft_event_changed_bit(kind);
    }
}

static uint32_t count_unsent(const drafting_state *data) {
    uint32_t count = 0;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &data->posts[index];
        if (post->used != 0 && (post->state == EDITORIAL_POST_DRAFT || drafting_needs_stale(post->state))) count += 1u;
    }
    return count;
}

static bool is_unmatched(const drafting_state *data, const drafting_post *post) {
    if (post->used == 0 || post->state != EDITORIAL_POST_DRAFT) return false;
    return !drafting_post_matches_any_route(data, post, NULL, NULL);
}

void drafting_mark_off(drafting_state *data) {
    uint32_t count = 0;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (is_unmatched(data, &data->posts[index])) count += 1u;
    }
    if (count <= DRAFTING_ACTION_BATCH_MAX) return;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (is_unmatched(data, &data->posts[index])) data->posts[index].marked |= DRAFTING_MARK_OFF;
    }
}

void drafting_state_on_zone(void *state, const ev_head *head, const editorial_rule_zone_set *event) {
    drafting_state *data = state;
    posting_zone_setting zone;
    (void)head;
    if (data == NULL || event == NULL) return;
    memcpy(&zone, event, sizeof zone);
    if (!posting_zone_valid(&zone) || count_unsent(data) <= DRAFTING_ACTION_BATCH_MAX) return;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        drafting_post *post = &data->posts[index];
        if (post->used != 0 && post->state == EDITORIAL_POST_DRAFT) post->marked |= DRAFTING_MARK_ZONE;
    }
}

static const drafting_route *route_of(const drafting_state *state, const drafting_event *event, const drafting_post *post) {
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &state->routes[index];
        if (route->channel != post->channel || memcmp(route->lang, post->lang, EDITORIAL_LANG_BYTES) != 0) continue;
        if (drafting_route_matches(state, route, event)) return route;
    }
    return NULL;
}

static bool text_is_behind(const drafting_emit_ctx *ctx, const drafting_post *post) {
    draft_form_aim aim = {.content = ctx->content, .channel = post->channel, .lang = {post->lang[0], post->lang[1]}};
    const drafting_event *event = drafting_event_find(ctx->state, post->event_id);
    const drafting_route *route;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (event == NULL || event->has_core == 0 || event->core.start_utc <= ctx->now_utc) return false;
    if (post->state != EDITORIAL_POST_DRAFT || drafting_post_has_live(ctx->state, post->post_id, post->revision)) return false;
    route = route_of(ctx->state, event, post);
    if (route == NULL || !drafting_tick_leaves(ctx->state, ctx->content, route, post)) return false;
    return drafting_source_hash(event, aim, hash) && memcmp(hash, post->source_hash, sizeof hash) != 0;
}

static uint8_t reason_to_ask(const drafting_emit_ctx *ctx, const drafting_post *post) {
    if ((post->marked & DRAFTING_MARK_OFF) != 0 && is_unmatched(ctx->state, post)) return EDITORIAL_STALE_CHANNEL_DISABLED;
    if ((post->marked & DRAFTING_MARK_ZONE) == 0 || !text_is_behind(ctx, post)) return 0;
    return EDITORIAL_STALE_RULE_CHANGED;
}

void drafting_ask_marked(drafting_emit_ctx *ctx) {
    const uint32_t asked_before = ctx->stales;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &ctx->state->posts[index];
        uint8_t reason = post->used != 0 && post->marked != 0 ? reason_to_ask(ctx, post) : 0u;
        if (reason == 0) continue;
        if (asked_before > 0 || ctx->stales >= DRAFTING_CHECK_BATCH_MAX) {
            ctx->need_wake = true;
            return;
        }
        drafting_ask_stale(ctx, post, reason);
    }
}

void drafting_mark_overtaken(drafting_state *data, const editorial_post_stale *event) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        drafting_pub *pub = &data->pubs[index];
        if (pub->used == 0 || pub->revision != event->revision) continue;
        if (memcmp(pub->post_id, event->post_id, EDITORIAL_ID_BYTES) == 0) pub->attention_mask |= DRAFTING_PUB_OVERTAKEN;
    }
}

static bool is_desk(const drafting_emit_ctx *ctx, uint8_t channel) {
    const posting_content_channel *slot;
    if (ctx->content == NULL || channel < 1u || channel > POSTING_CONTENT_CHANNELS_CAP) return false;
    slot = &ctx->content->channels[channel - 1u];
    return slot->mode == EDITORIAL_MODE_DESK;
}

static bool event_is_hidden(const drafting_emit_ctx *ctx, const drafting_post *post) {
    const drafting_event *event = post == NULL || post->used == 0 ? NULL : drafting_event_find(ctx->state, post->event_id);
    return event != NULL && event->has_core != 0 && event->core.status == DRAFTING_STATUS_HIDDEN;
}

static uint8_t overtaken_reason(const drafting_emit_ctx *ctx, const drafting_pub *pub) {
    return event_is_hidden(ctx, drafting_post_find(ctx->state, pub->post_id)) ? EDITORIAL_ATTENTION_EVENT_HIDDEN : EDITORIAL_ATTENTION_EVENT_CHANGED;
}

static bool pub_is_overtaken(const drafting_emit_ctx *ctx, const drafting_pub *pub) {
    const bool is_told_hidden = (pub->attention_mask & DRAFTING_ATTENTION_BITS[EDITORIAL_ATTENTION_EVENT_HIDDEN]) != 0;
    const drafting_post *post;
    if (pub->used == 0 || is_desk(ctx, pub->channel)) return false;
    post = drafting_post_find(ctx->state, pub->post_id);
    if (post == NULL || post->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    if (pub->attention_mask == DRAFTING_PUB_OVERTAKEN) return true;
    return !is_told_hidden && overtaken_reason(ctx, pub) == EDITORIAL_ATTENTION_EVENT_HIDDEN;
}

bool drafting_was_overtaken(const drafting_emit_ctx *ctx, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    drafting_slot slot = drafting_find_pub_slot(ctx->state, pub_id);
    return slot.found && pub_is_overtaken(ctx, &ctx->state->pubs[slot.index]);
}

static bool send_is_open(const posting_book_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_DUE || pub->state == POSTING_BOOK_PUB_IN_FLIGHT) return true;
    return posting_book_is_unclear(pub, true) || (pub->state == POSTING_BOOK_PUB_LIVE && pub->is_closed == 0);
}

bool drafting_may_be_online(const drafting_emit_ctx *ctx, const drafting_post *post) {
    if (drafting_post_has_live(ctx->state, post->post_id, post->revision)) return true;
    for (size_t index = 0; ctx->content != NULL && index < POSTING_BOOK_PUBS; index++) {
        const posting_book_pub *pub = &ctx->content->pubs[index];
        if (pub->used == 0 || memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (send_is_open(pub)) return true;
    }
    return false;
}

static bool tell_if_overtaken(drafting_emit_ctx *ctx, const drafting_pub *pub) {
    if (pub->state != EDITORIAL_PUB_LIVE_STATE || !pub_is_overtaken(ctx, pub)) return true;
    if (ctx->attentions >= DRAFTING_CHECK_BATCH_MAX) {
        ctx->need_wake = true;
        return false;
    }
    drafting_ask_attention(ctx, pub, overtaken_reason(ctx, pub));
    return true;
}

static bool is_untold_live(const drafting_pub *pub) {
    if (pub->state != EDITORIAL_PUB_LIVE_STATE || pub->used == 0 || pub->attention_mask == DRAFTING_PUB_OVERTAKEN) return false;
    return (pub->attention_mask & DRAFTING_ATTENTION_BITS[EDITORIAL_ATTENTION_EVENT_HIDDEN]) == 0;
}

static bool any_untold_live(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (is_untold_live(&state->pubs[index])) return true;
    }
    return false;
}

static bool tell_hidden(drafting_emit_ctx *ctx, const drafting_post *post) {
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE || !event_is_hidden(ctx, post)) return true;
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &ctx->state->pubs[index];
        if (!is_untold_live(pub) || memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!tell_if_overtaken(ctx, pub)) return false;
    }
    return true;
}

void drafting_tell_overtaken(drafting_emit_ctx *ctx) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &ctx->state->pubs[index];
        if (pub->attention_mask == DRAFTING_PUB_OVERTAKEN && !tell_if_overtaken(ctx, pub)) return;
    }
    if (!any_untold_live(ctx->state)) return;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (!tell_hidden(ctx, &ctx->state->posts[index])) return;
    }
}
