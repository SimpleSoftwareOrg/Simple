#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

enum { COSTS_MONTH_CANCELLED = 3 };

uint32_t costs_month_live_days_after(const costs_month_input *input, int32_t last) {
    uint32_t days = 0;
    int64_t from = (int64_t)input->tonight + 1;
    if (from < input->first) from = input->first;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(input->venue, index);
        int32_t night = known == NULL ? INT32_MIN : money_venue_event_night(known);
        if (night < from || night > last || known->core.status == COSTS_MONTH_CANCELLED) continue;
        days |= (uint32_t)1 << ((night - input->first) % COSTS_MONTH_NIGHTS_CAP);
    }
    return days;
}

static bool entered(uint8_t from) {
    return from == COSTS_FROM_ENTRY || from == COSTS_FROM_BILL;
}

static void add_entered(costs_month *out, const costs_night_row *row, uint8_t from, int64_t cents) {
    if (entered(from)) costs_month_add(out, row->below ? &out->ahead_below_cents : &out->ahead_cents, cents);
}

static void add_places(const costs_night_input *one, costs_month_scratch *scratch, costs_month *out, const costs_night_row *row) {
    costs_night_list list = {scratch->place, COSTS_MONTH_PLACES_CAP};
    size_t count = costs_night_places(one, &scratch->gathered, row->line, &list);
    if (count > COSTS_MONTH_PLACES_CAP) out->gaps |= COSTS_MONTH_GAP_LIMIT;
    for (size_t index = 0; index < count && index < COSTS_MONTH_PLACES_CAP; index++) {
        const costs_source *source = &scratch->place[index].source;
        if (source->counted) add_entered(out, row, source->from, source->cents);
    }
}

void costs_month_take_ahead(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out, int32_t day) {
    costs_night_input one = {input->book, input->venue, input->sales, &scratch->picked, day};
    costs_night_reckon(&one, &scratch->gathered, &scratch->reckoned);
    for (uint32_t index = 0; index < scratch->reckoned.n_rows; index++) {
        const costs_night_row *row = &scratch->reckoned.row[index];
        if (row->why == COSTS_NIGHT_WHY_OVERFLOW) out->gaps |= COSTS_MONTH_GAP_OVERFLOW;
        if (row->from == COSTS_NIGHT_FROM_SEVERAL) add_places(&one, scratch, out, row);
        else add_entered(out, row, row->from, row->cents);
    }
}
