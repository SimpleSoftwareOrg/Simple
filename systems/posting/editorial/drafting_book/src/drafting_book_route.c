#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/drafting_book/src/drafting_book_internal.h"

static bool safe_future_diff(int64_t now_utc, int64_t start_utc, int64_t *diff) {
    if (start_utc <= now_utc) return false;
    if (now_utc < 0 && start_utc > INT64_MAX + now_utc) {
        *diff = INT64_MAX;
        return true;
    }
    *diff = start_utc - now_utc;
    return true;
}

bool drafting_in_window(int64_t now_utc, int64_t start_utc, uint16_t window_days) {
    int64_t diff = 0;
    return safe_future_diff(now_utc, start_utc, &diff) && diff <= (int64_t)window_days * DRAFTING_SECONDS_PER_DAY;
}

bool drafting_waiting_window(int64_t now_utc, int64_t start_utc, uint16_t window_days) {
    int64_t diff = 0;
    return safe_future_diff(now_utc, start_utc, &diff) && diff > (int64_t)window_days * DRAFTING_SECONDS_PER_DAY;
}

_Static_assert(POSTING_ROUTE_NEEDS_NAME == EDITORIAL_ROUTE_REQUIRE_NAMED, "the flag that asks for a name");
_Static_assert(POSTING_ROUTE_EXTRA_BRANDS == EDITORIAL_ROUTE_EXTRA_BRANDS, "the flag that looks at extra brands");
_Static_assert(POSTING_ROUTE_KINDS == CALENDAR_KIND_MAX + 1, "a route names every kind of event");

static bool channel_enabled_with_override(const drafting_state *state, uint8_t channel,
                                          const drafting_channel *override_channel) {
    if (channel < 1u || channel > DRAFTING_CHANNELS_CAP) return false;
    if (override_channel != NULL && override_channel->channel == channel) return override_channel->enabled == 1u;
    return state->channels[channel - 1u].used != 0 && state->channels[channel - 1u].enabled == 1u;
}

static bool event_is_publishable(const drafting_event *event) {
    if (event == NULL || event->used == 0 || event->has_core == 0) return false;
    return event->core.status == DRAFTING_STATUS_PUBLISHED && event->core.kind <= CALENDAR_KIND_MAX;
}

static posting_route_subject subject_of_event(const drafting_event *event, uint8_t channel,
                                              const char lang[EDITORIAL_LANG_BYTES]) {
    return (posting_route_subject){.channel = channel, .brand = event->core.brand, .extra_brands = event->core.extra_brands,
                                   .kind = event->core.kind, .is_named = event->name_len > 0 ? 1u : 0u,
                                   .lang = {lang[0], lang[1]}};
}

bool drafting_route_matches_with(const drafting_state *state, const drafting_route *route,
                                 const drafting_event *event, const drafting_channel *override_channel) {
    posting_route_subject subject;
    if (route == NULL || !event_is_publishable(event)) return false;
    if (!channel_enabled_with_override(state, route->channel, override_channel)) return false;
    subject = subject_of_event(event, route->channel, route->lang);
    return drafting_valid_lang(route->lang) && posting_route_matches(route, &subject);
}

bool drafting_route_matches(const drafting_state *state, const drafting_route *route, const drafting_event *event) {
    return drafting_route_matches_with(state, route, event, NULL);
}

static posting_route_subject subject_of_post(const drafting_state *state, const drafting_post *post) {
    drafting_slot slot = drafting_find_event_slot(state, post->event_id);
    if (slot.found) return subject_of_event(&state->events[slot.index], post->channel, post->lang);
    return (posting_route_subject){.channel = post->channel, .brand = post->brand, .kind = post->kind, .is_named = 1,
                                   .lang = {post->lang[0], post->lang[1]}};
}

bool drafting_post_matches_any_route(const drafting_state *state, const drafting_post *post,
                                     const drafting_route *override_route,
                                     const drafting_channel *override_channel) {
    posting_route_subject subject = subject_of_post(state, post);
    if (!channel_enabled_with_override(state, post->channel, override_channel)) return false;
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        const drafting_route *route = &state->routes[index];
        if (override_route != NULL && override_route->route_id == index + 1u) route = override_route;
        if (posting_route_matches(route, &subject)) return true;
    }
    return false;
}

static bool order_before(const drafting_event_order *left, const drafting_event_order *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    return memcmp(left->event_id, right->event_id, CALENDAR_ID_BYTES) < 0;
}

static void sort_event_order(drafting_event_order out[DRAFTING_EVENTS_CAP], size_t count) {
    for (size_t outer = 1; outer < count; outer++) {
        drafting_event_order item = out[outer];
        size_t inner = outer;
        while (inner > 0 && order_before(&item, &out[inner - 1u])) {
            out[inner] = out[inner - 1u];
            inner -= 1u;
        }
        out[inner] = item;
    }
}

size_t drafting_ordered_events(const drafting_state *state, drafting_event_order out[DRAFTING_EVENTS_CAP]) {
    size_t count = 0;
    for (uint16_t slot = 0; slot < DRAFTING_EVENTS_CAP; slot++) {
        const drafting_event *event = &state->events[slot];
        if (event->used == 0 || event->has_core == 0) continue;
        memset(&out[count], 0, sizeof out[count]);
        out[count].start_utc = event->core.start_utc;
        memcpy(out[count].event_id, event->event_id, CALENDAR_ID_BYTES);
        out[count].slot = slot;
        count += 1u;
    }
    sort_event_order(out, count);
    return count;
}

bool drafting_event_has_undrafted_route(const drafting_state *state, const drafting_event *event) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        if (!drafting_route_matches(state, &state->routes[index], event)) continue;
        if (!drafting_post_id(event->event_id, state->routes[index].channel,
                              state->routes[index].lang, post_id)) continue;
        if (!drafting_find_post_slot(state, post_id).found) return true;
    }
    return false;
}

static uint32_t wait_seconds_clamped(int64_t wait_s) {
    uint32_t result = CLOCKWAKE_DATA_MAX_S;
    if (wait_s <= 0) return 0;
    if (wait_s <= CLOCKWAKE_DATA_MAX_S) memcpy(&result, &wait_s, sizeof result);
    return result;
}

bool drafting_any_route_on(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        if (state->routes[index].used != 0 && state->routes[index].enabled != 0) return true;
    }
    return false;
}

uint32_t drafting_next_window_wait(const drafting_state *state, int64_t now_utc) {
    int64_t window_s = (int64_t)drafting_window_days(state) * DRAFTING_SECONDS_PER_DAY;
    int64_t best = 0;
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        const drafting_event *event = &state->events[index];
        int64_t diff = 0;
        if (!safe_future_diff(now_utc, event->core.start_utc, &diff) || diff <= window_s) continue;
        if (!drafting_event_has_undrafted_route(state, event)) continue;
        if (best == 0 || diff - window_s < best) best = diff - window_s;
    }
    return wait_seconds_clamped(best);
}
