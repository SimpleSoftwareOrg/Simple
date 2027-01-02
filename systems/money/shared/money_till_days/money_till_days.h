#ifndef SYSTEMS_MONEY_SHARED_MONEY_TILL_DAYS_MONEY_TILL_DAYS_H
#define SYSTEMS_MONEY_SHARED_MONEY_TILL_DAYS_MONEY_TILL_DAYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    MONEY_TILL_DAYS_CAP = 480,
    MONEY_TILL_DAYS_FIRST = 18262,
    MONEY_TILL_DAYS_MAX_OFFSET = 32767,
    MONEY_TILL_DAYS_STATES = 2,
    MONEY_TILL_DAYS_BYTES = 976
};

typedef struct money_till_days_table {
    uint32_t last_fact;
    uint32_t n_days;
    uint32_t n_refused;
    uint32_t reserved;
    uint16_t days[MONEY_TILL_DAYS_CAP];
} money_till_days_table;

typedef struct money_till_days_state {
    money_till_days_table table;
} money_till_days_state;

_Static_assert(offsetof(money_till_days_table, days) == 16, "money_till_days_table has no implicit padding");
_Static_assert(sizeof(money_till_days_table) == MONEY_TILL_DAYS_BYTES, "the day table is 976 bytes");
_Static_assert(sizeof(money_till_days_state) == MONEY_TILL_DAYS_BYTES, "the module state is the day table");

extern const ev_module money_till_days_module;

__attribute__((warn_unused_result)) bool money_till_day_is_till(const money_till_days_table *state, int32_t day);

#endif
