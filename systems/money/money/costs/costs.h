#ifndef SYSTEMS_MONEY_MONEY_COSTS_COSTS_H
#define SYSTEMS_MONEY_MONEY_COSTS_COSTS_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum { COSTS_UTC_OFFSET_S = 7200 };

typedef struct costs_state {
    costs_book book;
} costs_state;

_Static_assert(sizeof(costs_state) % EV_ALIGN == 0, "the state keeps 8-byte alignment");

extern const ev_module costs_module;

#endif
