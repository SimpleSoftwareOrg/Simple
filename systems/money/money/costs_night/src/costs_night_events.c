#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_CANCELLED = 3 };
enum { COSTS_NIGHT_STEP_LIVE = 0, COSTS_NIGHT_STEP_LEFT, COSTS_NIGHT_STEP_CANCELLED, COSTS_NIGHT_STEP_DONE };

static bool next_in_calendar(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    while (cursor->place < MONEY_VENUE_EVENTS_CAP) {
        const money_venue_event *known = money_venue_event_at(venue, cursor->place);
        cursor->place++;
        if (known == NULL || money_venue_event_night(known) != day) continue;
        if ((known->core.status == COSTS_NIGHT_CANCELLED) != out->cancelled) continue;
        if (money_venue_shifts_event_of(venue, known->core.event_id, &out->held)) return true;
    }
    return false;
}

static bool next_left_the_calendar(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    money_venue_span span = {.from_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(day + 1, MONEY_VENUE_UTC_OFFSET_S)};
    return money_venue_shifts_left_next(venue, &span, &cursor->place, &out->held);
}

bool costs_night_next_event(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    if (!costs_night_day_fits(day)) return false;
    while (cursor->step < COSTS_NIGHT_STEP_DONE) {
        out->cancelled = cursor->step == COSTS_NIGHT_STEP_CANCELLED;
        if (cursor->step == COSTS_NIGHT_STEP_LEFT ? next_left_the_calendar(venue, day, cursor, out)
                                                  : next_in_calendar(venue, day, cursor, out)) {
            return true;
        }
        cursor->step++;
        cursor->place = 0;
    }
    return false;
}
