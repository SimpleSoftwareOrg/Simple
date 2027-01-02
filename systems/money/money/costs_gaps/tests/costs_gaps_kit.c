#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

enum { GAPS_EVENING = 36000, GAPS_LENGTH = 21600, GAPS_CANCELLED = 3 };

costs_book gaps_book;
money_venue_venue gaps_venue;
money_sales_shared_sales gaps_sales;

static costs_month_scratch kit_scratch;
static costs_gaps kit_gaps;
static costs_month kit_month;

void gaps_kit_reset(void) {
    memset(&gaps_book, 0, sizeof gaps_book);
    memset(&gaps_venue, 0, sizeof gaps_venue);
    memset(&gaps_sales, 0, sizeof gaps_sales);
}

void gaps_id(uint8_t out[MONEY_COSTS_ID_BYTES], uint8_t number) {
    memset(out, number, MONEY_COSTS_ID_BYTES);
}

static uint32_t next_fact(void) {
    return ++gaps_book.last_fact;
}

uint32_t gaps_line(uint8_t how, uint8_t result, int32_t added_day) {
    costs_line *line = &gaps_book.line[gaps_book.n_lines];
    gaps_book.n_lines++;
    line->fact = next_fact();
    line->how = how;
    line->result = result;
    line->added_day = added_day;
    return gaps_book.n_lines;
}

void gaps_rate_add(uint32_t line, int32_t since, int64_t cents, uint8_t days) {
    money_costs_rate_set *rate = &gaps_book.rate[gaps_book.n_rates].said;
    gaps_book.n_rates++;
    rate->fact = next_fact();
    rate->line = line;
    rate->since_day = since;
    rate->amount_days = days;
    rate->state = MONEY_COSTS_RATE_IS_SET;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) rate->amounts[day] = cents;
}

uint32_t gaps_rate_from(uint32_t line, int32_t since, int64_t cents, uint8_t days) {
    gaps_rate_add(line, since, cents, days);
    return gaps_book.rate[gaps_book.n_rates - 1u].said.fact;
}

void gaps_rate_series(uint32_t fact, uint8_t series) {
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        if (gaps_book.rate[index].said.fact == fact) gaps_id(gaps_book.rate[index].said.series, series);
    }
}

void gaps_rate_est(uint32_t fact, uint16_t vat) {
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        if (gaps_book.rate[index].said.fact != fact) continue;
        gaps_book.rate[index].said.estimated = 1;
        gaps_book.rate[index].said.vat = vat;
    }
}

void gaps_rate_state(uint32_t fact, uint8_t state) {
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        if (gaps_book.rate[index].said.fact != fact) continue;
        gaps_book.rate[index].said.state = state;
        if (state == MONEY_COSTS_RATE_IS_ENDED) {
            gaps_book.rate[index].said.amount_days = 0;
            gaps_book.rate[index].said.none_days = 0;
        }
    }
}

void gaps_usual_add(uint32_t line, int32_t since, uint32_t number, uint8_t days) {
    money_costs_usual_set *usual = &gaps_book.usual[gaps_book.n_usual];
    gaps_book.n_usual++;
    usual->fact = next_fact();
    usual->line = line;
    usual->since_day = since;
    usual->number = number;
    usual->days = days;
    usual->state = MONEY_COSTS_USUAL_IS_SET;
}

uint32_t gaps_usual_from(uint32_t line, int32_t since, uint32_t number, uint8_t days) {
    gaps_usual_add(line, since, number, days);
    return gaps_book.usual[gaps_book.n_usual - 1u].fact;
}

void gaps_usual_series(uint32_t fact, uint8_t series) {
    for (uint32_t index = 0; index < gaps_book.n_usual; index++) {
        if (gaps_book.usual[index].fact == fact) gaps_id(gaps_book.usual[index].series, series);
    }
}

uint32_t gaps_position(uint32_t line, uint8_t position, int32_t since) {
    costs_position *pos = &gaps_book.position[gaps_book.n_positions];
    gaps_book.n_positions++;
    pos->fact = next_fact();
    pos->line = line;
    pos->position = position;
    pos->since_day = since;
    pos->state = MONEY_COSTS_POSITION_IS_SET;
    return pos->fact;
}

