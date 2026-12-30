#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_PART_WORDS = 4, COSTS_NIGHT_PART_BITS = 64 };

typedef struct place_parts {
    uint64_t bits[COSTS_NIGHT_PART_WORDS];
} place_parts;

typedef struct stored_event {
    const uint8_t *event;
    int32_t day;
    uint32_t entries_before;
    uint32_t bills_before;
    uint32_t rows_before;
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
        place->part = part & UINT8_MAX;
        found = (costs_night_place){.part = place->part, .source = costs_source_of(walk->input->book, place, around)};
        memcpy(found.event, place->event, sizeof found.event);
        if (found.source.from != COSTS_FROM_NOTHING) walk->visit(walk->context, &found);
    }
}

static void know_the_door(const costs_night_input *input, costs_around *around) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(input->sales, input->day);
    costs_income vat = costs_income_vat(input->book, input->day);
    costs_night_till door;
    if (sales == NULL || sales->source == MONEY_SOURCE_NONE) return;
    if (sales->door_cents > MONEY_COSTS_CENTS_MAX || sales->door_cents < -MONEY_COSTS_CENTS_MAX) return;
    costs_night_take_till(&door, sales->door_cents, vat.door_vat, (vat.said & MONEY_COSTS_INCOME_DOOR) != 0);
    around->door_known = door.net_known;
    around->door_net_cents = door.net_cents;
}

static bool not_taken_place(const costs_night_input *input, const costs_night_scratch *scratch) {
    const money_sales_shared_night *sales;
    if (scratch->n_live != 0) return false;
    if (scratch->n_events != 0) return true;
    sales = money_sales_shared_night_of(input->sales, input->day);
    return sales == NULL || sales->source == MONEY_SOURCE_NONE;
}

static costs_around around_of(const costs_night_walk *walk) {
    const costs_night_scratch *scratch = walk->scratch;
    bool gone = not_taken_place(walk->input, scratch);
    costs_around around = {.events = scratch->events, .shifts = scratch->shifts, .gone = gone, .picked = walk->input->picked,
                           .n_events = gone ? scratch->n_events : scratch->n_live,
                           .n_shifts = gone ? scratch->n_shifts : scratch->n_live_shifts};
    know_the_door(walk->input, &around);
    return around;
}

static void walk_every_event(const costs_night_walk *walk) {
    costs_night_scratch *scratch = walk->scratch;
    costs_around around = around_of(walk);
    costs_night_cursor cursor = {.step = 0};
    while (costs_night_next_event(walk->input->venue, walk->input->day, &cursor, &scratch->met)) {
        costs_place place = {.line = walk->line, .day = walk->input->day};
        costs_event event = costs_night_event_met(scratch);
        if (!costs_night_wants(walk->input, event.event)) continue;
        memcpy(place.event, event.event, sizeof place.event);
        around.events = &event;
        around.n_events = 1;
        around.shifts = scratch->alone;
        around.n_shifts = costs_night_shifts_alone(walk->input, scratch);
        around.gone = scratch->met.cancelled;
        walk_place(walk, &place, &around);
    }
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

static bool left_the_calendar(const costs_night_walk *walk, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    money_venue_shifts_event *held = &walk->scratch->met.held;
    const money_venue_event *known = money_venue_event_of(walk->input->venue, event);
    if (known != NULL && known->core.brand != 0) return false;
    if (!money_venue_shifts_event_of(walk->input->venue, event, held)) return true;
    return held->state != MONEY_VENUE_STATE_STARTED;
}

static bool listed(const costs_night_scratch *scratch, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < scratch->n_events; index++)
        if (costs_same_id(scratch->events[index].event, event)) return true;
    return false;
}

typedef struct said_day {
    uint32_t fact;
    int32_t day;
} said_day;

static void newer_entry(const costs_night_walk *walk, const uint8_t event[MONEY_COSTS_ID_BYTES], said_day *newest) {
    const costs_picked *picked = walk->input->picked;
    for (uint32_t index = picked->entry_from[walk->line + 1]; index > picked->entry_from[walk->line]; index--) {
        const money_costs_entry_set *entry = &walk->input->book->entry[picked->entry[index - 1]].said;
        if (entry->state == MONEY_COSTS_ENTRY_TAKEN_BACK || !costs_same_id(entry->event, event)) continue;
        if (entry->fact > newest->fact) *newest = (said_day){entry->fact, entry->day};
        return;
    }
}

static bool newer_share(const costs_bill *bill, const uint8_t event[MONEY_COSTS_ID_BYTES], said_day *newest) {
    for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++) {
        if (!costs_same_id(bill->rows[row].event, event)) continue;
        if (bill->said.fact > newest->fact) *newest = (said_day){bill->said.fact, bill->rows[row].day};
        return true;
    }
    return false;
}

