#ifndef SYSTEMS_MONEY_MONEY_NIGHT_SHEET_TESTS_NIGHT_SHEET_KIT_H
#define SYSTEMS_MONEY_MONEY_NIGHT_SHEET_TESTS_NIGHT_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/night_sheet/night_sheet.h"

enum {
    KIT_NIGHT = 20834,
    KIT_HOUR_S = 3600,
    KIT_POSITION_BAR = 1,
    KIT_POSITION_DOOR = 2,
    KIT_PERSON_IVO = 1,
    KIT_PERSON_MIRA = 2,
    KIT_ROW_DEFAULT_PAY = -2,
    KIT_JSON_BYTES = 16384
};

typedef struct kit_money {
    int64_t bar;
    int64_t door;
    int64_t other_register;
    int64_t cash;
    int64_t card;
    int64_t other_pay;
    int64_t tip;
} kit_money;

typedef struct kit_shift_spec {
    uint32_t event;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    int32_t pay_cents;
} kit_shift_spec;

void kit_reset(void);
money_venue_venue *kit_venue(void);
money_sales_shared_sales *kit_sales(void);
money_bank_bank *kit_bank(void);
bool kit_event(uint32_t number, int32_t night);
bool kit_position(uint8_t number, const char *name, int32_t pay_cents);
bool kit_person(uint32_t person, const char *name);
bool kit_shift(const kit_shift_spec *spec);
void kit_drop(uint32_t event, uint8_t position, uint8_t slot);
money_sales_shared_night *kit_night(int32_t night, uint8_t source, const kit_money *money);
void kit_taken_up_to(int32_t night);
void kit_terminal(int32_t night, int64_t tip_cents);
night_sheet_read kit_asked(int32_t night);
const char *kit_income(const night_sheet_read *read);
const char *kit_shifts(const night_sheet_read *read);
bool kit_says(const char *json, const char *words);
uint32_t kit_count(const char *json, const char *words);

#endif
