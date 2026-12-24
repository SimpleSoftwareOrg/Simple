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

bool week_watch_passed(const week_watch_state *state, int64_t week_start_utc, int64_t now_utc) {
    return week_watch_local_day(state, now_utc) >= week_watch_local_day(state, week_start_utc) + WEEK_WATCH_DAYS;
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

/* A free place, else the place of the event that starts first. */
static uint32_t week_watch_room(week_watch_state *state) {
    uint32_t first = 0;
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (event->has_core == 0 && event->name_len == 0) return index;
        if (event->start_utc < state->events[first].start_utc) first = index;
    }
    state->events_lost += 1u;
    return first;
}

static week_watch_event *week_watch_seat(week_watch_state *state, const uint8_t *event_id) {
    uint32_t slot = week_watch_slot(state, event_id);
    if (slot < WEEK_WATCH_EVENTS) return &state->events[slot];
    slot = week_watch_room(state);
    memset(&state->events[slot], 0, sizeof state->events[slot]);
    memcpy(state->events[slot].event_id, event_id, WEEK_WATCH_ID_BYTES);
    return &state->events[slot];
}

void week_watch_zone(week_watch_state *state, const posting_zone_setting *zone) {
    state->zone = *zone;
}

void week_watch_event_core(week_watch_state *state, const week_watch_event *core) {
    week_watch_event *seat = week_watch_seat(state, core->event_id);
    seat->start_utc = core->start_utc;
    seat->end_utc = core->end_utc;
    seat->status = core->status;
    seat->brand = core->brand;
    seat->has_core = 1u;
}

void week_watch_event_name(week_watch_state *state, const uint8_t event_id[WEEK_WATCH_ID_BYTES], const char *name,
                           uint32_t len) {
    week_watch_event *seat = week_watch_seat(state, event_id);
    uint32_t kept = len < WEEK_WATCH_NAME_MAX ? len : WEEK_WATCH_NAME_MAX;
    memset(seat->name, 0, sizeof seat->name);
    if (kept > 0) memcpy(seat->name, name, kept);
    seat->name_len = (uint8_t)kept;
}

void week_watch_event_removed(week_watch_state *state, const uint8_t event_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_slot(state, event_id);
    if (slot < WEEK_WATCH_EVENTS) memset(&state->events[slot], 0, sizeof state->events[slot]);
    memcpy(state->gone[state->next_gone++ % WEEK_WATCH_GONE], event_id, WEEK_WATCH_ID_BYTES);
}
