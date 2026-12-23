#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

typedef struct texts_change {
    const drafting_event *event;
    bool is_moved;
    bool is_renamed;
} texts_change;

static texts_change change_of(const drafting_emit_ctx *ctx, const drafting_event *event) {
    const drafting_event *held = drafting_event_find(ctx->state, event->event_id);
    texts_change change = {.event = event};
    if (held == NULL) return change;
    change.is_moved = held->has_core != 0 && held->core.start_utc != event->core.start_utc;
    change.is_renamed = held->name_len > 0u && (held->name_len != event->name_len || memcmp(held->name, event->name, held->name_len) != 0);
    return change;
}

static const drafting_route *route_that_wrote(const drafting_emit_ctx *ctx, const drafting_event *event, const drafting_post *post) {
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &ctx->state->routes[index];
        uint8_t post_id[EDITORIAL_ID_BYTES];
        if (route->channel != post->channel || !drafting_route_matches(ctx->state, route, event)) continue;
        if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) continue;
        if (memcmp(post_id, post->post_id, sizeof post_id) == 0) return route;
    }
    return NULL;
}

static bool is_written_by_hand(const drafting_emit_ctx *ctx, const texts_change *change, const drafting_post *post) {
    const drafting_route *route = route_that_wrote(ctx, change->event, post);
    if (route == NULL) return true;
    return (post->touched & DRAFTING_TOUCH_EDITED) != 0 && !drafting_source_changed(ctx, change->event, route, post);
}

static bool text_may_be_wrong(const drafting_emit_ctx *ctx, const texts_change *change, const drafting_pub *pub) {
    const uint32_t slot = ctx->content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(ctx->content->pubs, pub->pub_id);
    const posting_book_sent *sent = slot < POSTING_BOOK_PUBS ? &ctx->content->pubs[slot].sent : NULL;
    const uint8_t known = sent == NULL ? 0u : sent->known;
    uint8_t now[EDITORIAL_HASH_BYTES];
    if ((known & POSTING_BOOK_SENT_START) == 0 ? change->is_moved : sent->start_utc != change->event->core.start_utc) return true;
    if ((known & POSTING_BOOK_SENT_TITLE) == 0) return change->is_renamed;
    return sha256_of(change->event->name, change->event->name_len, now) && memcmp(now, sent->title_hash, sizeof now) != 0;
}

static bool pub_is_asked(const drafting_emit_ctx *ctx, const texts_change *change, const drafting_pub *pub) {
    const drafting_post *post;
    if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE) return false;
    post = drafting_post_find(ctx->state, pub->post_id);
    if (post == NULL || post->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    if (memcmp(post->event_id, change->event->event_id, CALENDAR_ID_BYTES) != 0) return false;
    return is_written_by_hand(ctx, change, post) && text_may_be_wrong(ctx, change, pub);
}

static bool is_over(const drafting_event *event, int64_t now_utc) {
    return event->core.start_utc <= now_utc && event->core.end_utc <= now_utc;
}

static const drafting_event *shown_event_of(const drafting_emit_ctx *ctx, const drafting_pub *pub) {
    const drafting_post *post = drafting_post_find(ctx->state, pub->post_id);
    const drafting_event *event = post == NULL ? NULL : drafting_event_find(ctx->state, post->event_id);
    if (event == NULL || event->has_core == 0 || pub->revision != post->revision) return NULL;
    return event->core.status != DRAFTING_STATUS_PUBLISHED || is_over(event, ctx->now_utc) ? NULL : event;
}

bool drafting_text_is_behind(const drafting_emit_ctx *ctx, const drafting_pub *pub) {
    const texts_change change = {.event = pub->attention_mask != 0 ? NULL : shown_event_of(ctx, pub)};
    return change.event != NULL && pub_is_asked(ctx, &change, pub);
}

bool drafting_button_is_behind(const drafting_emit_ctx *ctx, const drafting_pub *pub) {
    const uint8_t told = DRAFTING_PUB_CHANGED | DRAFTING_PUB_ADDRESS;
    const drafting_post *post = drafting_post_find(ctx->state, pub->post_id);
    if ((pub->attention_mask & told) != 0 || post == NULL || post->state != EDITORIAL_POST_STALE_STATE) return false;
    return shown_event_of(ctx, pub) != NULL && posting_content_button_moved(ctx->content, pub->post_id);
}

void drafting_ask_texts(drafting_emit_ctx *ctx, const drafting_event *event) {
    const texts_change change = change_of(ctx, event);
    if (event->has_core == 0 || event->core.status != DRAFTING_STATUS_PUBLISHED) return;
    if (!change.is_moved && !change.is_renamed && !ctx->asks_anew) return;
    ctx->asks_anew = true;
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &ctx->state->pubs[index];
        if (pub_is_asked(ctx, &change, pub)) drafting_ask_attention(ctx, pub, EDITORIAL_ATTENTION_EVENT_CHANGED);
    }
}
