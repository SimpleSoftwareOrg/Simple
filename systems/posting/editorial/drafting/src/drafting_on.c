#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static drafting_scratch *get_scratch(ev_out *out) {
    uint32_t bytes = 0;
    void *room = ev_scratch(out, &bytes);
    return (room != NULL && bytes >= sizeof(drafting_scratch)) ? room : NULL;
}

static ev_bytes read_tail(const ev_view *view) {
    uint32_t bytes = 0;
    const unsigned char *ptr = ev_view_tail(view, &bytes);
    return (ev_bytes){.bytes = ptr, .len = bytes};
}

static void init_ctx(drafting_emit_ctx *ctx, const ev_view *view, const ev_head *head, ev_out *out) {
    memset(ctx, 0, sizeof *ctx);
    ctx->state = drafting_read_state(view);
    ctx->content = drafting_read_content(view);
    ctx->rules = drafting_read_rules(view);
    ctx->posts = drafting_read_posts(view);
    ctx->room = get_scratch(out);
    ctx->out = out;
    ctx->now_utc = head != NULL ? drafting_time_us_to_utc(head->time_us) : 0;
    ctx->seq = head != NULL ? head->seq : 0;
}
static bool drafting_ended_and_unknown(const drafting_emit_ctx *ctx, const calendar_event_set *event) {
    return event->end_utc < ctx->now_utc && !drafting_find_event_slot(ctx->state, event->event_id).found;
}
static void load_merged(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES], drafting_event *merged) {
    drafting_slot slot = drafting_find_event_slot(state, event_id);
    if (slot.found) { *merged = state->events[slot.index]; return; }
    memset(merged, 0, sizeof *merged); memcpy(merged->event_id, event_id, CALENDAR_ID_BYTES);
}
static bool open_fact(drafting_emit_ctx *ctx, const ev_head *head, posting_event_fact fact) {
    if (ctx->state == NULL || ctx->room == NULL) return false;
    fact = drafting_stamp_fact(head, fact);
    if (!posting_event_times_is_news(&ctx->state->times, &fact)) return false;
    ctx->fact_seq = fact.source_seq;
    ctx->late = posting_event_times_is_late(&ctx->state->times, fact.time_us);
    if (ctx->late) ctx->need_wake = true;
    if (ctx->state->has_now != 0 && ctx->state->last_now_utc > ctx->now_utc) ctx->now_utc = ctx->state->last_now_utc;
    load_merged(ctx->state, fact.event_id, &ctx->room->merged);
    return true;
}
static void emit_wake_step(const drafting_emit_ctx *ctx) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    if (ctx->need_wake) (void)clockwake_after_step(ctx->out, EDITORIAL_CLOCK_WAKE, need, ctx->state->wake_s);
}
static void emit_check_step(drafting_emit_ctx *ctx, const uint8_t *event_id) {
    if (approval_watch_has_approved(ctx->content, event_id)) ctx->need_wake = true;
    emit_wake_step(ctx);
}
static void emit_wake_config(drafting_emit_ctx *ctx) {
    if (ctx->state->event_count > 0u) ctx->need_wake = true;
    emit_check_step(ctx, NULL);
}

static draft_form_aim aim_of(const drafting_emit_ctx *ctx, const drafting_route *route) {
    return (draft_form_aim){.content = ctx->content, .change = &ctx->change, .zone = ctx->zone, .channel = route->channel,
                            .lang = {route->lang[0], route->lang[1]}};
}
static bool fill_draft_req(drafting_emit_ctx *ctx, const drafting_event *event,
                           const drafting_route *route, uint32_t revision) {
    editorial_draft_wanted *req = &ctx->room->draft;
    draft_form_draft *made = &ctx->room->made;
    memset(req, 0, sizeof *req);
    if (!drafting_post_id(event->event_id, route->channel, route->lang, req->post_id)) return false;
    if (drafting_build(event, aim_of(ctx, route), &ctx->room->room, made) != DRAFT_FORM_READY) return false;
    draft_form_fill(made, req);
    memcpy(req->event_id, event->event_id, CALENDAR_ID_BYTES);
    req->event_start_utc = event->core.start_utc;
    req->revision = revision;
    req->channel = route->channel;
    req->brand = event->core.brand;
    req->kind = event->core.kind;
    memcpy(req->lang, route->lang, EDITORIAL_LANG_BYTES);
    req->origin = EDITORIAL_ORIGIN_SYSTEM;
    req->actor = EDITORIAL_ORIGIN_SYSTEM;
    return true;
}

