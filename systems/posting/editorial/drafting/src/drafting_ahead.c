#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

bool drafting_is_refreshable(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE || state == EDITORIAL_POST_REJECTED_STATE;
}

static bool corrects_a_live_post(const drafting_state *state, const drafting_post *post) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &state->pubs[index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->revision >= post->revision) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool drafting_tick_leaves(const drafting_state *state, const posting_content_state *content, const drafting_route *route,
                          const drafting_post *post) {
    if (post->event_known == 0 || (post->touched & DRAFTING_TOUCH_EDITED) != 0) return true;
    if (post->touched != 0 && (post->state != EDITORIAL_POST_STALE_STATE || !corrects_a_live_post(state, post))) return true;
    return posting_content_route_story_of(content, route->route_id, route->channel) != 0u;
}

static const drafting_route *route_ahead(const drafting_outlook *look, size_t index) {
    if (look->route != NULL && look->route->route_id == index + 1u) return look->route;
    return &look->state->routes[index];
}

static bool same_place(const drafting_route *left, const drafting_route *right) {
    return left->channel == right->channel && memcmp(left->lang, right->lang, EDITORIAL_LANG_BYTES) == 0;
}

static bool route_takes(const drafting_outlook *look, const drafting_event *event, size_t index) {
    const drafting_route *route = route_ahead(look, index);
    if (!drafting_route_matches_with(look->state, route, event, look->channel)) return false;
    for (size_t earlier = 0; earlier < index; earlier++) {
        const drafting_route *other = route_ahead(look, earlier);
        if (same_place(route, other) && drafting_route_matches_with(look->state, other, event, look->channel)) return false;
    }
    return true;
}

static draft_form_aim aim_ahead(const drafting_outlook *look, const posting_route_change *change, const drafting_route *route) {
    return (draft_form_aim){.content = look->content, .change = change, .zone = look->zone, .desc = look->desc,
                            .channel = route->channel, .lang = {route->lang[0], route->lang[1]}};
}

static bool post_is_behind(const drafting_outlook *look, const drafting_event *event, const drafting_route *route,
                           const drafting_post *post) {
    const posting_route_change change = {.route = look->route, .form = look->form};
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (!drafting_is_refreshable(post->state) || post->revision == UINT32_MAX) return false;
    if (drafting_tick_leaves(look->state, look->content, route, post)) return false;
    if (drafting_post_has_live(look->state, post->post_id, post->revision)) return false;
    if (!drafting_source_hash(event, aim_ahead(look, &change, route), hash)) return false;
    return memcmp(hash, post->source_hash, sizeof hash) != 0;
}

static bool can_be_written(const drafting_outlook *look, const drafting_event *event, const drafting_route *route) {
    const posting_route_change change = {.route = look->route, .form = look->form};
    return drafting_build(event, aim_ahead(look, &change, route), NULL, NULL) == DRAFT_FORM_READY;
}

static void count_route(const drafting_outlook *look, const drafting_event *event, const drafting_route *route,
                        drafting_ahead *ahead) {
    uint16_t days = look->window_days != 0 ? look->window_days : drafting_window_days(look->state);
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const drafting_post *post;
    if (!drafting_post_id(event->event_id, route->channel, route->lang, post_id)) return;
    post = drafting_post_find(look->state, post_id);
    if (post == NULL) {
        if (drafting_in_window(look->now_utc, event->core.start_utc, days) && can_be_written(look, event, route)) ahead->fresh += 1u;
        return;
    }
    if (post_is_behind(look, event, route, post) && can_be_written(look, event, route)) ahead->anew += 1u;
}

drafting_ahead drafting_look_ahead(const drafting_outlook *look) {
    drafting_ahead ahead = {0};
    if (look == NULL || look->state == NULL || look->content == NULL) return ahead;
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        const drafting_event *event = &look->state->events[index];
        if (event->used == 0 || event->has_core == 0 || event->core.start_utc <= look->now_utc) continue;
        for (size_t route = 0; route < DRAFTING_ROUTES_CAP; route++) {
            if (route_takes(look, event, route)) count_route(look, event, route_ahead(look, route), &ahead);
        }
    }
    return ahead;
}

static const drafting_route *route_of(const drafting_state *state, const drafting_event *event, const drafting_post *post) {
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &state->routes[index];
        if (route->channel != post->channel || memcmp(route->lang, post->lang, EDITORIAL_LANG_BYTES) != 0) continue;
        if (drafting_route_matches(state, route, event)) return route;
    }
    return NULL;
}

static bool event_is_ahead(const drafting_state *state, const drafting_event *event) {
    return event != NULL && event->has_core != 0 && event->core.start_utc > state->last_now_utc;
}

bool drafting_is_behind(const drafting_state *state, const posting_content_state *content,
                        const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const drafting_outlook look = {.state = state, .content = content};
    const drafting_post *post = state != NULL && content != NULL ? drafting_post_find(state, post_id) : NULL;
    const drafting_event *event = post != NULL ? drafting_event_find(state, post->event_id) : NULL;
    const drafting_route *route = event_is_ahead(state, event) ? route_of(state, event, post) : NULL;
    if (route == NULL || !post_is_behind(&look, event, route, post)) return false;
    return post->state == EDITORIAL_POST_DRAFT || can_be_written(&look, event, route);
}
