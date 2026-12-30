#ifndef LIB_SIM_LANDLINE_LANDLINE_NOTES_H
#define LIB_SIM_LANDLINE_LANDLINE_NOTES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"

enum { ORDER_WORLD_RECORDS = 65536 };

typedef struct order_world_record {
    uint64_t seq;
    uint16_t kind;
    uint8_t what;
    uint8_t why;
    uint32_t change;
    uint32_t number;
    uint32_t project;
} order_world_record;

void order_notes_clear(void);
__attribute__((warn_unused_result)) bool order_notes_take(const evhost_delivery *delivery);
__attribute__((warn_unused_result)) uint32_t order_world_count(void);
__attribute__((warn_unused_result)) const order_world_record *order_world_at(uint32_t index);

#endif