static bool emit_draft_req(drafting_emit_ctx *ctx, const drafting_event *event,
                           const drafting_route *route, uint32_t revision) {
    unsigned char *slot; uint16_t text_len;
    if (!fill_draft_req(ctx, event, route, revision)) return false;
    text_len = ctx->room->draft.text_bytes;
    slot = revision == 1u ? drafting_emit_draft(ctx->out, &ctx->room->draft, text_len)
                          : drafting_emit_edit(ctx->out, &ctx->room->draft, text_len);
    if (slot == NULL) return false;
    if (text_len > 0) memcpy(slot, ctx->room->room.text, text_len);
    ev_commit(ctx->out); return true;
}
void drafting_ask_stale(drafting_emit_ctx *ctx, const drafting_post *post, uint8_t reason) {
    editorial_stale_wanted req = {.cause_event_seq = ctx->seq, .revision = post->revision,
                                  .reason = reason, .actor = EDITORIAL_ORIGIN_SYSTEM};
    if (ctx->stales >= (ctx->in_tick ? DRAFTING_CHECK_BATCH_MAX : DRAFTING_ACTION_BATCH_MAX)) {
        ctx->need_wake = true;
        return;
    }
    memcpy(req.post_id, post->post_id, EDITORIAL_ID_BYTES);
    if (drafting_emit_stale(ctx->out, &req)) ctx->stales += 1u;
}
static void emit_withdraw(drafting_emit_ctx *ctx, const drafting_post *post, uint8_t reason, const char *note) {
    uint16_t note_len = drafting_u16_of(drafting_u32_from_size(strlen(note)));
    editorial_note_wanted req = {.revision = post->revision, .note_bytes = note_len, .reason = reason,
                                 .actor = EDITORIAL_ORIGIN_SYSTEM, .sender = EDITORIAL_ORIGIN_SYSTEM};
    unsigned char *slot;
    if (ctx->withdraws >= DRAFTING_ACTION_BATCH_MAX) return;
    memcpy(req.post_id, post->post_id, EDITORIAL_ID_BYTES);
    slot = drafting_emit_withdraw(ctx->out, &req, note_len);
    if (slot == NULL) return;
    if (note_len > 0) memcpy(slot, note, note_len);
    ev_commit(ctx->out); ctx->withdraws += 1u;
}
void drafting_ask_attention(drafting_emit_ctx *ctx, const drafting_pub *pub, uint8_t reason) {
    editorial_pub_attention req = {.revision = pub->revision, .channel = pub->channel, .reason = reason};
    if (reason < 1u || reason > EDITORIAL_ATTENTION_ADDRESS_CHANGED || ctx->attentions >= DRAFTING_ACTION_BATCH_MAX) return;
    if (!ctx->asks_anew && (pub->attention_mask & DRAFTING_ATTENTION_BITS[reason]) != 0) return;
    memcpy(req.pub_id, pub->pub_id, EDITORIAL_ID_BYTES); memcpy(req.post_id, pub->post_id, EDITORIAL_ID_BYTES);
    if (drafting_emit_attn(ctx->out, &req)) ctx->attentions += 1u;
}
static void try_create_draft(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route) {
    if (ctx->drafts >= DRAFTING_TICK_BATCH_MAX) { ctx->need_wake = true; return; }
    if (emit_draft_req(ctx, event, route, 1u)) ctx->drafts += 1u;
}
bool drafting_needs_stale(uint8_t state) {
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void sync_story_attention(drafting_emit_ctx *ctx, const drafting_post *post) {
    drafting_pub attention = {.revision = post->revision, .channel = post->channel};
    drafting_slot slot;
    memcpy(attention.post_id, post->post_id, EDITORIAL_ID_BYTES);
    if (!publications_key(post->post_id, post->revision, post->channel, attention.pub_id)) return;
    slot = drafting_find_pub_slot(ctx->state, attention.pub_id);
    if (slot.found) attention = ctx->state->pubs[slot.index];
    drafting_ask_attention(ctx, &attention, EDITORIAL_ATTENTION_EVENT_CHANGED);
}

static void sync_story_change(drafting_emit_ctx *ctx, const drafting_post *post) {
    if (drafting_post_has_live(ctx->state, post->post_id, post->revision)) {
        drafting_notify_live(ctx, post->post_id, EDITORIAL_ATTENTION_EVENT_CHANGED);
        return;
    }
    if (!ctx->by_setting) sync_story_attention(ctx, post);
    if (drafting_needs_stale(post->state) || (ctx->by_setting && post->state == EDITORIAL_POST_DRAFT)) {
        drafting_ask_stale(ctx, post, EDITORIAL_STALE_EVENT_CHANGED);
    }
}

static void rewrite_draft(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route,
                          const drafting_post *post) {
    if (ctx->edits >= DRAFTING_TICK_BATCH_MAX) {
        ctx->need_wake = true;
        return;
    }
    if (emit_draft_req(ctx, event, route, post->revision + 1u)) ctx->edits += 1u;
    else if (post->state == EDITORIAL_POST_DRAFT) drafting_ask_stale(ctx, post, EDITORIAL_STALE_EVENT_CHANGED);
}

static bool hash_before(const drafting_emit_ctx *ctx, const drafting_post *post, uint8_t out[EDITORIAL_HASH_BYTES]) {
    const drafting_event *held = drafting_event_find(ctx->state, post->event_id);
    draft_form_aim aim = {.content = ctx->content, .channel = post->channel, .lang = {post->lang[0], post->lang[1]}};
    const bool is_live = drafting_post_has_live(ctx->state, post->post_id, post->revision);
    if (!is_live && (post->touched & DRAFTING_TOUCH_EDITED) == 0) return false;
    if (held == NULL || held->has_core == 0) return false;
    return drafting_source_hash(held, aim, out);
}

static bool source_changed(const drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route,
                           const drafting_post *post) {
    uint8_t before[EDITORIAL_HASH_BYTES];
    uint8_t after[EDITORIAL_HASH_BYTES];
    if (!drafting_source_hash(event, aim_of(ctx, route), after)) return false;
    if (!hash_before(ctx, post, before)) memcpy(before, post->source_hash, sizeof before);
    return memcmp(before, after, sizeof after) != 0;
}

static bool post_is_kept(const drafting_emit_ctx *ctx, const drafting_post *post) {
    return (post->touched & DRAFTING_TOUCH_EDITED) != 0 || (ctx->by_setting && !ctx->in_tick);
}

static void sync_unsent_post(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route,
                             const drafting_post *post) {
    uint8_t reason = ctx->by_setting ? EDITORIAL_STALE_RULE_CHANGED : EDITORIAL_STALE_EVENT_CHANGED;
    if (!ctx->by_setting) drafting_notify_live(ctx, post->post_id, EDITORIAL_ATTENTION_EVENT_CHANGED);
    if (drafting_needs_stale(post->state)) drafting_ask_stale(ctx, post, EDITORIAL_STALE_EVENT_CHANGED);
    if (!drafting_is_refreshable(post->state)) return;
    if (!post_is_kept(ctx, post)) {
        if (post->revision < UINT32_MAX) rewrite_draft(ctx, event, route, post);
    } else if (post->state == EDITORIAL_POST_DRAFT) {
        drafting_ask_stale(ctx, post, reason);
    }
}

static void sync_existing_post(drafting_emit_ctx *ctx, const drafting_event *event,
                               const drafting_route *route, const drafting_post *post) {
    const bool is_live = drafting_post_has_live(ctx->state, post->post_id, post->revision);
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE || !source_changed(ctx, event, route, post)) return;
    if (is_live && ctx->only_pictures) return;
    if (posting_content_route_story_of(ctx->content, route->route_id, route->channel) != 0u) {
        sync_story_change(ctx, post);
        return;
    }
    if (is_live) {
        drafting_notify_live(ctx, post->post_id, EDITORIAL_ATTENTION_EVENT_CHANGED);
        return;
    }
    sync_unsent_post(ctx, event, route, post);
}

