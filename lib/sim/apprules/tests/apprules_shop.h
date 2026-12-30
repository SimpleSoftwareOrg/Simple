#ifndef LIB_SIM_APPRULES_TESTS_APPRULES_SHOP_H
#define LIB_SIM_APPRULES_TESTS_APPRULES_SHOP_H

#include "lib/sim/apprules/apprules.h"

enum { APPRULES_SHOP_ORDERS = 8, APPRULES_SHOP_MEMORY = 512 };

typedef enum { APPRULES_SHOP_OPENED = 1, APPRULES_SHOP_PAID, APPRULES_SHOP_CLOSED, APPRULES_SHOP_LOOKED } apprules_shop_kind;

typedef enum { APPRULES_SHOP_END = 0, APPRULES_SHOP_PAYMENTS, APPRULES_SHOP_ONCE, APPRULES_SHOP_RULES } apprules_shop_place;

typedef struct apprules_shop_fact {
    uint32_t order;
    uint32_t cents;
} apprules_shop_fact;

typedef struct apprules_shop_open {
    uint32_t orders[APPRULES_SHOP_ORDERS];
    uint32_t count;
    uint32_t seen;
} apprules_shop_open;

typedef struct apprules_shop_price {
    uint64_t paid;
    uint32_t order;
    uint32_t cents;
} apprules_shop_price;

typedef struct apprules_shop_prices {
    apprules_shop_price orders[APPRULES_SHOP_ORDERS];
    uint32_t count;
    uint32_t reserved;
} apprules_shop_prices;

extern const apprules_rule apprules_shop_table[APPRULES_SHOP_RULES];

__attribute__((warn_unused_result)) rawfile_record apprules_shop_record(uint64_t seq, apprules_shop_kind kind, const apprules_shop_fact *fact);

#endif
