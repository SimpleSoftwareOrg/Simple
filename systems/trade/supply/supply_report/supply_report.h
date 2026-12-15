#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_SUPPLY_REPORT_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_SUPPLY_REPORT_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"

enum {
    SUPPLY_REPORT_ARENA_BYTES = 32768,
    SUPPLY_REPORT_TEXT_BYTES = 4096,
    SUPPLY_REPORT_NIGHTS_MAX = 62,
    SUPPLY_REPORT_ITEMS = 256,
    SUPPLY_REPORT_NET_SHARE = 5,
    SUPPLY_REPORT_GROSS_SHARE = 6,
    SUPPLY_REPORT_NO_UNIT = 0
};

enum { SUPPLY_REPORT_SHAPE_LINE = 1, SUPPLY_REPORT_KEY_TEXT = 1, SUPPLY_REPORT_KEY_NUMBER = 2, SUPPLY_REPORT_KEY_CENTS = 3 };

enum {
    SUPPLY_REPORT_PRICED = 1,
    SUPPLY_REPORT_NO_ARTICLE = 2,
    SUPPLY_REPORT_NO_PRICE = 4,
    SUPPLY_REPORT_TOO_LARGE = 8
};

typedef struct supply_report_item {
    uint32_t stock;
    uint16_t article;
    uint8_t supplier;
    uint8_t unit;
    uint8_t flags;
    uint8_t reserved[7];
    int64_t amount_milli;
    int64_t net_cents;
    int64_t gross_cents;
    int64_t unpriced_milli;
} supply_report_item;

typedef struct supply_report_night {
    int32_t night;
    uint8_t kept;
    uint8_t older;
    uint8_t partial;
    uint8_t has_sales;
    int64_t gross_cents;
    int64_t staff_cents;
    int64_t restock_cents;
    int64_t visitors_milli;
    uint32_t unpriced;
    uint32_t shifts;
} supply_report_night;

typedef struct supply_report_scratch {
    _Alignas(16) unsigned char arena[SUPPLY_REPORT_ARENA_BYTES];
    char text[SUPPLY_REPORT_TEXT_BYTES];
    supply_report_item items[SUPPLY_REPORT_ITEMS];
    supply_report_night nights[SUPPLY_REPORT_NIGHTS_MAX];
    uint32_t item_count;
    uint32_t night_count;
    uint32_t found;
    uint32_t older;
    uint32_t partial;
    uint32_t reserved;
} supply_report_scratch;

_Static_assert(sizeof(supply_report_item) == 48, "a report item is 48 bytes");
_Static_assert(sizeof(supply_report_night) == 48, "a report night is 48 bytes");

extern const ev_module supply_report_module;

#endif