static bool post_hears_fact(const drafting_emit_ctx *ctx, const drafting_post *post) {
    return post->event_known != 0 || post->made_seq == 0 || ctx->fact_seq > post->made_seq;
}

static void create_or_wait(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route) {
    uint16_t days = drafting_window_days(ctx->state);
    bool inside = drafting_in_window(ctx->now_utc, event->core.start_utc, days);
    if (inside && !ctx->late) try_create_draft(ctx, event, route);
    else if (inside || drafting_waiting_window(ctx->now_utc, event->core.start_utc, days)) ctx->need_wake = true;
}

static void sync_event_route(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route, bool may_create) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    drafting_slot slot;
    if (!drafting_route_matches(ctx->state, route, event)) return;
    if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) return;
    slot = drafting_find_post_slot(ctx->state, post_id);
    if (!slot.found && may_create) create_or_wait(ctx, event, route);
    if (!slot.found || !post_hears_fact(ctx, &ctx->state->posts[slot.index])) return;
    sync_existing_post(ctx, event, route, &ctx->state->posts[slot.index]);
}

static void sync_event_routes(drafting_emit_ctx *ctx, const drafting_event *event, bool allow_create) {
    if (event->has_core == 0 || event->core.status != DRAFTING_STATUS_PUBLISHED) return;
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        sync_event_route(ctx, event, &ctx->state->routes[index], allow_create);
    }
}

