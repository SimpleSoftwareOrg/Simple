#ifndef APPS_CLUB_FACE_TESTS_INVENTED_TESTS_INVENTED_DAY_KIT_H
#define APPS_CLUB_FACE_TESTS_INVENTED_TESTS_INVENTED_DAY_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { INVENTED_DAY_PLACE_BYTES = 65488, INVENTED_DAY_JSON_BYTES = 131072, INVENTED_DAY_CLEAN_BYTES = 2048 };

typedef struct invented_day_club {
    venue_calendar_calendar calendar;
    venue_calendar_content content;
    venue_people_people people;
    shifts_roster roster;
    calendar_view_scratch calendar_scratch;
    view_shifts_scratch shifts_scratch;
    view_shifts_overlaps overlaps;
    unsigned char place[INVENTED_DAY_PLACE_BYTES];
    uint32_t bytes;
    uint32_t reserved;
    char json[INVENTED_DAY_JSON_BYTES];
    char clean[INVENTED_DAY_CLEAN_BYTES];
} invented_day_club;

__attribute__((warn_unused_result)) bool invented_day_kit_load(invented_day_club *club, invented_words words);
__attribute__((warn_unused_result)) const char *invented_day_kit_night(invented_day_club *club, int32_t night);
__attribute__((warn_unused_result)) const char *invented_day_kit_upcoming(invented_day_club *club, uint8_t rows);
__attribute__((warn_unused_result)) const char *invented_day_kit_mine(invented_day_club *club, uint32_t person, int32_t from_night, int32_t to_night);
typedef struct invented_day_counts {
    uint32_t total;
    uint32_t matched;
    uint32_t unique;
    uint32_t reserved;
} invented_day_counts;

__attribute__((warn_unused_result)) bool invented_day_kit_raw_has(const invented_day_club *club, const char *needle);
__attribute__((warn_unused_result)) bool invented_day_kit_row_counts(const invented_day_club *club, const rows_table *table, uint32_t *shown,
                                                                     uint64_t *rest);
__attribute__((warn_unused_result)) uint32_t invented_day_kit_count_text(const char *haystack, const char *needle);
__attribute__((warn_unused_result)) bool invented_day_kit_whole_utf8(const char *bytes, size_t length);
void invented_day_kit_long_counts(const venue_calendar_calendar *calendar, const venue_calendar_content *content,
                                  invented_day_counts *counts);
void invented_day_kit_hostile_counts(const venue_calendar_calendar *calendar, const venue_calendar_content *content,
                                     invented_day_counts *counts);
__attribute__((warn_unused_result)) bool invented_day_kit_json_cell(const char *json, const char *key, const char *value);
void invented_day_kit_replay_content(const venue_calendar_content *source, venue_calendar_content *target);

#endif
