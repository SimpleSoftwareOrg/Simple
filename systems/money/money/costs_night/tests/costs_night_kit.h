#ifndef SYSTEMS_MONEY_MONEY_COSTS_NIGHT_TESTS_COSTS_NIGHT_KIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_NIGHT_TESTS_COSTS_NIGHT_KIT_H

#include <stdint.h>

#include "systems/money/money/costs_night/costs_night.h"

enum { KIT_DAY = 20791, KIT_SINCE = 20700, KIT_BAR = 1, KIT_DOORMAN = 2, KIT_UNNAMED = 3, KIT_CLEANER = 4 };

typedef struct kit_said {
    uint32_t line;
    int32_t day;
    uint8_t event;
    uint8_t part;
    uint8_t state;
    int64_t cents;
} kit_said;

extern costs_book kit_book;
extern money_venue_venue kit_venue;
extern money_sales_shared_sales kit_sales_state;

void costs_night_kit_reset(void);
void kit_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number);
__attribute__((warn_unused_result)) uint32_t costs_night_kit_line(uint8_t how, uint8_t result);
__attribute__((warn_unused_result)) uint32_t kit_rate(uint32_t line, int64_t cents, uint16_t vat);
__attribute__((warn_unused_result)) uint32_t kit_position(uint32_t line, uint8_t position);
__attribute__((warn_unused_result)) uint32_t kit_entry(kit_said given);
__attribute__((warn_unused_result)) uint32_t kit_bill(kit_said given);
__attribute__((warn_unused_result)) uint32_t kit_vat(uint16_t bar, uint16_t door, uint8_t said);
void kit_salaried(uint32_t person);
void kit_sales(int32_t day, int64_t bar, int64_t door, int64_t other);
void kit_event(uint8_t number, int32_t day, uint8_t series);
void kit_move(uint8_t number, int32_t day);
void kit_cancel(uint8_t number);
void kit_drop(uint8_t number);
void kit_shift(uint8_t event, uint8_t position, uint32_t person, int32_t pay_cents);
__attribute__((warn_unused_result)) const costs_night *kit_reckon(int32_t day);
__attribute__((warn_unused_result)) const costs_night_row *costs_night_kit_row(const costs_night *night, uint32_t line);
__attribute__((warn_unused_result)) size_t kit_places(int32_t day, uint32_t line, costs_night_place *out, size_t cap);

#endif
