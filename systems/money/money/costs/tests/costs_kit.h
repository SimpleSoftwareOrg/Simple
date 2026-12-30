#ifndef SYSTEMS_MONEY_MONEY_COSTS_TESTS_COSTS_KIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_TESTS_COSTS_KIT_H

#include <stdint.h>

#include "systems/money/money/costs/src/costs_glue.h"

enum {
    KIT_NOVEMBER_THURSDAY = 20776,
    KIT_THURSDAY = 20790,
    KIT_FRIDAY = 20791,
    KIT_SATURDAY = 20792,
    KIT_NEXT_THURSDAY = 20797,
    KIT_DECEMBER_FIRST = 20788,
    KIT_MONDAY_BIT = 1,
    KIT_THURSDAY_BIT = 8,
    KIT_FRIDAY_BIT = 16,
    KIT_SATURDAY_BIT = 32,
    KIT_JANUARY_FIRST = 20819,
    KIT_NOVEMBER_FIRST = 20758,
    KIT_EVERY_DAY = 127,
    KIT_POSITION = 4,
    KIT_NAME_BYTES = 11
};

extern const ev_head kit_head;

typedef struct kit_rate {
    uint32_t line;
    int32_t since;
    uint8_t series;
    uint8_t days;
    uint8_t none_days;
    uint8_t state;
    int64_t cents;
    uint32_t replaces;
    uint16_t vat;
    uint8_t estimated;
} kit_rate;

typedef struct kit_entry {
    uint32_t line;
    int32_t day;
    uint8_t event;
    uint8_t part;
    uint8_t state;
    int64_t cents;
    uint32_t replaces;
    uint16_t vat;
} kit_entry;

typedef struct kit_spot {
    uint32_t line;
    int32_t day;
    uint8_t event;
    uint8_t part;
} kit_spot;

typedef struct kit_crew {
    uint8_t series;
    uint8_t days;
    uint32_t people;
} kit_crew;

typedef struct kit_night {
    costs_event events[2];
    costs_shift shifts[4];
    costs_around around;
} kit_night;

void kit_fresh(costs_book *book);
void kit_book_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number);
__attribute__((warn_unused_result)) uint32_t kit_book_line(costs_book *book, uint8_t how);
__attribute__((warn_unused_result)) uint32_t kit_line_of(costs_book *book, uint8_t how, uint8_t result);
__attribute__((warn_unused_result)) uint32_t kit_rate_said(costs_book *book, kit_rate said);
__attribute__((warn_unused_result)) uint32_t kit_book_position(costs_book *book, uint32_t line, int32_t since, uint8_t state);
__attribute__((warn_unused_result)) uint32_t kit_usual(costs_book *book, uint32_t line, uint8_t series, uint32_t people);
__attribute__((warn_unused_result)) uint32_t kit_usual_on(costs_book *book, uint32_t line, const kit_crew *crew);
__attribute__((warn_unused_result)) uint32_t kit_income(costs_book *book, int32_t since, uint16_t door, uint32_t replaces);
__attribute__((warn_unused_result)) uint32_t kit_entry_said(costs_book *book, kit_entry said);
__attribute__((warn_unused_result)) uint32_t kit_book_bill(costs_book *book, uint32_t line, const money_costs_bill_row *rows, uint16_t count);
void kit_withdraw(costs_book *book, uint32_t line, uint32_t bill);
__attribute__((warn_unused_result)) money_costs_bill_row kit_book_row(int32_t day, uint8_t event, uint8_t part, int64_t cents);
void kit_night_clear(kit_night *night);
void kit_night_event(kit_night *night, uint8_t event, uint8_t series);
void kit_night_shift(kit_night *night, uint8_t event, uint32_t person, int64_t pay_cents);
__attribute__((warn_unused_result)) costs_source kit_source(const costs_book *book, const kit_night *night, const kit_spot *spot);

#endif
