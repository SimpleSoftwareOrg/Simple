#ifndef APPS_CLUB_FACE_NIGHT_TESTS_NIGHT_KIT_H
#define APPS_CLUB_FACE_NIGHT_TESTS_NIGHT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/night/night.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum {
    NIGHT_KIT_PLACE_BYTES = 65488,
    NIGHT_KIT_JSON_BYTES = 262144,
    NIGHT_KIT_CLEAN_BYTES = 2048,
    NIGHT_KIT_WHY_BYTES = 64,
    NIGHT_KIT_PERSON_SAM = 2,
    NIGHT_KIT_POS_BARMAN = 1,
    NIGHT_KIT_POS_HOST = 2
};

typedef struct night_kit_buf {
    unsigned char place[NIGHT_KIT_PLACE_BYTES];
    uint32_t bytes;
    uint8_t reserved[4];
} night_kit_buf;

typedef struct night_kit_event_spec {
    uint32_t number;
    const char *start;
    const char *end;
    const char *name;
    uint8_t status;
    uint8_t flags;
    uint8_t reserved[6];
} night_kit_event_spec;

typedef struct night_kit_shift_spec {
    uint32_t event_number;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
} night_kit_shift_spec;

void night_kit_reset(void);
void night_kit_event_id(uint8_t out[16], uint32_t number);
__attribute__((warn_unused_result)) int64_t night_kit_local(const char *text);
__attribute__((warn_unused_result)) int32_t night_kit_day(const char *date);

__attribute__((warn_unused_result)) venue_calendar_entry *night_kit_add_event(const night_kit_event_spec *spec);
__attribute__((warn_unused_result)) venue_calendar_content_entry *night_kit_add_content(uint32_t event_number);
void night_kit_add_ticket(venue_calendar_content_entry *entry, const char *name, int64_t price, uint8_t couple);
void night_kit_set_djs(venue_calendar_content_entry *entry, const char *djs);
void night_kit_set_short(venue_calendar_content_entry *entry, const char *text);
void night_kit_set_dress(venue_calendar_content_entry *entry, const char *text);

void night_kit_add_position(uint8_t number, const char *name, int32_t pay_cents);
void night_kit_add_shift(const night_kit_shift_spec *spec);
void night_kit_drop_cal_event(uint32_t number);

__attribute__((warn_unused_result)) bool night_kit_collect_cal(const char *date, const char *now, night_kit_buf *out);
__attribute__((warn_unused_result)) bool night_kit_collect_shifts(uint32_t person, const char *date, const char *now, night_kit_buf *out);
__attribute__((warn_unused_result)) bool night_kit_collect_shifts_open(uint32_t person, const char *now, night_kit_buf *out);
__attribute__((warn_unused_result)) bool night_kit_run_join(const night_ask *ask, night_kit_buf *out);
__attribute__((warn_unused_result)) bool night_kit_run_join_counted(const night_ask *ask, night_kit_buf *out, uint64_t *cells_read);
__attribute__((warn_unused_result)) bool night_kit_open_cal(const night_kit_buf *buf, rows_data *data);
__attribute__((warn_unused_result)) bool night_kit_open_shifts(const night_kit_buf *buf, rows_data *data);

__attribute__((warn_unused_result)) const char *night_kit_to_json(const night_kit_buf *buf);
__attribute__((warn_unused_result)) bool night_kit_json_has(const char *json, const char *part);
__attribute__((warn_unused_result)) bool night_kit_row_has(const char *json, const char *part);
__attribute__((warn_unused_result)) bool night_kit_troubled(const char *json, const char *why);
__attribute__((warn_unused_result)) uint32_t night_kit_count(const char *json, const char *part);
__attribute__((warn_unused_result)) bool night_kit_check_sound(const night_kit_buf *buf);
__attribute__((warn_unused_result)) bool night_kit_bytes_contain(const night_kit_buf *buf, const char *needle);

#endif
