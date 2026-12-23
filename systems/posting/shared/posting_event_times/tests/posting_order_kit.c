#include "systems/posting/shared/posting_event_times/tests/posting_order_kit.h"

#include <string.h>

static const int64_t ORDER_KIT_NOW_US = (int64_t)ORDER_KIT_NOW_S * 1000000;
static const int64_t ORDER_KIT_YEAR_US = INT64_C(365) * 86400 * 1000000;

typedef struct order_kit_row {
    uint64_t source_seq;
    int64_t years;
    int64_t seconds;
    uint32_t date;
    uint32_t imported;
} order_kit_row;

static const order_kit_row order_kit_rows[ORDER_KIT_CASES][ORDER_KIT_STEPS] = {
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {120, 0, 2, ORDER_KIT_DATE_LAST, 0},
     {110, 0, 1, ORDER_KIT_DATE_OTHER, 0}, {90, 0, 3, ORDER_KIT_DATE_OTHER, 0}},
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {110, 50, 0, ORDER_KIT_DATE_KNOWN, 0},
     {120, 0, 2, ORDER_KIT_DATE_LAST, 0}, {90, 60, 0, ORDER_KIT_DATE_OTHER, 0}},
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {110, 50, 0, ORDER_KIT_DATE_OTHER, 0},
     {120, 0, 2, ORDER_KIT_DATE_LAST, 0}, {90, 0, 3, ORDER_KIT_DATE_OTHER, 0}},
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {110, 0, 1, ORDER_KIT_DATE_KNOWN, 0},
     {120, -1, 0, ORDER_KIT_DATE_LAST, 0}, {90, 0, 3, ORDER_KIT_DATE_OTHER, 0}},
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {120, 0, 0, ORDER_KIT_DATE_LAST, 1},
     {110, 0, 0, ORDER_KIT_DATE_OTHER, 1}, {90, 0, 3, ORDER_KIT_DATE_OTHER, 0}},
    {{100, 0, 0, ORDER_KIT_DATE_KNOWN, 0}, {120, 0, 0, ORDER_KIT_DATE_LAST, 0},
     {110, 0, 0, ORDER_KIT_DATE_OTHER, 0}, {90, 0, 0, ORDER_KIT_DATE_OTHER, 0}}};

order_kit_step order_kit_at(uint32_t which, uint32_t place) {
    const order_kit_row *row = &order_kit_rows[which][place];
    order_kit_step step = (order_kit_step){.source_seq = row->source_seq, .date = row->date};
    step.time_us = ORDER_KIT_NOW_US + row->years * ORDER_KIT_YEAR_US + row->seconds * 1000000;
    if (row->imported != 0) step.time_us = INT64_MIN;
    return step;
}

order_kit_step order_kit_highest(uint32_t which, uint32_t place) {
    uint32_t highest = 0;
    for (uint32_t index = 1; index <= place; index++) {
        if (order_kit_rows[which][index].source_seq > order_kit_rows[which][highest].source_seq) highest = index;
    }
    return order_kit_at(which, highest);
}

bool order_kit_removes(const order_kit_step *step, order_kit_way way) {
    return way == ORDER_KIT_REMOVED && step->date == ORDER_KIT_DATE_LAST;
}

calendar_event_set order_kit_event(const order_kit_step *step, order_kit_way way) {
    calendar_event_set event = {.brand = 1, .status = 1};
    event.start_utc = ORDER_KIT_NOW_S + ((int64_t)step->date + 2) * 86400;
    event.end_utc = event.start_utc + 3600;
    if (way == ORDER_KIT_CANCELLED && step->date == ORDER_KIT_DATE_LAST) event.status = 3;
    memset(event.event_id, 0, sizeof event.event_id);
    event.event_id[0] = 0xE1u;
    event.event_id[15] = 1;
    return event;
}
