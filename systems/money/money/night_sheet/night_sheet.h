#ifndef SYSTEMS_MONEY_MONEY_NIGHT_SHEET_NIGHT_SHEET_H
#define SYSTEMS_MONEY_MONEY_NIGHT_SHEET_NIGHT_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    NIGHT_SHEET_NIGHT_MIN = 10957,
    NIGHT_SHEET_NIGHT_MAX = 47481,
    NIGHT_SHEET_EVENTS_PER_NIGHT = 4,
    NIGHT_SHEET_SHIFTS_PER_EVENT = 12,
    NIGHT_SHEET_SHIFTS_SHOWN = 40
};

typedef struct night_sheet_read {
    const money_sales_shared_sales *sales;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    int64_t now_utc;
    int32_t night;
    uint8_t reserved[4];
} night_sheet_read;

extern const rows_table night_sheet_income_table;
extern const rows_table night_sheet_shifts_table;

bool night_sheet_income_collect(const night_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);
bool night_sheet_shifts_collect(const night_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
