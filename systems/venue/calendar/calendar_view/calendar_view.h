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
    CALENDAR_VIEW_SHAPE_UPCOMING = 5,
    CALENDAR_VIEW_SHAPE_NIGHT = 6,
    CALENDAR_VIEW_SHAPE_NIGHT_EVENT = 7,
    CALENDAR_VIEW_SHAPE_NIGHT_TICKET = 8,
    CALENDAR_VIEW_SHAPE_UPCOMING_THIS_WEEK = 11,
    CALENDAR_VIEW_SHAPE_UPCOMING_NEXT_WEEK = 12,
    CALENDAR_VIEW_SHAPE_UPCOMING_LATER = 13,
    CALENDAR_VIEW_SHAPE_LINE_UP_DUE = 14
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
    CALENDAR_VIEW_KEY_TO = 21,
    CALENDAR_VIEW_KEY_EARLIER = 22,
    CALENDAR_VIEW_KEY_LATER = 23,
    CALENDAR_VIEW_KEY_OVER = 26,
    CALENDAR_VIEW_KEY_LINE_UP = 27,
    CALENDAR_VIEW_KEY_BEGINNING = 28,
    CALENDAR_VIEW_KEY_DRESS = 29,
    CALENDAR_VIEW_KEY_PRICE = 30,
    CALENDAR_VIEW_KEY_DAY_SHORT = 32,
    CALENDAR_VIEW_KEY_END_WORDS = 33,
    CALENDAR_VIEW_KEY_TITLE_SHORT = 34,
    CALENDAR_VIEW_KEY_NIGHT_DAY = 37,
    CALENDAR_VIEW_KEY_START_AT = 38,
    CALENDAR_VIEW_KEY_END_AT = 39,
    CALENDAR_VIEW_KEY_NEAR = 40,
    CALENDAR_VIEW_KEY_RUNNING = 41,
    CALENDAR_VIEW_KEY_FROM_BEFORE = 42,
    CALENDAR_VIEW_KEY_WEEK = 43,
    CALENDAR_VIEW_KEY_WEEK_FIRST = 44,
    CALENDAR_VIEW_KEY_TO_NIGHT = 45,
    CALENDAR_VIEW_KEY_LEFT_OUT = 64,
    CALENDAR_VIEW_KEY_NEXT_TITLE = 65,
    CALENDAR_VIEW_KEY_NEXT_DAY = 66,
    CALENDAR_VIEW_KEY_NEXT_START_AT = 67,
    CALENDAR_VIEW_KEY_NEXT_END_AT = 68,
    CALENDAR_VIEW_KEY_NEXT_IN_DAYS = 69,
    CALENDAR_VIEW_KEY_TO_NEXT = 70,
    CALENDAR_VIEW_KEY_TO_EARLIER = 71,
    CALENDAR_VIEW_KEY_TO_LATER = 72,
    CALENDAR_VIEW_KEY_LINE_UP_MORE = 73,
    CALENDAR_VIEW_KEY_TEXTS = 74,
    CALENDAR_VIEW_KEY_NUMBER = 75,
    CALENDAR_VIEW_KEY_FOR_TWO = 76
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

enum { CALENDAR_VIEW_EVERY_DAY = 0, CALENDAR_VIEW_THIS_DAY = 1, CALENDAR_VIEW_LATER_DAYS = 2, CALENDAR_VIEW_FROM_THIS_DAY = 3, CALENDAR_VIEW_PAST_DAYS = 4 };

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

__attribute__((warn_unused_result)) bool calendar_view_upcoming_collect(const calendar_view_upcoming_read *read, unsigned char *place, uint32_t capacity,
                                                                        uint32_t *bytes);
__attribute__((warn_unused_result)) bool calendar_view_upcoming_before(const calendar_view_upcoming_read *read, core_str_t after, uint32_t *before);
__attribute__((warn_unused_result)) bool calendar_view_evening_over(const calendar_view_upcoming_read *read);

typedef struct calendar_view_night_read {
    const venue_calendar_calendar *calendar;
    const venue_calendar_content *content;
    calendar_view_scratch *scratch;
    int64_t now_utc;
    int32_t night;
    uint8_t reserved[4];
} calendar_view_night_read;

enum {
    CALENDAR_VIEW_NIGHT_EVENTS = 8,
    CALENDAR_VIEW_LINE_UP_BYTES = 240,
    CALENDAR_VIEW_BEGINNING_BYTES = 280,
    CALENDAR_VIEW_DRESS_BYTES = 160
};

extern const rows_table calendar_view_night_table;

__attribute__((warn_unused_result)) bool calendar_view_night_collect(const calendar_view_night_read *read, unsigned char *place, uint32_t capacity,
                                                                     uint32_t *bytes);

enum {
    CALENDAR_VIEW_LINE_UP_DUE_MAX = 40,
    CALENDAR_VIEW_LINE_UP_WAIT_S = 7 * 86400
};

typedef struct calendar_view_line_up_due_read {
    const venue_calendar_calendar *calendar;
    const venue_calendar_content *content;
    calendar_view_scratch *scratch;
    int64_t now_utc;
} calendar_view_line_up_due_read;

extern const rows_table calendar_view_line_up_due_table;

__attribute__((warn_unused_result)) bool calendar_view_line_up_due_collect(const calendar_view_line_up_due_read *read, unsigned char *place,
                                                                           uint32_t capacity, uint32_t *bytes);

enum { CALENDAR_VIEW_NAME_BYTES = VENUE_CALENDAR_TEXT + 3 };

typedef struct calendar_view_title {
    char bytes[CALENDAR_VIEW_NAME_BYTES];
    uint8_t reserved[5];
    size_t len;
} calendar_view_title;

__attribute__((warn_unused_result)) calendar_view_title calendar_view_name(const venue_calendar_entry *entry);
void calendar_view_shorten(calendar_view_title *name);

typedef struct calendar_view_night_page {
    calendar_view_title title;
    uint32_t count;
    int32_t earlier;
    int32_t later;
    bool earlier_found;
    bool later_found;
    uint8_t reserved[2];
} calendar_view_night_page;

__attribute__((warn_unused_result)) bool calendar_view_night_around_page(const calendar_view_night_read *read, calendar_view_night_page *page);

extern const ev_module calendar_view_module;

#endif
