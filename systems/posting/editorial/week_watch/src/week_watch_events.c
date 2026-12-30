#include <string.h>

#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"

bool week_watch_same_id(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, WEEK_WATCH_ID_BYTES) == 0;
}

bool week_watch_public(const week_watch_event *event) {
    return event->status == WEEK_WATCH_PUBLISHED || event->status == WEEK_WATCH_COMPLETED ||
           event->status == WEEK_WATCH_CANCELLED;
}

static int64_t week_watch_local_day(const week_watch_state *state, int64_t utc) {
    int64_t local = utc + posting_zone_offset_s(&state->zone, utc);
    return posting_zone_floor_div(local, POSTING_ZONE_SECONDS_PER_DAY);
}

bool week_watch_in_week(const week_watch_state *state, int64_t week_start_utc, int64_t event_start_utc) {
    int64_t first = week_watch_local_day(state, week_start_utc);
    int64_t day = week_watch_local_day(state, event_start_utc);
    return day >= first && day < first + WEEK_WATCH_DAYS;
}

bool week_watch_passed(const week_watch_state *state, const week_watch_span *span, int64_t now_utc) {
    if (week_watch_local_day(state, now_utc) < week_watch_local_day(state, span->start_utc) + WEEK_WATCH_DAYS) return false;
    return post_nights_is_over(post_nights_find(&state->names, span->post_id), now_utc);
}

bool week_watch_is_named(const week_watch_state *state, const uint8_t *post_id, const uint8_t *event_id) {
    return post_nights_place(post_nights_find(&state->names, post_id), event_id) < POST_NIGHTS_NONE;
}

static uint32_t week_watch_slot(const week_watch_state *state, const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        if (state->events[index].has_core == 0 && state->events[index].name_len == 0) continue;
        if (week_watch_same_id(state->events[index].event_id, event_id)) return index;
    }
    return WEEK_WATCH_EVENTS;
}

const week_watch_event *week_watch_current(const week_watch_state *state, const uint8_t *event_id) {
    uint32_t slot = week_watch_slot(state, event_id);
    return slot < WEEK_WATCH_EVENTS ? &state->events[slot] : NULL;
}

bool week_watch_was_removed(const week_watch_state *state, const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_GONE; index++) {
        if (week_watch_same_id(state->gone[index], event_id)) return true;
    }
    return false;
}

static bool week_watch_id_zero(const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_ID_BYTES; index++) {
        if (event_id[index] != 0u) return false;
    }
    return true;
}

static void week_watch_forget_gone(week_watch_state *state, const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_GONE; index++) {
        if (week_watch_same_id(state->gone[index], event_id)) memset(state->gone[index], 0, WEEK_WATCH_ID_BYTES);
    }
}

static void week_watch_add_gone(week_watch_state *state, const uint8_t *event_id) {
    memcpy(state->gone[state->next_gone % WEEK_WATCH_GONE], event_id, WEEK_WATCH_ID_BYTES);
    state->next_gone += 1u;
}

enum { WEEK_WATCH_TIER_OVER = 0, WEEK_WATCH_TIER_NO_TIME = 1, WEEK_WATCH_TIER_AHEAD = 2 };

static uint32_t week_watch_tier(const week_watch_state *state, const week_watch_event *event) {
    if (event->has_core == 0u) return WEEK_WATCH_TIER_NO_TIME;
    return event->end_utc < posting_event_times_now(&state->times) ? WEEK_WATCH_TIER_OVER : WEEK_WATCH_TIER_AHEAD;
}

static bool week_watch_worse(const week_watch_state *state, const week_watch_event *left,
                             const week_watch_event *right) {
    uint32_t left_tier = week_watch_tier(state, left);
    uint32_t right_tier = week_watch_tier(state, right);
    if (left_tier != right_tier) return left_tier < right_tier;
    if (left_tier == WEEK_WATCH_TIER_OVER) return left->end_utc < right->end_utc;
    return left->start_utc > right->start_utc;
}

