#ifndef SYSTEMS_MONEY_MONEY_CATALOG_MONEY_INCOME_H
#define SYSTEMS_MONEY_MONEY_CATALOG_MONEY_INCOME_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { MONEY_NIGHT_INCOME_BYTES = 56, MONEY_NIGHT_VISITORS_BYTES = 8, MONEY_ANSWERED_INCOME_BYTES = 64 };

typedef struct money_sales_night_income {
    call_request call;
    int32_t night;
    uint32_t visitors;
    int64_t bar_cents;
    int64_t door_cents;
} money_sales_night_income;

typedef struct money_sales_night_visitors {
    int32_t night;
    uint32_t visitors;
} money_sales_night_visitors;

typedef struct money_answered_income {
    call_request call;
    int64_t before_bar_cents;
    int64_t before_door_cents;
    int32_t night;
    uint32_t before_visitors;
    uint8_t outcome;
    uint8_t reason;
    uint8_t before_source;
    uint8_t reserved[5];
} money_answered_income;

_Static_assert(sizeof(money_sales_night_income) == MONEY_NIGHT_INCOME_BYTES, "money.sales_put_night_income is 56 bytes");
_Static_assert(offsetof(money_sales_night_income, night) == 32, "money_sales_night_income.night is at 32");
_Static_assert(offsetof(money_sales_night_income, bar_cents) == 40, "money_sales_night_income.bar_cents is at 40");
_Static_assert(sizeof(money_sales_night_visitors) == MONEY_NIGHT_VISITORS_BYTES, "a night's visitors are 8 bytes");
_Static_assert(sizeof(money_answered_income) == MONEY_ANSWERED_INCOME_BYTES, "money.answered_income is 64 bytes");
_Static_assert(offsetof(money_answered_income, night) == 48, "money_answered_income.night is at 48");
_Static_assert(offsetof(money_answered_income, reserved) == 59, "money_answered_income.reserved is at 59");

extern const ev_entry money_sales_put_night_income_entry;
extern const ev_entry money_sales_night_visitors_set_entry;
extern const ev_entry money_answered_income_entry;

#endif
