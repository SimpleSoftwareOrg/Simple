#ifndef LIB_MOD_SWITCHES_TESTS_SWITCHES_SHOP_H
#define LIB_MOD_SWITCHES_TESTS_SWITCHES_SHOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { SWITCHES_SHOP_ORDERS = 32, SWITCHES_SHOP_PRICE = 1000, SWITCHES_SHOP_LESS = 900, SWITCHES_SHOP_COUNTRY = 1 };

enum {
    SWITCHES_SHOP_DECLARED = 4096,
    SWITCHES_SHOP_SET = 4097,
    SWITCHES_SHOP_ORDERED = 4098,
    SWITCHES_SHOP_PRICED = 4099,
    SWITCHES_SHOP_PAID = 4100,
    SWITCHES_SHOP_CHARGED = 4101
};

typedef struct switches_shop_ordered {
    uint64_t customer;
    uint64_t country;
} switches_shop_ordered;

typedef struct switches_shop_priced {
    uint64_t order;
    uint32_t cents;
    uint32_t less;
} switches_shop_priced;

typedef struct switches_shop_paid {
    uint64_t order;
} switches_shop_paid;

typedef struct switches_shop_charged {
    uint64_t order;
    uint32_t cents;
    uint32_t reserved;
} switches_shop_charged;

typedef struct switches_shop_state {
    switches_shop_priced orders[SWITCHES_SHOP_ORDERS];
} switches_shop_state;

extern const ev_catalog switches_shop_catalog;
extern const ev_module switches_shop_module;

void switches_shop_plant_leak(bool planted);

#endif
