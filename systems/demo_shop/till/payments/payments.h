#ifndef SYSTEMS_DEMO_SHOP_TILL_PAYMENTS_PAYMENTS_H
#define SYSTEMS_DEMO_SHOP_TILL_PAYMENTS_PAYMENTS_H

#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"

enum {
    PAYMENTS_MAX = 512,
    PAYMENTS_LIMIT_S = 590,
    PAYMENTS_ASK_WAIT_S = 10,
    PAYMENTS_OUT_MAX = 8,
    PAYMENTS_TICK_ENDS = 64,
    PAYMENTS_BUDGET_MS = 10000,
    PAYMENTS_ANSWER_MAX = 4096
};

enum {
    PAYMENTS_PHASE_NEW = 1,
    PAYMENTS_PHASE_PAYING = 2,
    PAYMENTS_PHASE_DOUBT = 3,
    PAYMENTS_PHASE_ASKING = 4
};

typedef struct payments_item {
    uint32_t payment;
    uint32_t order;
    uint32_t cents;
    uint32_t age_s;
    uint32_t wait_s;
    uint8_t phase;
    uint8_t fresh_age;
    uint8_t fresh_wait;
    uint8_t reserved;
} payments_item;

typedef struct payments_book {
    uint32_t wake_s;
    uint32_t reserved;
    payments_item items[PAYMENTS_MAX];
} payments_book;

typedef struct payments_state {
    payments_book book;
} payments_state;

_Static_assert(sizeof(payments_item) == 24, "an open payment is 24 bytes");
_Static_assert(sizeof(payments_book) == 12296, "the open payments are 12,296 bytes");

extern const ev_module payments_module;
extern const clockwake_probe payments_clock_probe;

__attribute__((warn_unused_result)) clockwake_need payments_need(const payments_book *book);

#endif
