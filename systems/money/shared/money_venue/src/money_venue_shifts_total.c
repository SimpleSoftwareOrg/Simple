#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static bool in_span(const money_venue_span *span, int64_t start_utc) {
    return start_utc >= span->from_utc && start_utc < span->to_utc;
}

static void add_item(money_venue_shifts_total *total, const money_venue_shifts_item *item) {
    if ((item->flags & STAFF_ROW_TIMES_FIXED) == 0) total->unfixed++;
    if (item->person == 0) return;
    total->staffed++;
    if (item->pay_cents > 0) total->pay_cents += item->pay_cents;
}

static void add_event(const money_venue_venue *state, const uint8_t *identity, money_venue_shifts_total *total) {
    money_venue_shifts_event event;
    money_venue_shifts_scope scope;
    money_venue_shifts_walk walk;
    money_venue_shifts_item item;
    if (!money_venue_shifts_event_of(state, identity, &event)) return;
    money_venue_shifts_scope_of(&state->roster, &event, &scope);
    money_venue_shifts_walk_start(&walk, &scope);
    while (money_venue_shifts_walk_next(&walk, &item)) add_item(total, &item);
}

static bool has_started(const money_venue_venue *state, const uint8_t *identity) {
    const money_venue_held *entry = money_venue_shifts_entry_of(&state->roster, identity);
    return entry != NULL && entry->state == MONEY_VENUE_ENTRY_FROZEN;
}

static void add_planned(const money_venue_venue *state, const money_venue_span *span, money_venue_shifts_total *total) {
    for (uint32_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = &state->calendar.events[index];
        if (!money_venue_calendar_has_core(known) || !in_span(span, known->core.start_utc)) continue;
        if (!has_started(state, known->core.event_id)) add_event(state, known->core.event_id, total);
    }
}

static void add_started(const money_venue_venue *state, const money_venue_span *span, money_venue_shifts_total *total) {
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &state->roster.event[index];
        if (entry->state != MONEY_VENUE_ENTRY_FROZEN || !in_span(span, entry->start_utc)) continue;
        add_event(state, entry->identity, total);
    }
}

void money_venue_shifts_total_between(const money_venue_venue *state, const money_venue_span *span,
                                      money_venue_shifts_total *total) {
    if (total == NULL) return;
    memset(total, 0, sizeof *total);
    if (state == NULL || span == NULL) return;
    add_planned(state, span, total);
    add_started(state, span, total);
}