static uint32_t week_watch_room(week_watch_state *state, const week_watch_event *incoming) {
    uint32_t worst = WEEK_WATCH_EVENTS;
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (event->has_core == 0u && event->name_len == 0u) return index;
        if (worst < WEEK_WATCH_EVENTS && !week_watch_worse(state, event, &state->events[worst])) continue;
        worst = index;
    }
    state->events_lost += 1u;
    if (week_watch_worse(state, incoming, &state->events[worst])) return WEEK_WATCH_EVENTS;
    return worst;
}

static week_watch_event *week_watch_seat(week_watch_state *state, const uint8_t *event_id,
                                         const week_watch_event *incoming) {
    uint32_t slot = week_watch_slot(state, event_id);
    if (slot < WEEK_WATCH_EVENTS) return &state->events[slot];
    slot = week_watch_room(state, incoming);
    if (slot >= WEEK_WATCH_EVENTS) return NULL;
    memset(&state->events[slot], 0, sizeof state->events[slot]);
    memcpy(state->events[slot].event_id, event_id, WEEK_WATCH_ID_BYTES);
    return &state->events[slot];
}

void week_watch_zone(week_watch_state *state, const posting_zone_setting *zone) {
    state->zone = *zone;
}

void week_watch_event_core(week_watch_state *state, const posting_event_fact *fact, const week_watch_event *core) {
    if (week_watch_id_zero(fact->event_id) || core->end_utc <= core->start_utc) return;
    posting_event_fact taken = *fact;
    taken.end_utc = core->end_utc;
    if (!posting_event_times_take(&state->times, &taken)) return;
    post_nights_note_end(&state->names, &state->times, fact->event_id);
    week_watch_forget_gone(state, fact->event_id);
    week_watch_event incoming = *core;
    incoming.has_core = 1u;
    week_watch_event *seat = week_watch_seat(state, fact->event_id, &incoming);
    if (seat == NULL) return;
    seat->start_utc = core->start_utc;
    seat->end_utc = core->end_utc;
    seat->status = core->status;
    seat->brand = core->brand;
    seat->has_core = 1u;
}

void week_watch_event_name(week_watch_state *state, const posting_event_fact *fact, const char *name, uint32_t len) {
    if (week_watch_id_zero(fact->event_id) || len > WEEK_WATCH_NAME_MAX || (name == NULL && len > 0u)) return;
    if (!posting_event_times_take(&state->times, fact)) return;
    week_watch_event incoming = {.has_core = 0u};
    week_watch_event *seat = week_watch_seat(state, fact->event_id, &incoming);
    if (seat == NULL) return;
    memset(seat->name, 0, sizeof seat->name);
    if (len > 0u) memcpy(seat->name, name, len);
    seat->name_len = len;
}

static void week_watch_take_core(week_watch_state *state, const uint8_t *event_id) {
    const uint32_t slot = week_watch_slot(state, event_id);
    if (slot >= WEEK_WATCH_EVENTS) return;
    const week_watch_event held = state->events[slot];
    memset(&state->events[slot], 0, sizeof state->events[slot]);
    if (!posting_event_times_holds(&state->times, event_id, POSTING_EVENT_NAME)) return;
    memcpy(state->events[slot].event_id, held.event_id, sizeof held.event_id);
    memcpy(state->events[slot].name, held.name, sizeof held.name);
    state->events[slot].name_len = held.name_len;
}

void week_watch_event_removed(week_watch_state *state, const posting_event_fact *fact) {
    if (week_watch_id_zero(fact->event_id)) return;
    if (!posting_event_times_take(&state->times, fact)) return;
    if (posting_event_times_holds(&state->times, fact->event_id, POSTING_EVENT_CORE)) return;
    week_watch_take_core(state, fact->event_id);
    week_watch_add_gone(state, fact->event_id);
}
