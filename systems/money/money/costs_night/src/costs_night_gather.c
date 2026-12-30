#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_CANCELLED = 3, COSTS_NIGHT_QUARTER_SECONDS = 900 };

bool costs_night_day_fits(int32_t day) {
    return day >= 0 && day <= COSTS_NIGHT_DAY_MAX;
}

static uint32_t quarters_of(const money_venue_shifts_shift *shift) {
    int64_t seconds = 0;
    if (__builtin_sub_overflow(shift->end_utc, shift->start_utc, &seconds) || seconds <= 0) return 0;
    if (seconds > (int64_t)COSTS_NIGHT_QUARTER_SECONDS * MONEY_COSTS_NUMBER_MAX) return 0;
    return ((seconds + COSTS_NIGHT_QUARTER_SECONDS / 2) / COSTS_NIGHT_QUARTER_SECONDS) & UINT32_MAX;
}

static void add_shift(costs_night_scratch *scratch, const money_venue_shifts_shift *seen) {
    costs_shift *shift;
    if (scratch->n_shifts >= COSTS_NIGHT_SHIFTS_CAP) {
        scratch->over = true;
        return;
    }
    shift = &scratch->shifts[scratch->n_shifts];
    scratch->n_shifts++;
    memset(shift, 0, sizeof *shift);
    memcpy(shift->event, scratch->held.identity, sizeof shift->event);
    shift->person = seen->person;
    shift->position = seen->position;
    shift->quarters = quarters_of(seen);
    shift->has_pay = seen->pay_cents >= 0;
    shift->pay_cents = shift->has_pay ? seen->pay_cents : 0;
}

static void leave_event_out(costs_night_scratch *scratch, bool cancelled) {
    scratch->over = true;
    if (!cancelled) scratch->live_event_left_out = true;
}

static void add_event(const costs_night_input *input, costs_night_scratch *scratch, bool cancelled) {
    costs_event *event;
    size_t count;
    if (scratch->n_events >= COSTS_NIGHT_EVENTS_CAP) {
        leave_event_out(scratch, cancelled);
        return;
    }
    scratch->cancelled[scratch->n_events] = cancelled;
    event = &scratch->events[scratch->n_events];
    scratch->n_events++;
    memcpy(event->event, scratch->held.identity, sizeof event->event);
    memcpy(event->series, scratch->held.series, sizeof event->series);
    count = money_venue_shifts_view(input->venue, &scratch->held, scratch->view, MONEY_VENUE_PER_EVENT);
    for (size_t index = 0; index < count && index < MONEY_VENUE_PER_EVENT; index++)
        if (scratch->view[index].person != 0) add_shift(scratch, &scratch->view[index]);
}

static void add_calendar(const costs_night_input *input, costs_night_scratch *scratch, bool cancelled) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(input->venue, index);
        if (known == NULL || money_venue_event_night(known) != input->day) continue;
        if ((known->core.status == COSTS_NIGHT_CANCELLED) != cancelled) continue;
        if (money_venue_shifts_event_of(input->venue, known->core.event_id, &scratch->held)) add_event(input, scratch, cancelled);
    }
}

static void add_left_the_calendar(const costs_night_input *input, costs_night_scratch *scratch) {
    size_t cap = sizeof scratch->found / sizeof scratch->found[0];
    money_venue_span span = {.from_utc = eutime_night_start_utc(input->day, MONEY_VENUE_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(input->day + 1, MONEY_VENUE_UTC_OFFSET_S)};
    size_t count = money_venue_shifts_events_between(input->venue, &span, scratch->found, cap);
    if (count > cap) leave_event_out(scratch, false);
    for (size_t index = 0; index < count && index < cap; index++) {
        if (scratch->found[index].calendar != NULL) continue;
        scratch->held = scratch->found[index];
        add_event(input, scratch, false);
    }
}

void costs_night_gather(const costs_night_input *input, costs_night_scratch *scratch) {
    scratch->n_events = 0;
    scratch->n_shifts = 0;
    scratch->over = false;
    scratch->live_event_left_out = false;
    add_calendar(input, scratch, false);
    add_left_the_calendar(input, scratch);
    scratch->n_live = scratch->n_events;
    scratch->n_live_shifts = scratch->n_shifts;
    add_calendar(input, scratch, true);
}
