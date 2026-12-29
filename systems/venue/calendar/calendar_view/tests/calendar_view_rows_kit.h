#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_ROWS_KIT_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_ROWS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { CALENDAR_VIEW_KIT_PLACE_BYTES = 65488 };

typedef struct calendar_view_kit_reply {
    unsigned char place[CALENDAR_VIEW_KIT_PLACE_BYTES];
    uint32_t bytes;
    uint8_t reserved[4];
} calendar_view_kit_reply;

__attribute__((warn_unused_result)) int64_t calendar_view_kit_local(const char *text);
__attribute__((warn_unused_result)) const char *calendar_view_kit_written(const calendar_view_kit_reply *reply, const rows_table *table);
__attribute__((warn_unused_result)) bool calendar_view_kit_holds(const char *json, const char *part);

#endif
