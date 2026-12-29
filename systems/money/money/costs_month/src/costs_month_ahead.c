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