void drafting_notify_live(drafting_emit_ctx *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    for (size_t pub_index = 0; pub_index < DRAFTING_PUBS_CAP; pub_index++) {
        const drafting_pub *pub = &ctx->state->pubs[pub_index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) drafting_ask_attention(ctx, pub, reason);
    }
}

static bool post_withdrawable(const drafting_emit_ctx *ctx, const drafting_post *post) {
    if (post->state == EDITORIAL_POST_REJECTED_STATE) return drafting_may_be_online(ctx, post);
    return post->state == EDITORIAL_POST_DRAFT || post->state == EDITORIAL_POST_STALE_STATE ||
           drafting_needs_stale(post->state);
}

static void leave_online(drafting_emit_ctx *ctx, const drafting_post *post) {
    if (drafting_post_has_live(ctx->state, post->post_id, post->revision)) return;
    if (drafting_needs_stale(post->state)) drafting_ask_stale(ctx, post, EDITORIAL_STALE_EVENT_CHANGED);
}

static void withdraw_event_posts(drafting_emit_ctx *ctx, const uint8_t event_id[CALENDAR_ID_BYTES],
                                 uint8_t withdraw_reason, uint8_t attention_reason) {
    const char *note = withdraw_reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED ? "event cancelled"
                       : (attention_reason == EDITORIAL_ATTENTION_EVENT_HIDDEN ? "event hidden" : "event removed");
    bool allow_live = attention_reason != EDITORIAL_ATTENTION_EVENT_HIDDEN;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &ctx->state->posts[index];
        if (post->used == 0 || memcmp(post->event_id, event_id, CALENDAR_ID_BYTES) != 0) continue;
        if (!post_hears_fact(ctx, post)) continue;
        if (!allow_live && drafting_may_be_online(ctx, post)) leave_online(ctx, post);
        else if (post_withdrawable(ctx, post)) emit_withdraw(ctx, post, withdraw_reason, note);
        drafting_notify_live(ctx, post->post_id, attention_reason);
    }
}

static bool is_shown_or_hidden(const drafting_event *held, const calendar_event_set *event) {
    if (held->has_core == 0) return false;
    if (held->core.status == DRAFTING_STATUS_HIDDEN) return event->status == DRAFTING_STATUS_PUBLISHED;
    return held->core.status == DRAFTING_STATUS_PUBLISHED && event->status == DRAFTING_STATUS_HIDDEN;
}

