#ifndef SYSTEMS_TRADE_MIX_TALLY_TALLY_H
#define SYSTEMS_TRADE_MIX_TALLY_TALLY_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    TALLY_POS_PUT_CATEGORY = 0,
    TALLY_POS_CATEGORIES_COMPLETE = 1,
    TALLY_POS_PULL_COMPLETE = 2,
    TALLY_STAFF_SHIFTS_ROW_SET = 3,
    TALLY_STAFF_SHIFTS_ROW_DROPPED = 4,
    TALLY_STAFF_SHIFTS_EVENT_FROZEN = 5,
    TALLY_CALENDAR_EVENT_SET = 6,
    TALLY_CALENDAR_EVENT_REMOVED = 7,
    TALLY_CALENDAR_EVENT_SERIES_SET = 8,
    TALLY_CALENDAR_EVENT_NAMED = 9,
    TALLY_NOTIFY_OPENED = 10,
    TALLY_NOTIFY_REJECTED = 11,
    TALLY_MONEY_SALES_NIGHT_FIGURES = 12,
    TALLY_INVOICES_READING_SET = 13,
    TALLY_INVOICES_CORRECTED = 14,
    TALLY_KINDS = 15
};

typedef struct tally_saw {
    uint32_t saw[TALLY_KINDS];
    uint32_t reserved;
} tally_saw;

typedef struct tally_state {
    tally_saw saw;
} tally_state;

extern const ev_module tally_module;

#endif
