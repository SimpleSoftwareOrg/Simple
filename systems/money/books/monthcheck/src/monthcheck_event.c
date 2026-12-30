#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static bool take_shift(const money_venue_shifts_shift *shift, monthcheck_staffing *result) {
    if (shift->person != 0) {
        result->staffed++;
        if (shift->pay_cents > 0) result->pay_cents += shift->pay_cents;
    }
    if ((shift->flags & STAFF_ROW_TIMES_FIXED) != 0) return false;
    result->unfixed++;
    return true;
}

static void take_event(const monthcheck_scope *scope, const money_venue_shifts_event *event, int32_t night, monthcheck_staffing *result) {
    money_venue_shifts_walk walk;
    money_venue_shifts_shift shift;
    uint32_t staffed_before = result->staffed;
    uint32_t unfixed_before = result->unfixed;
    bool unfixed = false;
    money_venue_shifts_open(scope->inputs->venue, event, &walk);
    while (money_venue_shifts_next(&walk, &shift)) {
        if (take_shift(&shift, result)) unfixed = true;
    }
    if (result->staffed != staffed_before) result->staffed_nights |= (uint32_t)1 << (night - scope->month);
    if (unfixed && (unfixed_before == 0 || night < result->unfixed_day)) result->unfixed_day = night;
}

static bool in_month(const monthcheck_scope *scope, int32_t night) {
    return night >= scope->month && night <= scope->last_day;
}

static void take_calendar(const monthcheck_scope *scope, monthcheck_staffing *result) {
    const money_venue_venue *venue = scope->inputs->venue;
    money_venue_shifts_event event;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(venue, index);
        int32_t night = money_venue_event_night(known);
        if (!in_month(scope, night)) continue;
        if (!money_venue_shifts_event_of(venue, known->core.event_id, &event)) continue;
        if (event.state != MONEY_VENUE_STATE_STARTED) take_event(scope, &event, night, result);
    }
}

static void take_started(const monthcheck_scope *scope, monthcheck_staffing *result) {
    const money_venue_venue *venue = scope->inputs->venue;
    money_venue_shifts_event event;
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &venue->roster.event[index];
        int32_t night;
        if (entry->state != MONEY_VENUE_ENTRY_FROZEN) continue;
        night = eutime_night(entry->start_utc, MONTHCHECK_UTC_OFFSET_S);
        if (!in_month(scope, night)) continue;
        if (money_venue_shifts_event_of(venue, entry->identity, &event) && event.state == MONEY_VENUE_STATE_STARTED) {
            take_event(scope, &event, night, result);
        }
    }
}

void monthcheck_staff_month(const monthcheck_scope *scope, monthcheck_staffing *result) {
    take_calendar(scope, result);
    take_started(scope, result);
}
