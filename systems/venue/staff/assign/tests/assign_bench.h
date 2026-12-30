#ifndef SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_BENCH_H
#define SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/assign/assign.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    BENCH_SYSTEM = 1,
    BENCH_SLOT = 4,
    BENCH_PERSON = 7,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_BARMAN = 1,
    BENCH_HOST = 2,
    BENCH_DOOR = 3,
    BENCH_DJ = 4,
    BENCH_ALEX = 1,
    BENCH_SAM = 2,
    BENCH_KIM = 3,
    BENCH_JO = 4,
    BENCH_FAR_EVENT = 1000
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct bench_put {
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    uint8_t fix;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} bench_put;

__attribute__((warn_unused_result)) bool assign_bench_open(void);
__attribute__((warn_unused_result)) bool assign_bench_reset(void);
__attribute__((warn_unused_result)) bool assign_bench_scene(void);
__attribute__((warn_unused_result)) evtest_kit *assign_bench_kit(void);
__attribute__((warn_unused_result)) const shifts_roster *assign_bench_roster(void);
__attribute__((warn_unused_result)) shifts_roster *assign_bench_roster_to_change(void);
__attribute__((warn_unused_result)) shifts_reader bench_reader(void);
__attribute__((warn_unused_result)) const venue_people_people *bench_people(void);
void assign_bench_refusing(bool refusing);
__attribute__((warn_unused_result)) int64_t assign_bench_seconds(int64_t seconds);
void assign_bench_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number);
void assign_bench_series_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number);
__attribute__((warn_unused_result)) int64_t assign_bench_start(uint32_t night);

__attribute__((warn_unused_result)) bool assign_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool assign_bench_position(uint8_t number, const char *name, int32_t pay_cents);
__attribute__((warn_unused_result)) bool assign_bench_defaults(uint32_t series, const shifts_line *lines, uint32_t count, int64_t since_s);
__attribute__((warn_unused_result)) bool assign_bench_row(uint32_t event, shifts_place place, uint8_t flags, uint32_t person);
__attribute__((warn_unused_result)) bool assign_bench_note(uint32_t event, uint8_t position, uint8_t slot, const char *text);

__attribute__((warn_unused_result)) bool assign_bench_event(uint32_t number, int64_t start, int64_t end);
__attribute__((warn_unused_result)) bool bench_draft(uint32_t number);
__attribute__((warn_unused_result)) bool assign_bench_series(uint32_t number);
__attribute__((warn_unused_result)) bool assign_bench_link(uint32_t event, uint32_t series);
__attribute__((warn_unused_result)) bool assign_bench_drop_event(uint32_t number);
__attribute__((warn_unused_result)) bool assign_bench_commit_calendar(void);
__attribute__((warn_unused_result)) bool assign_bench_commit_people(void);
void assign_bench_person(uint32_t number, bool active);

__attribute__((warn_unused_result)) call_request assign_bench_call(uint16_t tool);
__attribute__((warn_unused_result)) staff_put_shift assign_bench_shift(uint32_t event, const bench_put *put);
__attribute__((warn_unused_result)) evtest_rc bench_send_shift(uint16_t kind, const staff_put_shift *request, const char *note);
__attribute__((warn_unused_result)) evtest_rc bench_send_key(uint16_t kind, const staff_shift_key *request);
__attribute__((warn_unused_result)) staff_shift_key assign_bench_key(uint32_t event, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) evtest_rc bench_assign(uint32_t event, uint8_t position, uint8_t slot, uint32_t person);
__attribute__((warn_unused_result)) evtest_rc assign_bench_add(uint32_t event, uint8_t position, uint32_t person);
__attribute__((warn_unused_result)) evtest_rc bench_unassign(uint32_t event, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) evtest_rc assign_bench_remove(uint32_t event, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) evtest_rc assign_bench_tick(int64_t seconds);

__attribute__((warn_unused_result)) uint32_t assign_bench_count(void);
__attribute__((warn_unused_result)) uint16_t assign_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *assign_bench_output(uint32_t index, ev_head *head);
__attribute__((warn_unused_result)) bool assign_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) staff_answered_shifts assign_bench_answered(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_outcome(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_person(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_slot(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_position(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_reason(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_note_outcome(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_note_reason(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_answer_tool(uint32_t index);
__attribute__((warn_unused_result)) staff_shift_refusal assign_bench_refusal(uint32_t index);
__attribute__((warn_unused_result)) staff_shift_row bench_row_at(uint32_t index);
__attribute__((warn_unused_result)) staff_note bench_note_at(uint32_t index);
__attribute__((warn_unused_result)) uint8_t assign_bench_reason(void);
__attribute__((warn_unused_result)) uint8_t assign_bench_outcome(void);
__attribute__((warn_unused_result)) const shifts_entry *assign_bench_entry(uint32_t event);
__attribute__((warn_unused_result)) size_t assign_bench_view(uint32_t event, shifts_shift *shifts, size_t cap);
__attribute__((warn_unused_result)) uint32_t bench_code(const shifts_shift *shift);
__attribute__((warn_unused_result)) uint32_t bench_person_on(uint32_t event, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) core_str_t bench_note_text(uint32_t event, uint8_t position, uint8_t slot);

#endif
