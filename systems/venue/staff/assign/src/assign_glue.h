#ifndef SYSTEMS_VENUE_STAFF_ASSIGN_SRC_ASSIGN_GLUE_H
#define SYSTEMS_VENUE_STAFF_ASSIGN_SRC_ASSIGN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/assign/assign.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { ASSIGN_SLOT_MAX = 255, ASSIGN_MINUTE_S = 60 };

typedef struct assign_world {
    shifts_reader reader;
    const venue_people_people *people;
} assign_world;

typedef struct assign_problem {
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
} assign_problem;

typedef struct assign_request {
    const call_request *call;
    const uint8_t *event;
    uint8_t command;
} assign_request;

typedef struct assign_result {
    uint8_t outcome;
    uint8_t note_outcome;
    uint8_t note_reason;
    assign_problem place;
} assign_result;

typedef struct assign_put_run {
    assign_world world;
    assign_request request;
    const staff_put_shift *put;
    core_str_t note;
    shifts_scope scope;
} assign_put_run;

typedef struct assign_key_run {
    assign_world world;
    assign_request request;
    const staff_shift_key *key;
    shifts_scope scope;
} assign_key_run;

__attribute__((warn_unused_result)) const shifts_roster *assign_read_roster(const ev_view *view);
__attribute__((warn_unused_result)) const venue_calendar_calendar *assign_read_calendar(const ev_view *view);
__attribute__((warn_unused_result)) const venue_people_people *assign_read_people(const ev_view *view);

__attribute__((warn_unused_result)) bool assign_emit_row_set(ev_out *out, const staff_shift_row *event);
__attribute__((warn_unused_result)) bool assign_emit_row_dropped(ev_out *out, const staff_row_drop *event);
__attribute__((warn_unused_result)) unsigned char *assign_emit_note_set(ev_out *out, const staff_note *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool assign_emit_rejected(ev_out *out, const staff_shift_refusal *event);
__attribute__((warn_unused_result)) bool assign_emit_answered(ev_out *out, const staff_answered_shifts *event);

void assign_on_assign(const ev_view *view, const ev_head *head, const staff_put_shift *event, ev_out *out);
void assign_on_add(const ev_view *view, const ev_head *head, const staff_put_shift *event, ev_out *out);
void assign_on_unassign(const ev_view *view, const ev_head *head, const staff_shift_key *event, ev_out *out);
void assign_on_remove(const ev_view *view, const ev_head *head, const staff_shift_key *event, ev_out *out);

__attribute__((warn_unused_result)) bool assign_call_holds(const call_request *call);
__attribute__((warn_unused_result)) bool assign_bytes_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool assign_offset_ok(int16_t offset);
__attribute__((warn_unused_result)) bool assign_pay_ok(int32_t pay_cents);
__attribute__((warn_unused_result)) bool assign_place_fits(uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) bool assign_row_fits(const shifts_row *row);
__attribute__((warn_unused_result)) int64_t assign_clamped_add(int64_t base, int64_t delta);

__attribute__((warn_unused_result)) bool assign_open_world(assign_world *world, const ev_view *view);
__attribute__((warn_unused_result)) bool assign_put_open(assign_put_run *run, const ev_view *view, const staff_put_shift *put, uint8_t command);
__attribute__((warn_unused_result)) bool assign_key_open(assign_key_run *run, const ev_view *view, const staff_shift_key *key, uint8_t command);
__attribute__((warn_unused_result)) assign_problem assign_event_problem(assign_put_run *run, bool adding);
__attribute__((warn_unused_result)) assign_problem assign_twice_problem(const assign_put_run *run);
__attribute__((warn_unused_result)) uint8_t assign_fixed_problem(const assign_put_run *run);
void assign_apply_fixed(shifts_row *row, const staff_put_shift *put);
__attribute__((warn_unused_result)) assign_problem assign_key_problem(assign_key_run *run, shifts_item *item);

__attribute__((warn_unused_result)) staff_shift_row assign_row_fact(const uint8_t event[STAFF_ID_BYTES], const shifts_row *row);
__attribute__((warn_unused_result)) bool assign_emit_row(ev_out *out, const uint8_t event[STAFF_ID_BYTES], const shifts_row *row);
__attribute__((warn_unused_result)) bool assign_reject(ev_out *out, const assign_request *request, const assign_problem *problem);
__attribute__((warn_unused_result)) bool assign_refuse(ev_out *out, const assign_request *request, const assign_problem *problem);
__attribute__((warn_unused_result)) bool assign_answer(ev_out *out, const assign_request *request, const assign_result *result);
__attribute__((warn_unused_result)) bool assign_conclude(ev_out *out, const assign_put_run *run, assign_result *result);

#endif
