#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct freeze_run {
    const shifts_reader *reader;
    const venue_calendar_entry *after;
    uint32_t free_entries;
    uint32_t emitted;
    bool more;
} freeze_run;

static bool has_a_shift(const shifts_roster *roster, const shifts_entry *entry, const staff_frozen *fact) {
    shifts_scope scope;
    shifts_walk walk;
    shifts_item item;
    memset(&scope, 0, sizeof scope);
    scope.roster = roster;
    scope.entry = entry;
    scope.defaults = shifts_applying(roster, fact->series, fact->start_utc);
    scope.state = SHIFTS_STATE_PLANNED;
    shifts_walk_start(&walk, &scope);
    return shifts_walk_next(&walk, &item);
}

bool shifts_freezable(const shifts_reader *reader, const venue_calendar_entry *known, uint32_t free_entries,
                      staff_frozen *fact) {
    const shifts_entry *entry = shifts_entry_of(reader->roster, known->core.event_id);
    memset(fact, 0, sizeof *fact);
    fact->start_utc = known->core.start_utc;
    fact->end_utc = known->core.end_utc;
    if (entry != NULL && entry->state == SHIFTS_ENTRY_FROZEN) return false;
    if (entry == NULL && free_entries == 0) return false;
    memcpy(fact->event, known->core.event_id, STAFF_ID_BYTES);
    if (!venue_calendar_event_series(reader->calendar, known->core.event_id, fact->series)) {
        memset(fact->series, 0, sizeof fact->series);
    }
    return has_a_shift(reader->roster, entry, fact);
}

static bool entry_before(const venue_calendar_entry *left, const venue_calendar_entry *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, STAFF_ID_BYTES) < 0;
}

static bool in_span(const venue_calendar_span *span, int64_t start_utc) {
    return start_utc >= span->from_utc && start_utc < span->to_utc;
}

static bool next_freezable(const venue_calendar_span *span, freeze_run *run, staff_frozen *fact) {
    const venue_calendar_entry *chosen = NULL;
    staff_frozen candidate;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *known = venue_calendar_event_at(run->reader->calendar, index);
        if (!shifts_known_event(known) || !in_span(span, known->core.start_utc)) continue;
        if (run->after != NULL && !entry_before(run->after, known)) continue;
        if (chosen != NULL && !entry_before(known, chosen)) continue;
        if (!shifts_freezable(run->reader, known, run->free_entries, &candidate)) continue;
        chosen = known;
        *fact = candidate;
    }
    run->after = chosen;
    return chosen != NULL;
}

static bool another_freezable(const venue_calendar_span *span, const freeze_run *run) {
    staff_frozen candidate;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *known = venue_calendar_event_at(run->reader->calendar, index);
        if (!shifts_known_event(known) || !in_span(span, known->core.start_utc)) continue;
        if (run->after != NULL && !entry_before(run->after, known)) continue;
        if (shifts_freezable(run->reader, known, run->free_entries, &candidate)) return true;
    }
    return false;
}

static bool freeze_due(const venue_calendar_span *span, freeze_run *run, ev_out *out) {
    staff_frozen fact;
    while (run->emitted < SHIFTS_FREEZE_PER_TICK && next_freezable(span, run, &fact)) {
        if (!shifts_emit_event_frozen(out, &fact)) return false;
        if (shifts_entry_of(run->reader->roster, fact.event) == NULL) run->free_entries--;
        run->emitted++;
    }
    return run->emitted == SHIFTS_FREEZE_PER_TICK && another_freezable(span, run);
}

void shifts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    shifts_reader reader = {.roster = shifts_read_roster(view), .calendar = shifts_read_calendar(view)};
    freeze_run run = {.reader = &reader};
    clockwake_need need = {.seconds = 1, .data_time = false};
    venue_calendar_span span;
    int64_t now;
    if (reader.roster == NULL || reader.calendar == NULL) return;
    if (!ev_time_known(head)) {
        clockwake_after_tick(out, STAFF_CLOCK_WAKE, clockwake_data(0, false), event);
        return;
    }
    now = shifts_seconds_of(head->time_us);
    run.free_entries = shifts_free_entries(reader.roster);
    span = shifts_freeze_span(now);
    run.more = freeze_due(&span, &run, out);
    if (!run.more) need = shifts_next_start(reader.calendar, now);
    clockwake_after_tick(out, STAFF_CLOCK_WAKE, need, event);
}
