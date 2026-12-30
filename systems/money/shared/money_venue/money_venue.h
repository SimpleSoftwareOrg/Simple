#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_MONEY_VENUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_MONEY_VENUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum {
    MONEY_VENUE_EVENTS_CAP = 512,
    MONEY_VENUE_ID_BYTES = 16,
    MONEY_VENUE_TEXT = 56,
    MONEY_VENUE_UTC_OFFSET_S = 7200,
    MONEY_VENUE_PERSON_BYTES = 136,
    MONEY_VENUE_POSITIONS_CAP = 32,
    MONEY_VENUE_SERIES_CAP = 64,
    MONEY_VENUE_LINES_CAP = 12,
    MONEY_VENUE_DEFAULT_SHIFTS_CAP = 12,
    MONEY_VENUE_PER_EVENT = 16,
    MONEY_VENUE_ROSTER_EVENTS_CAP = 704,
    MONEY_VENUE_NAME_BYTES = 24,
    MONEY_VENUE_NO_PAY = -1,
    MONEY_VENUE_NOT_FOUND = 0xFFFF,
    MONEY_VENUE_STATE_BYTES = 323888
};

enum { MONEY_VENUE_FROM_DEFAULTS = 0, MONEY_VENUE_ADDED = 1, MONEY_VENUE_KEPT = 2 };

enum { MONEY_VENUE_STATE_PLANNED = 1, MONEY_VENUE_STATE_STARTED = 2, MONEY_VENUE_STATE_ORPHAN = 3 };

enum { MONEY_VENUE_ENTRY_FREE = 0, MONEY_VENUE_ENTRY_OPEN = 1, MONEY_VENUE_ENTRY_FROZEN = 2 };

typedef struct money_venue_event {
    calendar_event_set core;
    char name[MONEY_VENUE_TEXT];
    char slug[MONEY_VENUE_TEXT];
    uint8_t series[MONEY_VENUE_ID_BYTES];
    uint8_t used;
    uint8_t reserved[7];
} money_venue_event;

typedef struct money_venue_calendar {
    money_venue_event events[MONEY_VENUE_EVENTS_CAP];
    uint32_t n_events;
    uint32_t n_rejected;
    uint64_t reserved;
} money_venue_calendar;

typedef struct money_venue_person {
    uint32_t number;
    uint8_t active;
    uint8_t reserved[3];
    char name[PEOPLE_NAME_MAX];
    char email[PEOPLE_EMAIL_MAX];
} money_venue_person;

typedef struct money_venue_people {
    money_venue_person person[PEOPLE_CAP];
    uint32_t n_people;
    uint32_t n_rejected;
} money_venue_people;

typedef struct money_venue_position {
    uint8_t number;
    uint8_t reserved[3];
    int32_t pay_cents;
    char name[MONEY_VENUE_NAME_BYTES];
} money_venue_position;

typedef struct money_venue_line {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} money_venue_line;

typedef struct money_venue_defaults {
    uint8_t series[MONEY_VENUE_ID_BYTES];
    int64_t since_utc;
    uint8_t n_lines;
    uint8_t n_heads;
    uint8_t reserved[6];
    money_venue_line line[MONEY_VENUE_LINES_CAP];
} money_venue_defaults;

typedef struct money_venue_row {
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} money_venue_row;

typedef struct money_venue_held {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
    uint8_t n_rows;
    uint8_t reserved[6];
    money_venue_row row[MONEY_VENUE_PER_EVENT];
} money_venue_held;

typedef struct money_venue_roster {
    money_venue_position position[MONEY_VENUE_POSITIONS_CAP];
    money_venue_defaults series[MONEY_VENUE_SERIES_CAP];
    money_venue_held event[MONEY_VENUE_ROSTER_EVENTS_CAP];
    uint32_t n_events;
    uint32_t n_series;
    uint32_t n_unapplied;
    uint32_t reserved;
} money_venue_roster;

typedef struct money_venue_owners {
    uint8_t held;
    uint8_t count;
    uint8_t length[MONEY_OWNERS_MAX];
    uint8_t reserved[2];
    char email[MONEY_OWNERS_MAX][MONEY_OWNER_EMAIL_MAX];
} money_venue_owners;

typedef struct money_venue_venue {
    money_venue_calendar calendar;
    money_venue_people people;
    money_venue_roster roster;
    money_venue_owners owners;
} money_venue_venue;

typedef struct money_venue_state {
    money_venue_venue venue;
} money_venue_state;