void gaps_entry_add(gaps_said given) {
    money_costs_entry_set *entry = &gaps_book.entry[gaps_book.n_entries].said;
    gaps_book.n_entries++;
    entry->fact = next_fact();
    entry->line = given.line;
    entry->day = given.day;
    entry->part = given.part;
    entry->state = given.state != 0 ? given.state : MONEY_COSTS_ENTRY_REAL;
    entry->amount_cents = given.cents;
    entry->vat = given.vat;
    if (given.event != 0) gaps_id(entry->event, given.event);
}

uint32_t gaps_entry(gaps_said given) {
    gaps_entry_add(given);
    return gaps_book.entry[gaps_book.n_entries - 1u].said.fact;
}

uint32_t gaps_bill(gaps_said given) {
    costs_bill *bill = &gaps_book.bill[gaps_book.n_bills];
    gaps_book.n_bills++;
    bill->said.fact = next_fact();
    bill->said.line = given.line;
    bill->said.count = 1;
    bill->said.net_cents = given.cents;
    bill->rows[0] = (money_costs_bill_row){.day = given.day, .part = given.part, .cents = given.cents};
    if (given.event != 0) gaps_id(bill->rows[0].event, given.event);
    return bill->said.fact;
}

void gaps_event(uint8_t number, int32_t day, uint8_t series) {
    money_venue_event *event = &gaps_venue.calendar.events[gaps_venue.calendar.n_events];
    gaps_venue.calendar.n_events++;
    event->used = 1;
    event->core.brand = 1;
    gaps_id(event->core.event_id, number);
    if (series != 0) gaps_id(event->series, series);
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + GAPS_EVENING;
    event->core.end_utc = event->core.start_utc + GAPS_LENGTH;
}

void gaps_cancel(uint8_t number) {
    uint8_t event_id[MONEY_COSTS_ID_BYTES];
    gaps_id(event_id, number);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        money_venue_event *event = &gaps_venue.calendar.events[index];
        if (event->used != 0 && memcmp(event->core.event_id, event_id, sizeof event_id) == 0) {
            event->core.status = GAPS_CANCELLED;
        }
    }
}

void gaps_sale(int32_t day, int64_t bar) {
    money_sales_shared_night *night = &gaps_sales.nights[gaps_sales.n_nights];
    gaps_sales.n_nights++;
    night->night = day;
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_cents = bar;
}

void gaps_day_said(int32_t day, uint8_t state) {
    uint32_t packed = (uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u + (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u);
    uint32_t slot = 0;
    while (slot < gaps_book.n_days && gaps_book.days[slot] / 2u != packed / 2u) slot++;
    if (slot == gaps_book.n_days) gaps_book.n_days++;
    gaps_book.days[slot] = core_at_most_u16(packed, UINT16_MAX);
}

static money_venue_held *held_of(uint8_t number) {
    uint8_t event_id[MONEY_COSTS_ID_BYTES];
    money_venue_held *held;
    gaps_id(event_id, number);
    for (uint32_t index = 0; index < gaps_venue.roster.n_events; index++) {
        if (memcmp(gaps_venue.roster.event[index].identity, event_id, sizeof event_id) == 0) {
            return &gaps_venue.roster.event[index];
        }
    }
    held = &gaps_venue.roster.event[gaps_venue.roster.n_events];
    gaps_venue.roster.n_events++;
    memcpy(held->identity, event_id, sizeof event_id);
    held->state = MONEY_VENUE_ENTRY_OPEN;
    return held;
}

void gaps_shift(uint8_t event, uint8_t position, uint32_t person, int32_t pay_cents) {
    money_venue_held *held = held_of(event);
    money_venue_row *row = &held->row[held->n_rows];
    if (held->n_rows >= MONEY_VENUE_PER_EVENT) return;
    held->n_rows++;
    row->position = position;
    row->slot = held->n_rows;
    row->flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED;
    row->person = person;
    row->pay_cents = pay_cents;
}

const costs_gaps *gaps_run(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                               .first = first, .tonight = tonight};
    costs_gaps_find(&input, &kit_scratch, &kit_gaps);
    return &kit_gaps;
}

const costs_month *gaps_month_run(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                               .goods = {.known = true}, .first = first, .tonight = tonight};
    costs_month_reckon(&input, &kit_scratch, &kit_month);
    return &kit_month;
}

const costs_gap *gaps_get(const costs_gaps *gaps, const char *key) {
    return costs_gaps_named(gaps, core_str_from_cstr(key));
}
