#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static bool started_and_left(const money_venue_venue *state, const money_venue_span *span, const money_venue_held *entry) {
    if (entry->state != MONEY_VENUE_ENTRY_FROZEN) return false;
    if (entry->start_utc < span->from_utc || entry->start_utc >= span->to_utc) return false;
    return !money_venue_shifts_known_event(money_venue_event_of(state, entry->identity));
}

bool money_venue_shifts_left_next(const money_venue_venue *state, const money_venue_span *span, uint32_t *place,
                                  money_venue_shifts_event *out) {
    if (state == NULL || span == NULL || place == NULL || out == NULL) return false;
    while (*place < MONEY_VENUE_ROSTER_EVENTS_CAP) {
        const money_venue_held *entry = &state->roster.event[*place];
        *place += 1;
        if (!started_and_left(state, span, entry)) continue;
        if (money_venue_shifts_event_of(state, entry->identity, out)) return true;
    }
    return false;
}