void drafting_on_cal_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out) {
    drafting_emit_ctx ctx;
    init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CORE})) return;
    ctx.asks_anew = is_shown_or_hidden(&ctx.room->merged, event);
    if (!drafting_apply_core(&ctx.room->merged, event)) return;
    if (event->status == DRAFTING_STATUS_PUBLISHED) {
        if (drafting_ended_and_unknown(&ctx, event)) {
            emit_check_step(&ctx, event->event_id);
            return;
        }
        sync_event_routes(&ctx, &ctx.room->merged, true);
    } else if (event->status == DRAFTING_STATUS_CANCELLED) {
        withdraw_event_posts(&ctx, event->event_id, EDITORIAL_WITHDRAW_EVENT_CANCELLED, EDITORIAL_ATTENTION_EVENT_CANCELLED);
    } else if (event->status == DRAFTING_STATUS_HIDDEN) {
        withdraw_event_posts(&ctx, event->event_id, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_ATTENTION_EVENT_HIDDEN);
    }
    emit_check_step(&ctx, event->event_id);
}
void drafting_on_cal_name(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_NAME})) return;
    if (!drafting_apply_name(&ctx.room->merged, event, read_tail(view))) return;
    sync_event_routes(&ctx, &ctx.room->merged, true); emit_check_step(&ctx, event->event_id);
}
void drafting_on_cal_slug(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_SLUG})) return;
    if (!drafting_apply_slug(&ctx.room->merged, event, read_tail(view))) return;
    sync_event_routes(&ctx, &ctx.room->merged, false);
    emit_check_step(&ctx, event->event_id);
}
void drafting_on_cal_drop(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_REMOVED})) return;
    withdraw_event_posts(&ctx, event->event_id, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_ATTENTION_EVENT_REMOVED);
    emit_check_step(&ctx, event->event_id);
}
void drafting_on_cal_body(const ev_view *view, const ev_head *head, const calendar_event_content_set *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CONTENT})) return;
    if (drafting_apply_content(&ctx.room->merged, event, read_tail(view))) sync_event_routes(&ctx, &ctx.room->merged, false);
}
void drafting_on_cal_tix(const ev_view *view, const ev_head *head, const calendar_event_tickets_set *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_TICKETS})) return;
    if (drafting_apply_tickets(&ctx.room->merged, event, read_tail(view))) sync_event_routes(&ctx, &ctx.room->merged, false);
}
void drafting_on_cal_img(const ev_view *view, const ev_head *head, const calendar_event_images_set *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (!open_fact(&ctx, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_IMAGES})) return;
    if (!drafting_apply_images(&ctx.room->merged, event, read_tail(view))) return;
    ctx.only_pictures = true;
    sync_event_routes(&ctx, &ctx.room->merged, false);
    emit_check_step(&ctx, event->event_id);
}
static void stale_unmatched_drafts(drafting_emit_ctx *ctx, const drafting_route *override_route,
                                   const drafting_channel *override_channel) {
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &ctx->state->posts[index];
        if (post->used == 0 || post->state != EDITORIAL_POST_DRAFT) continue;
        if (!drafting_post_matches_any_route(ctx->state, post, override_route, override_channel))
            drafting_ask_stale(ctx, post, EDITORIAL_STALE_CHANNEL_DISABLED);
    }
}
static void maybe_draft_route(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) return;
    if (!drafting_find_post_slot(ctx->state, post_id).found) try_create_draft(ctx, event, route);
}
static void draft_one_event(drafting_emit_ctx *ctx, const drafting_event *event) {
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &ctx->state->routes[index];
        if (drafting_route_matches(ctx->state, route, event)) maybe_draft_route(ctx, event, route);
    }
}
static void draft_ready_events(drafting_emit_ctx *ctx) {
    size_t count = drafting_ordered_events(ctx->state, ctx->room->order);
    uint16_t days = drafting_window_days(ctx->state);
    for (size_t index = 0; index < count; index++) {
        const drafting_event *event = &ctx->state->events[ctx->room->order[index].slot];
        if (drafting_in_window(ctx->now_utc, event->core.start_utc, days)) draft_one_event(ctx, event);
    }
}
void drafting_on_route(const ev_view *view, const ev_head *head, const editorial_route_set *event, ev_out *out) {
    drafting_emit_ctx ctx; drafting_route route;
    init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || ctx.room == NULL || !drafting_valid_route_event(event)) return;
    route = (drafting_route){.lead_s = event->lead_s, .route_id = event->route_id, .channel = event->channel,
                             .brand = event->brand, .kind_mask = event->kind_mask, .enabled = event->enabled,
                             .flags = event->flags, .used = 1u};
    memcpy(route.lang, event->lang, EDITORIAL_LANG_BYTES);
    if (event->enabled == 0) stale_unmatched_drafts(&ctx, &route, NULL);
    else ctx.need_wake = true;
    emit_wake_config(&ctx);
}
void drafting_on_channel(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out) {
    drafting_emit_ctx ctx; drafting_channel channel;
    init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || ctx.room == NULL || !drafting_valid_channel_event(event, read_tail(view))) return;
    channel = (drafting_channel){.channel = event->channel, .mode = event->mode, .enabled = event->enabled, .used = 1u};
    if (event->enabled == 0) {
        stale_unmatched_drafts(&ctx, NULL, &channel);
        emit_check_step(&ctx, NULL);
    } else {
        emit_wake_config(&ctx);
    }
}
static void refresh_unsent(drafting_emit_ctx *ctx, const drafting_event *event, const drafting_route *route) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const drafting_post *post;
    if (!drafting_route_matches(ctx->state, route, event)) return;
    if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) return;
    post = drafting_post_find(ctx->state, post_id);
    if (post == NULL || drafting_post_has_live(ctx->state, post_id, post->revision)) return;
    if (ctx->in_tick == drafting_tick_leaves(ctx->state, ctx->content, route, post)) return;
    sync_existing_post(ctx, event, route, post);
}
static void refresh_drafts(drafting_emit_ctx *ctx, uint8_t channel) {
    size_t count = drafting_ordered_events(ctx->state, ctx->room->order);
    ctx->by_setting = true;
    for (size_t index = 0; index < count * DRAFTING_ROUTES_CAP; index++) {
        const drafting_event *event = &ctx->state->events[ctx->room->order[index / DRAFTING_ROUTES_CAP].slot];
        const drafting_route *route = &ctx->state->routes[index % DRAFTING_ROUTES_CAP];
        if (event->core.start_utc <= ctx->now_utc || (channel != 0 && route->channel != channel)) continue;
        refresh_unsent(ctx, event, route);
    }
}
void drafting_on_form(const ev_view *view, const ev_head *head, const editorial_route_form_set *event, ev_out *out) {
    drafting_emit_ctx ctx; posting_route_form form;
    init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || ctx.room == NULL || !editorial_route_form_valid(event)) return;
    memcpy(&form, event, sizeof form);
    ctx.change.form = &form;
    refresh_drafts(&ctx, event->channel);
    emit_wake_config(&ctx);
}
void drafting_on_zone(const ev_view *view, const ev_head *head, const editorial_rule_zone_set *event, ev_out *out) {
    drafting_emit_ctx ctx; posting_zone_setting zone;
    init_ctx(&ctx, view, head, out);
    memcpy(&zone, event, sizeof zone);
    if (ctx.state == NULL || ctx.room == NULL || !posting_zone_valid(&zone)) return;
    ctx.zone = &zone;
    refresh_drafts(&ctx, 0);
    emit_wake_config(&ctx);
}
void drafting_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out) {
    drafting_emit_ctx ctx;
    init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || !drafting_was_overtaken(&ctx, event->pub_id)) return;
    ctx.need_wake = true;
    emit_wake_step(&ctx);
}
void drafting_look_after_setup(const ev_view *view, const ev_head *head, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (ctx.state != NULL && ctx.room != NULL) emit_check_step(&ctx, NULL);
}
void drafting_on_ids(const ev_view *view, const ev_head *head, const editorial_route_ids_set *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}
void drafting_on_account(const ev_view *view, const ev_head *head, const editorial_channel_account *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}
static void look_after_drafts(const ev_view *view, const ev_head *head, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (ctx.state != NULL && ctx.room != NULL) emit_wake_config(&ctx);
}
void drafting_on_story(const ev_view *view, const ev_head *head, const editorial_route_story_set *event, ev_out *out) {
    if (event != NULL) look_after_drafts(view, head, out);
}
void drafting_on_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out) {
    if (event != NULL) look_after_drafts(view, head, out);
}
void drafting_on_base(const ev_view *view, const ev_head *head, const editorial_image_base_set *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}
void drafting_on_prefix(const ev_view *view, const ev_head *head, const editorial_image_form_set *event, ev_out *out) {
    if (event != NULL) drafting_look_after_setup(view, head, out);
}
void drafting_on_window(const ev_view *view, const ev_head *head, const editorial_planning_window_set *event, ev_out *out) {
    drafting_emit_ctx ctx; init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || ctx.room == NULL) return;
    if (event->days_before < DRAFTING_WINDOW_MIN_DAYS || event->days_before > DRAFTING_WINDOW_MAX_DAYS ||
        !drafting_is_zero(event->reserved, sizeof event->reserved)) return;
    emit_wake_config(&ctx);
}
void drafting_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    drafting_emit_ctx ctx; clockwake_need need;
    init_ctx(&ctx, view, head, out);
    if (ctx.state == NULL || ctx.room == NULL) return;
    draft_ready_events(&ctx);
    ctx.in_tick = true;
    refresh_drafts(&ctx, 0);
    drafting_check_approvals(&ctx);
    drafting_ask_marked(&ctx);
    drafting_tell_overtaken(&ctx);
    need = ctx.need_wake ? (clockwake_need){.seconds = 1u, .data_time = false}
                         : (clockwake_need){.seconds = drafting_next_window_wait(ctx.state, ctx.now_utc), .data_time = true};
    if (need.seconds == 0 && drafting_any_route_on(ctx.state)) need.seconds = CLOCKWAKE_DATA_MAX_S;
    if (need.seconds > 0) (void)clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, need, event);
}
