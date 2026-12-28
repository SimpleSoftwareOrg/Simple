#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_PART_WORDS = 4, COSTS_NIGHT_PART_BITS = 64 };

typedef struct place_parts {
    uint64_t bits[COSTS_NIGHT_PART_WORDS];
} place_parts;

typedef struct stored_event {
    const uint8_t *event;
    int32_t day;
} stored_event;

static void note_part(place_parts *parts, uint8_t part) {
    parts->bits[part / COSTS_NIGHT_PART_BITS] |= (uint64_t)1 << (part % COSTS_NIGHT_PART_BITS);
}

static bool has_part(const place_parts *parts, uint32_t part) {
    return (parts->bits[part / COSTS_NIGHT_PART_BITS] >> (part % COSTS_NIGHT_PART_BITS) & 1) != 0;
}

static bool covers(const costs_place *place, const uint8_t event[MONEY_COSTS_ID_BYTES], int32_t day) {
    return costs_same_id(place->event, event) && (!costs_no_id(event) || place->day == day);
}

static void parts_of_entries(const costs_night_walk *walk, const costs_place *place, place_parts *parts) {
    const costs_picked *picked = walk->input->picked;
    for (uint32_t index = picked->entry_from[walk->line]; index < picked->entry_from[walk->line + 1]; index++) {
        const money_costs_entry_set *entry = &walk->input->book->entry[picked->entry[index]].said;
        if (covers(place, entry->event, entry->day)) note_part(parts, entry->part);
    }
}

static void parts_of_bills(const costs_night_walk *walk, const costs_place *place, place_parts *parts) {
    const costs_picked *picked = walk->input->picked;
    for (uint32_t index = picked->bill_from[walk->line]; index < picked->bill_from[walk->line + 1]; index++) {
        const costs_bill *bill = &walk->input->book->bill[picked->bill[index]];
        if (bill->withdrawn_by != 0) continue;
        for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++)
            if (covers(place, bill->rows[row].event, bill->rows[row].day)) note_part(parts, bill->rows[row].part);
    }
}

static void walk_place(const costs_night_walk *walk, costs_place *place, const costs_around *around) {
    place_parts parts = {{1}};
    parts_of_entries(walk, place, &parts);
    parts_of_bills(walk, place, &parts);
    for (uint32_t part = 0; part <= UINT8_MAX; part++) {
        costs_night_place found;
        if (!has_part(&parts, part)) continue;
        place->part = (uint8_t)part;
        found = (costs_night_place){.part = place->part, .source = costs_source_of(walk->input->book, place, around)};
        memcpy(found.event, place->event, sizeof found.event);
        if (found.source.from != COSTS_FROM_NOTHING) walk->visit(walk->context, &found);
    }
}

static costs_around around_of(const costs_night_walk *walk) {
    const costs_night_scratch *scratch = walk->scratch;
    const money_sales_shared_night *sales = money_sales_shared_night_of(walk->input->sales, walk->input->day);
    costs_income vat = costs_income_vat(walk->input->book, walk->input->day);
    bool gone = scratch->n_live == 0 && scratch->n_events != 0;
    costs_around around = {.events = scratch->events, .shifts = scratch->shifts, .gone = gone, .picked = walk->input->picked,
                           .n_events = gone ? scratch->n_events : scratch->n_live,
                           .n_shifts = gone ? scratch->n_shifts : scratch->n_live_shifts};
    if (sales == NULL || sales->source == MONEY_SOURCE_NONE) return around;
    if (sales->door_cents > MONEY_COSTS_CENTS_MAX || sales->door_cents < -MONEY_COSTS_CENTS_MAX) return around;
    if (sales->door_cents != 0 && (vat.said & MONEY_COSTS_INCOME_DOOR) == 0) return around;
    around.door_known = true;
    around.door_net_cents = sales->door_cents;
    if (sales->door_cents != 0) {
        int64_t whole = 10000 + (int64_t)vat.door_vat;
        int64_t scaled = sales->door_cents * 10000;
        around.door_net_cents = (scaled + (scaled < 0 ? -whole : whole) / 2) / whole;
    }
    return around;
}

