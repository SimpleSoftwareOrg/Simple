#ifndef SYSTEMS_DEMO_SHOP_TILL_ORDERS_ORDERS_H
#define SYSTEMS_DEMO_SHOP_TILL_ORDERS_ORDERS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"

enum { ORDERS_MAX = 64, ORDERS_LINES_MAX = 20, ORDERS_PAYMENTS_MAX = 8 };

typedef struct orders_good {
    const char *name;
    uint32_t cents;
} orders_good;

typedef struct orders_line {
    uint32_t number;
    uint16_t good;
    uint16_t reserved;
} orders_line;

typedef struct orders_payment {
    uint32_t number;
    uint32_t cents;
    uint16_t state;
    uint16_t reserved;
} orders_payment;

typedef struct orders_order {
    uint32_t number;
    uint32_t last_line;
    uint16_t line_count;
    uint16_t payment_count;
    uint16_t is_closed;
    uint16_t reserved;
    orders_line lines[ORDERS_LINES_MAX];
    orders_payment payments[ORDERS_PAYMENTS_MAX];
} orders_order;

typedef struct orders_book {
    uint32_t last_order;
    uint32_t last_payment;
    orders_order orders[ORDERS_MAX];
} orders_book;

typedef struct orders_state {
    orders_book book;
} orders_state;

_Static_assert(sizeof(orders_order) == 272, "an order is 272 bytes");
_Static_assert(sizeof(orders_book) == 17416, "the orders are 17,416 bytes");

extern const ev_module orders_module;

__attribute__((warn_unused_result)) const orders_good *orders_good_at(uint32_t good);
__attribute__((warn_unused_result)) uint32_t orders_index(const orders_book *book, uint32_t number);
__attribute__((warn_unused_result)) const orders_order *orders_find(const orders_book *book, uint32_t number);
__attribute__((warn_unused_result)) uint32_t orders_price(const orders_order *order);
__attribute__((warn_unused_result)) uint32_t orders_held(const orders_order *order);

#endif
