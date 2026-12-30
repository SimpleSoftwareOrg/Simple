#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs/tests/costs_kit.h"

const ev_head kit_head = {.len = 0};

void kit_fresh(costs_book *book) {
    memset(book, 0, sizeof *book);
}

void kit_book_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number) {
    memset(identity, number, MONEY_COSTS_ID_BYTES);
}

static const ev_bytes kit_no_text = {.len = 0};

uint32_t kit_line_of(costs_book *book, uint8_t how, uint8_t result) {
    static const ev_bytes name = {.bytes = (const unsigned char *)"Lamp keeper", .len = KIT_NAME_BYTES};
    money_costs_line_added said = {.fact = book->last_fact + 1, .line = book->n_lines + 1, .how = how,
                                   .result = result, .name_bytes = KIT_NAME_BYTES};
    costs_book_on_line_added(book, &kit_head, &said, name);
    return said.line;
}

uint32_t kit_book_line(costs_book *book, uint8_t how) {
    return kit_line_of(book, how, MONEY_COSTS_IS_COST);
}

uint32_t kit_rate_said(costs_book *book, kit_rate said) {
    money_costs_rate_set fact = {.fact = book->last_fact + 1, .line = said.line, .since_day = said.since,
                                 .replaces = said.replaces, .amount_days = said.days, .none_days = said.none_days,
                                 .state = said.state != 0 ? said.state : MONEY_COSTS_RATE_IS_SET,
                                 .vat = said.vat, .estimated = said.estimated};
    if (said.series != 0) kit_book_id(fact.series, said.series);
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) fact.amounts[day] = said.cents;
    costs_book_on_rate_set(book, &kit_head, &fact, kit_no_text);
    return fact.fact;
}

uint32_t kit_book_position(costs_book *book, uint32_t line, int32_t since, uint8_t state) {
    money_costs_position_set said = {
        .fact = book->last_fact + 1, .line = line, .since_day = since, .position = KIT_POSITION, .state = state};
    costs_book_on_position_set(book, &kit_head, &said);
    return said.fact;
}

uint32_t kit_usual_on(costs_book *book, uint32_t line, const kit_crew *crew) {
    money_costs_usual_set said = {.fact = book->last_fact + 1, .line = line, .since_day = KIT_NOVEMBER_THURSDAY,
                                  .number = crew->people * MONEY_COSTS_QUARTERS, .days = crew->days,
                                  .state = MONEY_COSTS_USUAL_IS_SET};
    if (crew->series != 0) kit_book_id(said.series, crew->series);
    costs_book_on_usual_set(book, &kit_head, &said);
    return said.fact;
}

uint32_t kit_usual(costs_book *book, uint32_t line, uint8_t series, uint32_t people) {
    return kit_usual_on(book, line, &(kit_crew){series, KIT_EVERY_DAY, people});
}

uint32_t kit_income(costs_book *book, int32_t since, uint16_t door, uint32_t replaces) {
    money_costs_income_vat_set said = {.fact = book->last_fact + 1, .since_day = since, .replaces = replaces,
                                       .bar_vat = 900, .door_vat = door,
                                       .said = MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR,
                                       .state = MONEY_COSTS_INCOME_VAT_IS_SET};
    costs_book_on_income_vat_set(book, &kit_head, &said);
    return said.fact;
}

static void kit_touch(costs_book *book, uint32_t line, uint32_t fact) {
    if (line != 0 && line <= book->n_lines) book->line[line - 1].fact = fact;
    book->last_fact = fact;
}

uint32_t kit_entry_said(costs_book *book, kit_entry said) {
    money_costs_entry_set fact = {.fact = book->last_fact + 1, .line = said.line, .day = said.day, .replaces = said.replaces,
                                  .amount_cents = said.cents, .part = said.part, .vat = said.vat,
                                  .state = said.state != 0 ? said.state : MONEY_COSTS_ENTRY_REAL};
    if (said.event != 0) kit_book_id(fact.event, said.event);
    if (book->n_entries >= COSTS_ENTRIES_CAP) return fact.fact;
    book->entry[book->n_entries] = (costs_entry){.said = fact};
    book->n_entries++;
    kit_touch(book, said.line, fact.fact);
    return fact.fact;
}

uint32_t kit_book_bill(costs_book *book, uint32_t line, const money_costs_bill_row *rows, uint16_t count) {
    money_costs_bill_set said = {.fact = book->last_fact + 1, .line = line, .invoice = book->last_fact + 1, .count = count};
    costs_bill *bill;
    if (book->n_bills >= COSTS_BILLS_CAP || count > MONEY_COSTS_ROWS_MAX) return said.fact;
    bill = &book->bill[book->n_bills];
    book->n_bills++;
    memset(bill, 0, sizeof *bill);
    for (uint16_t index = 0; index < count; index++) said.net_cents += rows[index].cents;
    memcpy(bill->rows, rows, (size_t)count * sizeof *rows);
    bill->said = said;
    kit_touch(book, line, said.fact);
    return said.fact;
}

void kit_withdraw(costs_book *book, uint32_t line, uint32_t bill) {
    for (uint32_t index = 0; index < book->n_bills; index++) {
        costs_bill *standing = &book->bill[index];
        if (standing->said.fact != bill || standing->said.line != line || standing->withdrawn_by != 0) continue;
        standing->withdrawn_by = book->last_fact + 1;
        kit_touch(book, line, standing->withdrawn_by);
        return;
    }
}

money_costs_bill_row kit_book_row(int32_t day, uint8_t event, uint8_t part, int64_t cents) {
    money_costs_bill_row row = {.day = day, .part = part, .cents = cents};
    if (event != 0) kit_book_id(row.event, event);
    return row;
}

void kit_night_clear(kit_night *night) {
    memset(night, 0, sizeof *night);
    night->around.events = night->events;
    night->around.shifts = night->shifts;
}

void kit_night_event(kit_night *night, uint8_t event, uint8_t series) {
    costs_event *added;
    if (night->around.n_events >= 2) return;
    added = &night->events[night->around.n_events];
    night->around.n_events++;
    kit_book_id(added->event, event);
    if (series != 0) kit_book_id(added->series, series);
}

void kit_night_shift(kit_night *night, uint8_t event, uint32_t person, int64_t pay_cents) {
    costs_shift *added;
    if (night->around.n_shifts >= 4) return;
    added = &night->shifts[night->around.n_shifts];
    night->around.n_shifts++;
    kit_book_id(added->event, event);
    added->person = person;
    added->pay_cents = pay_cents;
    added->has_pay = pay_cents >= 0;
    added->quarters = 24;
    added->position = KIT_POSITION;
}

costs_source kit_source(const costs_book *book, const kit_night *night, const kit_spot *spot) {
    costs_place place = {.line = spot->line, .day = spot->day, .part = spot->part};
    if (spot->event != 0) kit_book_id(place.event, spot->event);
    return costs_source_of(book, &place, &night->around);
}