static void walk_events(const costs_night_walk *walk) {
    costs_around around = around_of(walk);
    around.shifts = walk->scratch->shifts;
    around.n_shifts = walk->scratch->n_shifts;
    for (uint32_t index = 0; index < walk->scratch->n_events; index++) {
        costs_place place = {.line = walk->line, .day = walk->input->day};
        memcpy(place.event, walk->scratch->events[index].event, sizeof place.event);
        around.events = &walk->scratch->events[index];
        around.n_events = 1;
        around.gone = walk->scratch->cancelled[index];
        walk_place(walk, &place, &around);
    }
}

static int32_t night_of_left_event(const costs_night_walk *walk, const stored_event *stored) {
    money_venue_shifts_event *held = &walk->scratch->held;
    const money_venue_event *known = money_venue_event_of(walk->input->venue, stored->event);
    if (known != NULL && known->core.brand != 0) return money_venue_event_night(known);
    if (!money_venue_shifts_event_of(walk->input->venue, stored->event, held)) return stored->day;
    if (held->state != MONEY_VENUE_STATE_STARTED) return stored->day;
    return eutime_night(held->start_utc, MONEY_VENUE_UTC_OFFSET_S);
}

static bool listed(const costs_night_scratch *scratch, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < scratch->n_events; index++)
        if (costs_same_id(scratch->events[index].event, event)) return true;
    return false;
}

static bool names_left_event(const costs_night_walk *walk, const stored_event *stored) {
    if (stored->day != walk->input->day || costs_no_id(stored->event) || listed(walk->scratch, stored->event)) return false;
    return night_of_left_event(walk, stored) == walk->input->day;
}

typedef struct left_events {
    uint8_t event[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES];
    uint32_t count;
} left_events;

static void walk_left_event(const costs_night_walk *walk, left_events *seen, const stored_event *stored) {
    costs_place place = {.line = walk->line, .day = walk->input->day};
    costs_around around = around_of(walk);
    if (!names_left_event(walk, stored)) return;
    for (uint32_t index = 0; index < seen->count; index++)
        if (costs_same_id(seen->event[index], stored->event)) return;
    if (seen->count >= COSTS_NIGHT_EVENTS_CAP) {
        walk->scratch->over = true;
        return;
    }
    memcpy(seen->event[seen->count++], stored->event, MONEY_COSTS_ID_BYTES);
    memcpy(place.event, stored->event, sizeof place.event);
    around.n_events = 0;
    around.gone = true;
    walk_place(walk, &place, &around);
}

static void walk_left_events(const costs_night_walk *walk) {
    const costs_picked *picked = walk->input->picked;
    const costs_book *book = walk->input->book;
    left_events seen = {.count = 0};
    for (uint32_t index = picked->entry_from[walk->line]; index < picked->entry_from[walk->line + 1]; index++) {
        const money_costs_entry_set *entry = &book->entry[picked->entry[index]].said;
        walk_left_event(walk, &seen, &(stored_event){entry->event, entry->day});
    }
    for (uint32_t index = picked->bill_from[walk->line]; index < picked->bill_from[walk->line + 1]; index++) {
        const costs_bill *bill = &book->bill[picked->bill[index]];
        for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++)
            walk_left_event(walk, &seen, &(stored_event){bill->rows[row].event, bill->rows[row].day});
    }
}

void costs_night_walk_line(const costs_night_walk *walk) {
    uint8_t how;
    if (walk->line == 0 || walk->line > walk->input->book->n_lines || walk->line > COSTS_LINES_CAP) return;
    how = walk->input->book->line[walk->line - 1].how;
    if (how == MONEY_COSTS_PER_MONTH) return;
    if (how == MONEY_COSTS_PER_PERSON_EVENT) {
        walk_events(walk);
        walk_left_events(walk);
        return;
    }
    costs_around around = around_of(walk);
    costs_place place = {.line = walk->line, .day = walk->input->day};
    walk_place(walk, &place, &around);
}
