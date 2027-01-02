#ifndef SYSTEMS_MONEY_MONEY_CATALOG_MONEY_FORECAST_H
#define SYSTEMS_MONEY_MONEY_CATALOG_MONEY_FORECAST_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    MONEY_FORECAST_PUT_BYTES = 80,
    MONEY_FORECAST_SET_BYTES = 48,
    MONEY_FORECAST_NIGHT_BYTES = 8,
    MONEY_FORECAST_REJECTED_BYTES = 8
};

typedef struct money_forecast_put {
    call_request call;
    int32_t night;
    uint8_t has;
    uint8_t reserved[3];
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} money_forecast_put;

typedef struct money_forecast_set {
    int32_t night;
    uint8_t has;
    uint8_t source;
    uint8_t reserved[2];
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} money_forecast_set;

typedef struct money_forecast_cleared {
    int32_t night;
    uint32_t reserved;
} money_forecast_cleared;

typedef struct money_forecast_rejected {
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} money_forecast_rejected;

_Static_assert(sizeof(money_forecast_put) == MONEY_FORECAST_PUT_BYTES, "money.forecast_put is 80 bytes");
_Static_assert(offsetof(money_forecast_put, night) == 32, "money_forecast_put.night is at 32");
_Static_assert(offsetof(money_forecast_put, low_cents) == 40, "money_forecast_put.low_cents is at 40");
_Static_assert(offsetof(money_forecast_put, door_cents) == 72, "money_forecast_put.door_cents is at 72");
_Static_assert(sizeof(money_forecast_set) == MONEY_FORECAST_SET_BYTES, "money.forecast_set is 48 bytes");
_Static_assert(offsetof(money_forecast_set, low_cents) == 8, "money_forecast_set.low_cents is at 8");
_Static_assert(sizeof(money_forecast_cleared) == MONEY_FORECAST_NIGHT_BYTES, "money.forecast_cleared is 8 bytes");
_Static_assert(sizeof(money_forecast_rejected) == MONEY_FORECAST_REJECTED_BYTES, "money.forecast_rejected is 8 bytes");

extern const ev_entry money_forecast_put_entry;
extern const ev_entry money_forecast_set_entry;
extern const ev_entry money_forecast_cleared_entry;
extern const ev_entry money_forecast_rejected_entry;

#endif
