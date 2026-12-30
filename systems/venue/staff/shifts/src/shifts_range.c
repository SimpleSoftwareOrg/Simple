#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct range_state {
    const shifts_reader *reader;
    const shifts_event *after;
    venue_calendar_span span;
    shifts_event *out;
    size_t cap;
    size_t count;
} range_state;

static int64_t event_night_start(const shifts_event *event) {
    return event->calendar == NULL ? event->start_utc : event->calendar->core.start_utc;
}

static bool event_before(const shifts_event *left, const shifts_event *right) {
    int64_t left_start = event_night_start(left);
    int64_t right_start = event_night_start(right);
    if (left_start != right_start) return left_start < right_start;
    return memcmp(left->identity, right->identity, STAFF_ID_BYTES) < 0;
}

static bool in_span(const venue_calendar_span *span, int64_t start_utc) {
    return start_utc >= span->from_utc && start_utc < span->to_utc;
}

static void insert_event(range_state *range, const shifts_event *added) {
    size_t place = range->count < range->cap ? range->count : range->cap;
    if (!in_span(&range->span, event_night_start(added))) return;
    if (range->after != NULL && !event_before(range->after, added)) return;
    while (place > 0 && event_before(added, &range->out[place - 1u])) {
        if (place < range->cap) range->out[place] = range->out[place - 1u];
        place--;
    }
    if (place < range->cap) range->out[place] = *added;
    range->count++;
}

static void take_calendar(range_state *range) {
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *known = venue_calendar_event_at(range->reader->calendar, index);
        shifts_event event;
        if (!shifts_known_event(known) || !in_span(&range->span, known->core.start_utc)) continue;
        if (shifts_event_of(range->reader, known->core.event_id, &event)) insert_event(range, &event);
    }
}

static void take_started_left(range_state *range) {
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &range->reader->roster->event[index];
        shifts_event event;
        if (entry->state != SHIFTS_ENTRY_FROZEN || !in_span(&range->span, entry->start_utc)) continue;
        if (shifts_known_event(venue_calendar_event(range->reader->calendar, entry->identity))) continue;
        if (shifts_event_of(range->reader, entry->identity, &event)) insert_event(range, &event);
    }
}

size_t shifts_events_after(const shifts_reader *reader, const shifts_range *range, shifts_event *out, size_t cap) {
    range_state state;
    if (!shifts_reader_ok(reader) || range == NULL) return 0;
    if ((out == NULL && cap != 0) || range->span.from_utc >= range->span.to_utc) return 0;
    memset(&state, 0, sizeof state);
    state.reader = reader;
    state.after = range->after;
    state.span = range->span;
    state.out = out;
    state.cap = cap;
    take_calendar(&state);
    take_started_left(&state);
    return state.count;
}

size_t shifts_events_between(const shifts_reader *reader, const venue_calendar_span *span, shifts_event *out,
                             size_t cap) {
    shifts_range range = {.after = NULL};
    if (span == NULL) return 0;
    range.span = *span;
    return shifts_events_after(reader, &range, out, cap);
}

typedef struct mine_state {
    const shifts_roster *roster;
    shifts_query query;
    shifts_person_shift *out;
    size_t cap;
    size_t count;
} mine_state;

static bool mine_before(const shifts_person_shift *left, const shifts_person_shift *right) {
    int order;
    if (left->shift.start_utc != right->shift.start_utc) return left->shift.start_utc < right->shift.start_utc;
    order = memcmp(left->event.identity, right->event.identity, STAFF_ID_BYTES);
    if (order != 0) return order < 0;
    if (left->shift.position != right->shift.position) return left->shift.position < right->shift.position;
    return left->shift.slot < right->shift.slot;
}

static void insert_mine(mine_state *mine, const shifts_person_shift *added) {
    size_t place = mine->count < mine->cap ? mine->count : mine->cap;
    while (place > 0 && mine_before(added, &mine->out[place - 1u])) {
        if (place < mine->cap) mine->out[place] = mine->out[place - 1u];
        place--;
    }
    if (place < mine->cap) mine->out[place] = *added;
    mine->count++;
}

static bool holds_row_of(const shifts_entry *entry, uint32_t person) {
    for (uint32_t index = 0; index < entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (entry->row[index].person == person) return true;
    }
    return false;
}

static void take_shifts_of(mine_state *mine, const shifts_event *event) {
    shifts_scope scope;
    shifts_walk walk;
    shifts_item item;
    shifts_person_shift found;
    shifts_scope_of(mine->roster, event, &scope);
    shifts_walk_start(&walk, &scope);
    while (shifts_walk_next(&walk, &item)) {
        if (item.person != mine->query.person) continue;
        found.event = *event;
        shifts_shift_of(&scope, &item, &found.shift);
        if (mine->query.after != NULL && !mine_before(mine->query.after, &found)) continue;
        if (found.shift.start_utc < mine->query.to_utc && found.shift.end_utc > mine->query.from_utc) {
            insert_mine(mine, &found);
        }
    }
}

static bool begins_in(const shifts_query *query, const shifts_event *event) {
    int64_t start = event_night_start(event);
    if (query->event_from_utc == 0 && query->event_to_utc == 0) return true;
    return start >= query->event_from_utc && start < query->event_to_utc;
}

static void take_entry(const shifts_reader *reader, mine_state *mine, const shifts_entry *entry) {
    shifts_event event;
    if (entry->state == SHIFTS_ENTRY_FREE || !holds_row_of(entry, mine->query.person)) return;
    if (!shifts_event_of(reader, entry->identity, &event) || event.state == SHIFTS_STATE_ORPHAN) return;
    if (!begins_in(&mine->query, &event)) return;
    take_shifts_of(mine, &event);
}

size_t shifts_of_person(const shifts_reader *reader, const shifts_query *query, shifts_person_shift *out, size_t cap) {
    mine_state mine = {.count = 0};
    if (!shifts_reader_ok(reader) || query == NULL || query->person == 0 || (out == NULL && cap != 0)) return 0;
    mine.roster = reader->roster;
    mine.query = *query;
    mine.out = out;
    mine.cap = cap;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) take_entry(reader, &mine, &reader->roster->event[index]);
    return mine.count;
}
