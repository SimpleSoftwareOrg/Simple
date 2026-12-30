#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_ORDER_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_ORDER_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    ORDER_KIT_CASES = 6,
    ORDER_KIT_STEPS = 4,
    ORDER_KIT_NOW_S = 1800000000,
    ORDER_KIT_DATE_KNOWN = 0,
    ORDER_KIT_DATE_LAST = 1,
    ORDER_KIT_DATE_OTHER = 2
};

typedef enum order_kit_way {
    ORDER_KIT_MOVED = 0,
    ORDER_KIT_CANCELLED = 1,
    ORDER_KIT_REMOVED = 2,
    ORDER_KIT_WAYS = 3
} order_kit_way;

typedef struct order_kit_step {
    uint64_t source_seq;
    int64_t time_us;
    uint32_t date;
    uint32_t reserved;
} order_kit_step;

__attribute__((warn_unused_result)) order_kit_step order_kit_at(uint32_t which, uint32_t place);
__attribute__((warn_unused_result)) order_kit_step order_kit_highest(uint32_t which, uint32_t place);
__attribute__((warn_unused_result)) bool order_kit_removes(const order_kit_step *step, order_kit_way way);
__attribute__((warn_unused_result)) calendar_event_set order_kit_event(const order_kit_step *step, order_kit_way way);

#endif
