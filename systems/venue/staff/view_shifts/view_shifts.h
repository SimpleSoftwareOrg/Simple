#ifndef SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_VIEW_SHIFTS_H
#define SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_VIEW_SHIFTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { VIEW_SHIFTS_SHAPE_HEAD = 1, VIEW_SHIFTS_SHAPE_LINE = 2, VIEW_SHIFTS_SHAPE_TEXT = 3, VIEW_SHIFTS_SHAPE_MINE = 4, VIEW_SHIFTS_SHAPE_MINE_NOTE = 5 };

enum {
    VIEW_SHIFTS_KEY_NAME = 1,
    VIEW_SHIFTS_KEY_NUMBER = 2,
    VIEW_SHIFTS_KEY_NOTE = 3,
    VIEW_SHIFTS_KEY_TIME = 4,
    VIEW_SHIFTS_KEY_DAY = 5,
    VIEW_SHIFTS_KEY_ID = 6,
    VIEW_SHIFTS_KEY_MONEY = 7,
    VIEW_SHIFTS_KEY_COUNT = 8,
    VIEW_SHIFTS_KEY_TEXT = 9,
    VIEW_SHIFTS_KEY_EVENT = 10,
    VIEW_SHIFTS_KEY_TITLE = 11,
    VIEW_SHIFTS_KEY_DAY_WORDS = 12,
    VIEW_SHIFTS_KEY_TIME_WORDS = 13,
    VIEW_SHIFTS_KEY_POSITION = 14,
    VIEW_SHIFTS_KEY_ROW = 15,
    VIEW_SHIFTS_KEY_NIGHT = 16,
    VIEW_SHIFTS_KEY_START = 17,
    VIEW_SHIFTS_KEY_END = 18,
    VIEW_SHIFTS_KEY_STATE = 19,
    VIEW_SHIFTS_KEY_OVERLAP = 20,
    VIEW_SHIFTS_KEY_TO = 21,
    VIEW_SHIFTS_KEY_WORK_WORDS = 22,
    VIEW_SHIFTS_KEY_NOTE_TEXT = 23,
    VIEW_SHIFTS_KEY_EVENT_TITLE = 24,
    VIEW_SHIFTS_KEY_POSITION_NAME = 25,
    VIEW_SHIFTS_KEY_POSITION_NUMBER = 26,
    VIEW_SHIFTS_KEY_NIGHT_DAY = 27,
    VIEW_SHIFTS_KEY_START_AT = 28,
    VIEW_SHIFTS_KEY_END_AT = 29,
    VIEW_SHIFTS_KEY_NEAR = 30,
    VIEW_SHIFTS_KEY_FROM_BEFORE = 31,
    VIEW_SHIFTS_KEY_OVERLAP_TITLE = 32,
    VIEW_SHIFTS_KEY_OVERLAP_START_AT = 33,
    VIEW_SHIFTS_KEY_OVERLAP_END_AT = 34,
    VIEW_SHIFTS_KEY_LEADS = 35,
    VIEW_SHIFTS_KEY_TO_NIGHT = 36
};

enum {
    VIEW_SHIFTS_TOOLS = STAFF_TOOL_SET_POSITION + 1,
    VIEW_SHIFTS_TEXT_BUDGET = 24000,
    VIEW_SHIFTS_TRAILER_RESERVE = 256,
    VIEW_SHIFTS_EVENTS_CAP = 128,
    VIEW_SHIFTS_MINE_CAP = SHIFTS_EVENTS_CAP,
    VIEW_SHIFTS_FOUND_CAP = VENUE_CALENDAR_EVENTS_CAP,
    VIEW_SHIFTS_RANGE_NIGHTS = 31,
    VIEW_SHIFTS_DEFAULT_NIGHTS = 7,
    VIEW_SHIFTS_FOLLOW_DAYS = 366,
    VIEW_SHIFTS_CANCELLED = 3,
    VIEW_SHIFTS_NIGHT_MAX = 84005,
    VIEW_SHIFTS_MINE_NIGHTS = 62
};

enum { VIEW_SHIFTS_EARLIER_NONE = 0, VIEW_SHIFTS_EARLIER_RUNNING = 1, VIEW_SHIFTS_EARLIER_UNTOLD = 2 };

typedef struct view_shifts_scratch {
    shifts_event events[VIEW_SHIFTS_EVENTS_CAP];
    shifts_person_shift mine[VIEW_SHIFTS_MINE_CAP];
    shifts_shift view[SHIFTS_PER_EVENT];
    const shifts_series *series[SHIFTS_SERIES_CAP];
    const venue_calendar_entry *found[VIEW_SHIFTS_FOUND_CAP];
    uint32_t first;
    uint32_t second;
    uint8_t second_started;
    uint8_t reserved[3];
    uint32_t walks;
    uint32_t compared;
    uint8_t reserved_end[4];
} view_shifts_scratch;

typedef struct view_shifts_overlaps {
    shifts_person_shift others[VIEW_SHIFTS_MINE_CAP];
    uint32_t count;
    uint8_t reserved[4];
} view_shifts_overlaps;

typedef struct view_shifts_mine_read {
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    view_shifts_scratch *scratch;
    int64_t now_utc;
    uint32_t person;
    uint32_t rows;
    int32_t from_night;
    int32_t to_night;
    view_shifts_overlaps *overlaps;
    rows_start *start;
    uint8_t earlier;
    bool names_lost;
    bool only_next;
    uint8_t reserved[5];
} view_shifts_mine_read;

extern const rows_table view_shifts_mine_table;

__attribute__((warn_unused_result)) bool view_shifts_mine_collect(const view_shifts_mine_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);

extern const ev_module view_shifts_module;

#endif
