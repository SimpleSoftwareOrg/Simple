#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

enum { KIT_EVENING = 36000, KIT_LENGTH = 21600, KIT_CANCELLED = 3 };

costs_book kit_book;
money_venue_venue kit_venue;
money_sales_shared_sales kit_sales_state;

static costs_picked kit_picked;
static costs_night_scratch kit_scratch;
static costs_night kit_answer;

void costs_night_kit_reset(void) {
    memset(&kit_book, 0, sizeof kit_book);
    memset(&kit_venue, 0, sizeof kit_venue);
    memset(&kit_sales_state, 0, sizeof kit_sales_state);
}

void kit_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number) {
    memset(identity, number, MONEY_COSTS_ID_BYTES);
}

static uint32_t kit_fact(void) {
    return ++kit_book.last_fact;
}

uint32_t costs_night_kit_line(uint8_t how, uint8_t result) {
    costs_line *line = &kit_book.line[kit_book.n_lines];
    kit_book.n_lines++;
    line->how = how;
    line->result = result;
    line->fact = kit_fact();
    return kit_book.n_lines;
}

uint32_t kit_rate(uint32_t line, int64_t cents, uint16_t vat) {
    money_costs_rate_set *said = &kit_book.rate[kit_book.n_rates].said;
    kit_book.n_rates++;
    said->fact = kit_fact();
    said->line = line;
    said->since_day = KIT_SINCE;
    said->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    said->state = MONEY_COSTS_RATE_IS_SET;
    said->vat = vat;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) said->amounts[day] = cents;
    return said->fact;
}

uint32_t kit_position(uint32_t line, uint8_t position) {
    costs_position *said = &kit_book.position[kit_book.n_positions];
    kit_book.n_positions++;
    said->fact = kit_fact();
    said->line = line;
    said->since_day = KIT_SINCE;
    said->position = position;
    said->state = MONEY_COSTS_POSITION_IS_SET;
    return said->fact;
}

uint32_t kit_entry(kit_said given) {
    money_costs_entry_set *said = &kit_book.entry[kit_book.n_entries].said;
    kit_book.n_entries++;
    said->fact = kit_fact();
    said->line = given.line;
    said->day = given.day;
    said->part = given.part;
    said->state = given.state != 0 ? given.state : MONEY_COSTS_ENTRY_REAL;
    said->amount_cents = given.cents;
    if (given.event != 0) kit_id(said->event, given.event);
    return said->fact;
}

uint32_t kit_bill(kit_said given) {
    costs_bill *bill = &kit_book.bill[kit_book.n_bills];
    kit_book.n_bills++;
    bill->said.fact = kit_fact();
    bill->said.line = given.line;
    bill->said.count = 1;
    bill->said.net_cents = given.cents;
    bill->rows[0] = (money_costs_bill_row){.day = given.day, .part = given.part, .cents = given.cents};
    if (given.event != 0) kit_id(bill->rows[0].event, given.event);
    return bill->said.fact;
}

uint32_t kit_vat(uint16_t bar, uint16_t door, uint8_t said) {
    money_costs_income_vat_set *fact = &kit_book.income[kit_book.n_income];
    kit_book.n_income++;
    fact->fact = kit_fact();
    fact->since_day = KIT_SINCE;
    fact->bar_vat = bar;
    fact->door_vat = door;
    fact->said = said;
    fact->state = MONEY_COSTS_INCOME_VAT_IS_SET;
    return fact->fact;
}

void kit_salaried(uint32_t person) {
    money_costs_person_set *said = &kit_book.salaried[kit_book.n_salaried];
    kit_book.n_salaried++;
    said->fact = kit_fact();
    said->since_day = KIT_SINCE;
    said->whom = person;
    said->state = MONEY_COSTS_PERSON_IS_COVERED;
}

void kit_sales(int32_t day, int64_t bar, int64_t door, int64_t other) {
    money_sales_shared_night *night = &kit_sales_state.nights[kit_sales_state.n_nights];
    kit_sales_state.n_nights++;
    night->night = day;
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_cents = bar;
    night->door_cents = door;
    night->other_reg_cents = other;
}

static int64_t start_of(int32_t day) {
    return eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + KIT_EVENING;
}

static money_venue_event *kit_find(uint8_t number) {
    uint8_t identity[MONEY_COSTS_ID_BYTES];
    kit_id(identity, number);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        money_venue_event *event = &kit_venue.calendar.events[index];
        if (event->used != 0 && memcmp(event->core.event_id, identity, sizeof identity) == 0) return event;
    }
    return NULL;
}

void kit_event(uint8_t number, int32_t day, uint8_t series) {
    money_venue_event *event = &kit_venue.calendar.events[kit_venue.calendar.n_events];
    kit_venue.calendar.n_events++;
    event->used = 1;
    event->core.brand = 1;
    kit_id(event->core.event_id, number);
    if (series != 0) kit_id(event->series, series);
    kit_move(number, day);
}

void kit_move(uint8_t number, int32_t day) {
    money_venue_event *event = kit_find(number);
    if (event == NULL) return;
    event->core.start_utc = start_of(day);
    event->core.end_utc = start_of(day) + KIT_LENGTH;
}

void kit_cancel(uint8_t number) {
    money_venue_event *event = kit_find(number);
    if (event != NULL) event->core.status = KIT_CANCELLED;
}

void kit_drop(uint8_t number) {
    money_venue_event *event = kit_find(number);
    if (event != NULL) event->core.brand = 0;
}

static money_venue_held *kit_held(uint8_t number) {
    uint8_t identity[MONEY_COSTS_ID_BYTES];
    money_venue_held *held;
    kit_id(identity, number);
    for (uint32_t index = 0; index < kit_venue.roster.n_events; index++) {
        if (memcmp(kit_venue.roster.event[index].identity, identity, sizeof identity) == 0)
            return &kit_venue.roster.event[index];
    }
    held = &kit_venue.roster.event[kit_venue.roster.n_events];
    kit_venue.roster.n_events++;
    memcpy(held->identity, identity, sizeof identity);
    held->state = MONEY_VENUE_ENTRY_OPEN;
    return held;
}

void kit_shift(uint8_t event, uint8_t position, uint32_t person, int32_t pay_cents) {
    money_venue_held *held = kit_held(event);
    money_venue_row *row;
    if (held->n_rows >= MONEY_VENUE_PER_EVENT) return;
    row = &held->row[held->n_rows];
    held->n_rows++;
    row->position = position;
    row->slot = held->n_rows;
    row->flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED;
    row->person = person;
    row->pay_cents = pay_cents;
}

const costs_night *kit_reckon(int32_t day) {
    costs_night_input input = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state, .picked = &kit_picked, .day = day};
    costs_night_pick(&kit_book, day, &kit_picked);
    costs_night_reckon(&input, &kit_scratch, &kit_answer);
    return &kit_answer;
}

const costs_night_row *costs_night_kit_row(const costs_night *night, uint32_t line) {
    static const costs_night_row none;
    for (uint32_t index = 0; index < night->n_rows; index++)
        if (night->row[index].line == line) return &night->row[index];
    return &none;
}

size_t kit_places(int32_t day, uint32_t line, costs_night_place *out, size_t cap) {
    costs_night_input input = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state, .picked = &kit_picked, .day = day};
    costs_night_pick(&kit_book, day, &kit_picked);
    return costs_night_places(&input, &kit_scratch, line, &(costs_night_list){out, cap});
}
