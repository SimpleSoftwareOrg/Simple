#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_CALENDAR_VIEW_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_CALENDAR_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum {
    CALENDAR_VIEW_SHAPE_HEAD = 1,
    CALENDAR_VIEW_SHAPE_LINE = 2,
    CALENDAR_VIEW_SHAPE_TEXT = 3,
    CALENDAR_VIEW_SHAPE_JSON = 4,
    CALENDAR_VIEW_SHAPE_UPCOMING = 5
};

enum {
    CALENDAR_VIEW_KEY_NAME = 1,
    CALENDAR_VIEW_KEY_NIGHT = 2,
    CALENDAR_VIEW_KEY_SPAN = 3,
    CALENDAR_VIEW_KEY_SERIES = 4,
    CALENDAR_VIEW_KEY_ID = 5,
    CALENDAR_VIEW_KEY_COUNT = 6,
    CALENDAR_VIEW_KEY_OFFSET = 7,
    CALENDAR_VIEW_KEY_UPCOMING = 8,
    CALENDAR_VIEW_KEY_TIME = 9,
    CALENDAR_VIEW_KEY_JSON = 10,
    CALENDAR_VIEW_KEY_TEXT = 11,
    CALENDAR_VIEW_KEY_EVENT = 12,
    CALENDAR_VIEW_KEY_TITLE = 13,
    CALENDAR_VIEW_KEY_DAY_WORDS = 14,
    CALENDAR_VIEW_KEY_START = 15,
    CALENDAR_VIEW_KEY_ROW = 16,
    CALENDAR_VIEW_KEY_END = 17,
    CALENDAR_VIEW_KEY_KIND = 18,
    CALENDAR_VIEW_KEY_STATE = 19,
    CALENDAR_VIEW_KEY_STATE_WORDS = 20,
    CALENDAR_VIEW_KEY_TO = 21
};

enum {
    CALENDAR_VIEW_TOOL_UPCOMING = 0,
    CALENDAR_VIEW_TOOL_FIND = 1,
    CALENDAR_VIEW_TOOL_SERIES = 2,
    CALENDAR_VIEW_TOOL_CONTENT = 3
};

enum {
    CALENDAR_VIEW_TEXT_BUDGET = 24000,
    CALENDAR_VIEW_CLOSING_RESERVE = 96,
    CALENDAR_VIEW_SHOWN_MAX = 100,
    CALENDAR_VIEW_NIGHTS_MAX = 62,
    CALENDAR_VIEW_LIMIT_MAX = CALENDAR_LIMIT_MAX,
    CALENDAR_VIEW_EVENTS_CAP = VENUE_CALENDAR_EVENTS_CAP,
    CALENDAR_VIEW_SERIES_CAP = VENUE_CALENDAR_SERIES_CAP
};

typedef struct calendar_view_scratch {
    const venue_calendar_entry *events[CALENDAR_VIEW_EVENTS_CAP];
    const venue_calendar_series_entry *series[CALENDAR_VIEW_SERIES_CAP];
    core_str_t djs[CALENDAR_DJS_COUNT_MAX];
    calendar_ticket_row tickets[CALENDAR_TICKETS_MAX];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} calendar_view_scratch;

_Static_assert(sizeof(calendar_view_scratch) == 12928, "the view scratch is 12,928 bytes");
_Static_assert(CALENDAR_VIEW_TOOL_CONTENT + 1 == CALENDAR_TOOLS, "one reply per tool row of calendar_table");

enum { CALENDAR_VIEW_EVERY_DAY = 0, CALENDAR_VIEW_THIS_DAY = 1, CALENDAR_VIEW_LATER_DAYS = 2 };

typedef struct calendar_view_upcoming_read {
    const venue_calendar_calendar *calendar;
    calendar_view_scratch *scratch;
    int64_t now_utc;
    uint8_t rows;
    uint8_t brand;
    uint8_t days;
    uint8_t reserved[1];
    uint32_t before;
} calendar_view_upcoming_read;

extern const rows_table calendar_view_upcoming_table;

bool calendar_view_upcoming_collect(const calendar_view_upcoming_read *read, unsigned char *place, uint32_t capacity,
                                    uint32_t *bytes);
bool calendar_view_upcoming_before(const calendar_view_upcoming_read *read, core_str_t after, uint32_t *before);
bool calendar_view_evening_over(const calendar_view_upcoming_read *read);

extern const ev_module calendar_view_module;

#endif