_Static_assert(sizeof(money_venue_event) == 176, "an event entry is 176 bytes");
_Static_assert(offsetof(money_venue_event, series) == 152, "the series id follows the slug");
_Static_assert(sizeof(money_venue_calendar) == 90128, "the calendar part is 90,128 bytes");
_Static_assert(sizeof(money_venue_person) == MONEY_VENUE_PERSON_BYTES, "a person record is 136 bytes");
_Static_assert(sizeof(money_venue_people) == 17416, "the people part is 17416 bytes");
_Static_assert(sizeof(money_venue_position) == 32, "a position is 32 bytes");
_Static_assert(sizeof(money_venue_line) == STAFF_LINE_BYTES, "a default line is 6 bytes");
_Static_assert(sizeof(money_venue_defaults) == 104, "a series default set is 104 bytes");
_Static_assert(sizeof(money_venue_row) == 16, "a shift row is 16 bytes");
_Static_assert(sizeof(money_venue_held) == 296, "an event entry is 296 bytes");
_Static_assert(sizeof(money_venue_roster) == 216080, "the roster part is 216,080 bytes");
_Static_assert(sizeof(money_venue_owners) == 264, "the owners part is 264 bytes");
_Static_assert(sizeof(money_venue_venue) == MONEY_VENUE_STATE_BYTES, "the selector is 323,888 bytes");
_Static_assert(sizeof(money_venue_state) == MONEY_VENUE_STATE_BYTES, "the module state is the selector");
_Static_assert(MONEY_VENUE_LINES_CAP == STAFF_LINES_MAX, "the lines of a set are the catalog's");

typedef struct money_venue_span {
    int64_t from_utc;
    int64_t to_utc;
} money_venue_span;

typedef struct money_venue_shifts_event {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    uint8_t series[MONEY_VENUE_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    const money_venue_event *calendar;
    uint8_t state;
    uint8_t reserved[7];
} money_venue_shifts_event;

typedef struct money_venue_shifts_shift {
    uint8_t position;
    uint8_t slot;
    uint8_t source;
    uint8_t flags;
    uint32_t person;
    int64_t start_utc;
    int64_t end_utc;
    int32_t pay_cents;
    int16_t start_offset;
    int16_t end_offset;
} money_venue_shifts_shift;

typedef struct money_venue_shifts_scope {
    const money_venue_roster *roster;
    const money_venue_held *entry;
    const money_venue_defaults *defaults;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
} money_venue_shifts_scope;

typedef struct money_venue_shifts_walk {
    money_venue_shifts_scope scope;
    uint8_t row;
    uint8_t head;
    uint8_t taken;
} money_venue_shifts_walk;

extern const ev_module money_venue_module;

__attribute__((warn_unused_result)) const money_venue_event *money_venue_event_of(const money_venue_venue *state, const uint8_t identity[16]);
__attribute__((warn_unused_result)) const money_venue_event *money_venue_event_at(const money_venue_venue *state, size_t index);
__attribute__((warn_unused_result)) int32_t money_venue_event_night(const money_venue_event *entry);
__attribute__((warn_unused_result)) size_t money_venue_events_between(const money_venue_venue *state, const money_venue_span *span,
                                                                      const money_venue_event **out, size_t cap);
__attribute__((warn_unused_result)) size_t money_venue_events_count(const money_venue_venue *state, const money_venue_span *span);
__attribute__((warn_unused_result)) bool money_venue_event_series(const money_venue_venue *state, const uint8_t identity[16], uint8_t series[16]);

__attribute__((warn_unused_result)) uint32_t money_venue_person_by_email(const money_venue_venue *state, core_str_t email);
__attribute__((warn_unused_result)) bool money_venue_person_exists(const money_venue_venue *state, uint32_t person);
__attribute__((warn_unused_result)) bool money_venue_person_active(const money_venue_venue *state, uint32_t person);
__attribute__((warn_unused_result)) core_str_t money_venue_person_name(const money_venue_venue *state, uint32_t person);
__attribute__((warn_unused_result)) core_str_t money_venue_person_email(const money_venue_venue *state, uint32_t person);
__attribute__((warn_unused_result)) uint32_t money_venue_person_count(const money_venue_venue *state);
__attribute__((warn_unused_result)) bool money_venue_person_owner(const money_venue_venue *state, uint32_t person);

__attribute__((warn_unused_result)) bool money_venue_shifts_event_of(const money_venue_venue *state, const uint8_t identity[16],
                                                                     money_venue_shifts_event *out);
__attribute__((warn_unused_result)) bool money_venue_shifts_left_next(const money_venue_venue *state, const money_venue_span *span, uint32_t *place,
                                                                      money_venue_shifts_event *out);
__attribute__((warn_unused_result)) size_t money_venue_shifts_view(const money_venue_venue *state, const money_venue_shifts_event *event,
                                                                   money_venue_shifts_shift *out, size_t cap);
void money_venue_shifts_open(const money_venue_venue *state, const money_venue_shifts_event *event, money_venue_shifts_walk *walk);
__attribute__((warn_unused_result)) bool money_venue_shifts_next(money_venue_shifts_walk *walk, money_venue_shifts_shift *out);
__attribute__((warn_unused_result)) const money_venue_position *money_venue_position_of(const money_venue_venue *state, uint8_t number);
__attribute__((warn_unused_result)) const money_venue_defaults *money_venue_defaults_of(const money_venue_venue *state, const uint8_t series[16]);

#endif