static int32_t stored_night(const costs_night_walk *walk, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    const costs_picked *picked = walk->input->picked;
    said_day newest = {.fact = 0, .day = -1};
    newer_entry(walk, event, &newest);
    for (uint32_t index = picked->bill_from[walk->line + 1]; index > picked->bill_from[walk->line]; index--)
        if (newer_share(&walk->input->book->bill[picked->bill[index - 1]], event, &newest)) break;
    return newest.day;
}

static bool entries_name(const costs_night_walk *walk, const stored_event *stored) {
    const costs_picked *picked = walk->input->picked;
    for (uint32_t index = picked->entry_from[walk->line]; index < stored->entries_before; index++) {
        const money_costs_entry_set *entry = &walk->input->book->entry[picked->entry[index]].said;
        if (entry->day == stored->day && costs_same_id(entry->event, stored->event)) return true;
    }
    return false;
}

static bool rows_name(const costs_bill *bill, uint32_t rows, const stored_event *stored) {
    for (uint32_t row = 0; row < rows && row < MONEY_COSTS_ROWS_MAX; row++)
        if (bill->rows[row].day == stored->day && costs_same_id(bill->rows[row].event, stored->event)) return true;
    return false;
}

static bool met_before(const costs_night_walk *walk, const stored_event *stored) {
    const costs_picked *picked = walk->input->picked;
    if (entries_name(walk, stored)) return true;
    for (uint32_t index = picked->bill_from[walk->line]; index < stored->bills_before; index++) {
        const costs_bill *bill = &walk->input->book->bill[picked->bill[index]];
        if (rows_name(bill, bill->said.count, stored)) return true;
    }
    if (stored->rows_before == 0) return false;
    return rows_name(&walk->input->book->bill[picked->bill[stored->bills_before]], stored->rows_before, stored);
}

static bool names_left_event(const costs_night_walk *walk, const stored_event *stored) {
    if (stored->day != walk->input->day || costs_no_id(stored->event) || listed(walk->scratch, stored->event)) return false;
    if (!costs_night_wants(walk->input, stored->event) || stored_night(walk, stored->event) != walk->input->day) return false;
    return left_the_calendar(walk, stored->event) && !met_before(walk, stored);
}

static void walk_left_event(const costs_night_walk *walk, const stored_event *stored) {
    costs_place place = {.line = walk->line, .day = walk->input->day};
    costs_around around;
    if (!names_left_event(walk, stored)) return;
    memcpy(place.event, stored->event, sizeof place.event);
    around = around_of(walk);
    around.n_events = 0;
    around.gone = true;
    walk_place(walk, &place, &around);
}

static void walk_left_rows(const costs_night_walk *walk, const costs_bill *bill, stored_event stored) {
    for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++) {
        stored.event = bill->rows[row].event;
        stored.day = bill->rows[row].day;
        stored.rows_before = row;
        walk_left_event(walk, &stored);
    }
}

static void walk_left_events(const costs_night_walk *walk) {
    const costs_picked *picked = walk->input->picked;
    const costs_book *book = walk->input->book;
    stored_event stored = {.bills_before = picked->bill_from[walk->line]};
    for (uint32_t index = picked->entry_from[walk->line]; index < picked->entry_from[walk->line + 1]; index++) {
        stored.event = book->entry[picked->entry[index]].said.event;
        stored.day = book->entry[picked->entry[index]].said.day;
        stored.entries_before = index;
        walk_left_event(walk, &stored);
    }
    stored.entries_before = picked->entry_from[walk->line + 1];
    for (uint32_t index = picked->bill_from[walk->line]; index < picked->bill_from[walk->line + 1]; index++) {
        stored.bills_before = index;
        walk_left_rows(walk, &book->bill[picked->bill[index]], stored);
    }
}

void costs_night_walk_line(const costs_night_walk *walk) {
    uint8_t how;
    if (walk->line == 0 || walk->line > walk->input->book->n_lines || walk->line > COSTS_LINES_CAP) return;
    how = walk->input->book->line[walk->line - 1].how;
    if (how == MONEY_COSTS_PER_MONTH) return;
    if (how == MONEY_COSTS_PER_PERSON_EVENT) {
        if (walk->scratch->over) walk_every_event(walk);
        else walk_events(walk);
        walk_left_events(walk);
        return;
    }
    costs_around around = around_of(walk);
    costs_place place = {.line = walk->line, .day = walk->input->day};
    walk_place(walk, &place, &around);
}

void costs_night_walk_month(const costs_night_walk *walk) {
    costs_around around = {.picked = walk->input->picked};
    costs_place place = {.line = walk->line, .day = walk->input->day};
    walk_place(walk, &place, &around);
}
