#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static const int64_t times_latest_utc = 253402300799;

static uint32_t time_at(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]) {
    for (uint32_t index = 0; index < SHIFTS_TIMES_CAP; index++) {
        const shifts_time *held = &roster->time[index];
        if (held->state != SHIFTS_TIME_FREE && shifts_same_id(held->identity, identity)) return index;
    }
    return SHIFTS_NOT_FOUND;
}

static uint32_t free_time(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_TIMES_CAP; index++) {
        if (roster->time[index].state == SHIFTS_TIME_FREE) return index;
    }
    return SHIFTS_NOT_FOUND;
}

static bool times_sound(const calendar_event_set *event) {
    return event->start_utc > 0 && event->end_utc >= event->start_utc && event->end_utc <= times_latest_utc;
}

static shifts_entry *open_entry(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = shifts_entry_at(state, identity);
    if (index == SHIFTS_NOT_FOUND || state->event[index].state != SHIFTS_ENTRY_OPEN) return NULL;
    return &state->event[index];
}

static bool ends_before(const shifts_time *left, const shifts_time *right) {
    if (left->end_utc != right->end_utc) return left->end_utc < right->end_utc;
    return memcmp(left->identity, right->identity, STAFF_ID_BYTES) < 0;
}

static uint32_t oldest_over(shifts_roster *state, int64_t now_utc, bool with_shifts) {
    uint32_t best = SHIFTS_NOT_FOUND;
    for (uint32_t index = 0; index < SHIFTS_TIMES_CAP; index++) {
        const shifts_time *held = &state->time[index];
        if (held->end_utc > now_utc || (best != SHIFTS_NOT_FOUND && !ends_before(held, &state->time[best]))) continue;
        if (with_shifts || open_entry(state, held->identity) == NULL) best = index;
    }
    return best;
}

static void mark_over(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    shifts_entry *entry = open_entry(state, identity);
    if (entry != NULL) entry->night_over = 1;
}

static uint32_t place_of_the_oldest(shifts_roster *state, int64_t now_utc) {
    uint32_t index = oldest_over(state, now_utc, false);
    if (index == SHIFTS_NOT_FOUND) index = oldest_over(state, now_utc, true);
    if (index != SHIFTS_NOT_FOUND) mark_over(state, state->time[index].identity);
    return index;
}

static uint32_t place_for(shifts_roster *state, const calendar_event_set *event, int64_t now_utc) {
    uint32_t index = time_at(state, event->event_id);
    if (index == SHIFTS_NOT_FOUND) index = free_time(state);
    if (index != SHIFTS_NOT_FOUND) return index;
    if (event->end_utc > now_utc) return place_of_the_oldest(state, now_utc);
    mark_over(state, event->event_id);
    return SHIFTS_NOT_FOUND;
}

static void forget_times(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = time_at(state, identity);
    if (index != SHIFTS_NOT_FOUND) memset(&state->time[index], 0, sizeof state->time[index]);
}

void shifts_roster_on_event_set(shifts_roster *state, const ev_head *head, const calendar_event_set *event) {
    shifts_entry *entry = open_entry(state, event->event_id);
    uint32_t index;
    if (entry != NULL) entry->night_over = 0;
    if (!times_sound(event)) {
        forget_times(state, event->event_id);
        return;
    }
    index = place_for(state, event, shifts_seconds_of(head->time_us));
    if (index == SHIFTS_NOT_FOUND) return;
    state->time[index] = (shifts_time){.start_utc = event->start_utc, .end_utc = event->end_utc, .state = SHIFTS_TIME_LISTED};
    memcpy(state->time[index].identity, event->event_id, STAFF_ID_BYTES);
}

void shifts_roster_on_event_removed(shifts_roster *state, const ev_head *head, const calendar_drop_event *event) {
    uint32_t index = time_at(state, event->event_id);
    (void)head;
    if (index == SHIFTS_NOT_FOUND) return;
    state->time[index].state = SHIFTS_TIME_REMOVED;
    if (open_entry(state, event->event_id) == NULL) forget_times(state, event->event_id);
}

void shifts_forget_removed(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = time_at(state, identity);
    if (index != SHIFTS_NOT_FOUND && state->time[index].state == SHIFTS_TIME_REMOVED) forget_times(state, identity);
}

uint8_t shifts_last_times(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES], venue_calendar_span *out) {
    const shifts_entry *entry;
    uint32_t index;
    if (out != NULL) *out = (venue_calendar_span){.from_utc = 0, .to_utc = 0};
    if (roster == NULL || identity == NULL || out == NULL) return SHIFTS_NIGHT_UNKNOWN;
    entry = shifts_entry_of(roster, identity);
    if (entry != NULL && entry->night_over != 0) return SHIFTS_NIGHT_OVER;
    index = time_at(roster, identity);
    if (index == SHIFTS_NOT_FOUND) return SHIFTS_NIGHT_UNKNOWN;
    *out = (venue_calendar_span){.from_utc = roster->time[index].start_utc, .to_utc = roster->time[index].end_utc};
    return SHIFTS_NIGHT_KNOWN;
}
