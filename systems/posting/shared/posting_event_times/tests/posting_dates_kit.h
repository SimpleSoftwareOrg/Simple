#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_DATES_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TIMES_TESTS_POSTING_DATES_KIT_H

#include <stdbool.h>
#include <stdint.h>

enum { DATES_KIT_EVENTS = 600, DATES_KIT_UPCOMING = 25, DATES_KIT_FACTS = 1200, DATES_KIT_NOW_S = 1800000000 };

typedef enum dates_kit_order {
    DATES_KIT_LOG = 0,
    DATES_KIT_ANY_EVENT = 1,
    DATES_KIT_ANY_FACT = 2
} dates_kit_order;

typedef struct dates_kit_fact {
    uint64_t source_seq;
    int64_t told_utc;
    int64_t end_utc;
    uint32_t number;
    bool is_set;
} dates_kit_fact;

__attribute__((warn_unused_result)) bool dates_kit_is_upcoming(uint32_t number);
__attribute__((warn_unused_result)) int64_t dates_kit_end(uint32_t number);
void dates_kit_start(dates_kit_order order, uint32_t seed);
__attribute__((warn_unused_result)) dates_kit_fact dates_kit_at(uint32_t index);

#endif
