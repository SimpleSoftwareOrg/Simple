#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_QUARTER_SECONDS = 900 };
static const int32_t costs_night_half_divisor = 2;

bool costs_night_day_fits(int32_t day) {
    return day >= 0 && day <= COSTS_NIGHT_DAY_MAX;
}

static uint32_t quarters_of(const money_venue_shifts_shift *shift) {
    int64_t seconds = 0;
    if (__builtin_sub_overflow(shift->end_utc, shift->start_utc, &seconds) || seconds <= 0) return 0;
    if (seconds > (int64_t)COSTS_NIGHT_QUARTER_SECONDS * MONEY_COSTS_NUMBER_MAX) return 0;
    return ((seconds + COSTS_NIGHT_QUARTER_SECONDS / costs_night_half_divisor) / COSTS_NIGHT_QUARTER_SECONDS) & UINT32_MAX;
}

static costs_shift shift_of(const money_venue_shifts_event *held, const money_venue_shifts_shift *seen) {
    costs_shift shift = {.person = seen->person, .position = seen->position, .quarters = quarters_of(seen),
                         .has_pay = seen->pay_cents >= 0};
    memcpy(shift.event, held->identity, sizeof shift.event);
    shift.pay_cents = shift.has_pay ? seen->pay_cents : 0;
    return shift;
}

static void add_shift(costs_night_scratch *scratch, const money_venue_shifts_shift *seen) {
    if (scratch->n_shifts >= COSTS_NIGHT_SHIFTS_CAP) {
        scratch->over = true;
        return;
    }
    scratch->shifts[scratch->n_shifts] = shift_of(&scratch->met.held, seen);
    scratch->n_shifts++;
}

uint32_t costs_night_shifts_alone(const costs_night_input *input, costs_night_scratch *scratch) {
    size_t count = money_venue_shifts_view(input->venue, &scratch->met.held, scratch->view, MONEY_VENUE_PER_EVENT);
    uint32_t staffed = 0;
    for (size_t index = 0; index < count && index < MONEY_VENUE_PER_EVENT; index++) {
        if (scratch->view[index].person == 0) continue;
        scratch->alone[staffed] = shift_of(&scratch->met.held, &scratch->view[index]);
        staffed++;
    }
    return staffed;
}

costs_event costs_night_event_met(const costs_night_scratch *scratch) {
    costs_event event;
    memcpy(event.event, scratch->met.held.identity, sizeof event.event);
    memcpy(event.series, scratch->met.held.series, sizeof event.series);
    return event;
}

static void add_event(const costs_night_input *input, costs_night_scratch *scratch) {
    size_t count;
    if (scratch->n_events >= COSTS_NIGHT_EVENTS_CAP) {
        scratch->over = true;
        return;
    }
    scratch->cancelled[scratch->n_events] = scratch->met.cancelled;
    scratch->events[scratch->n_events] = costs_night_event_met(scratch);
    scratch->n_events++;
    count = money_venue_shifts_view(input->venue, &scratch->met.held, scratch->view, MONEY_VENUE_PER_EVENT);
    for (size_t index = 0; index < count && index < MONEY_VENUE_PER_EVENT; index++)
        if (scratch->view[index].person != 0) add_shift(scratch, &scratch->view[index]);
}

bool costs_night_wants(const costs_night_input *input, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return input->only_event == NULL || costs_same_id(input->only_event, event);
}

void costs_night_gather(const costs_night_input *input, costs_night_scratch *scratch) {
    costs_night_cursor cursor = {.step = 0};
    scratch->n_events = 0;
    scratch->n_shifts = 0;
    scratch->n_live = 0;
    scratch->n_live_shifts = 0;
    scratch->over = false;
    while (costs_night_next_event(input->venue, input->day, &cursor, &scratch->met)) {
        if (!costs_night_wants(input, scratch->met.held.identity)) continue;
        add_event(input, scratch);
        if (scratch->met.cancelled) continue;
        scratch->n_live = scratch->n_events;
        scratch->n_live_shifts = scratch->n_shifts;
    }
}
