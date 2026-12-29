#ifndef SYSTEMS_FACTORY_CREW_WORK_MARKS_SRC_MARKS_GLUE_H
#define SYSTEMS_FACTORY_CREW_WORK_MARKS_SRC_MARKS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"
#include "systems/factory_crew/work/marks/marks.h"

enum { MARKS_EXAM_DONE_BYTES = 64, MARKS_ROLE_SET_BYTES = 24 };

_Static_assert(sizeof(crew_exam_done) == MARKS_EXAM_DONE_BYTES, "crew_exam_done is 64 bytes");
_Static_assert(sizeof(crew_role_set) == MARKS_ROLE_SET_BYTES, "crew_role_set is 24 bytes");

typedef struct marks_turn {
    const marks_book *before;
    const ev_head *head;
    ev_out *out;
} marks_turn;

typedef struct marks_request {
    const crew_asked *asked;
    ev_bytes text;
} marks_request;

typedef struct marks_exam_key {
    const uint8_t *digest;
    const char *model;
    uint16_t model_bytes;
    uint8_t job;
    uint8_t program;
    uint8_t reserved[4];
} marks_exam_key;

typedef struct marks_role_spec {
    const char *model;
    uint16_t model_bytes;
    uint8_t job;
    uint8_t work_class;
    uint8_t rung;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
} marks_role_spec;

__attribute__((warn_unused_result)) bool marks_model_name_ok(const unsigned char *bytes, uint32_t len);
__attribute__((warn_unused_result)) uint32_t marks_find_model_num(const marks_book *book, const char *model, uint16_t model_bytes);
__attribute__((warn_unused_result)) uint32_t marks_ensure_model_num(marks_book *book, const char *model, uint16_t model_bytes);
__attribute__((warn_unused_result)) const marks_exam *marks_find_exam_by_key(const marks_book *book, const marks_exam_key *key);
__attribute__((warn_unused_result)) bool marks_exam_matches_role(const marks_exam *exam, const marks_role_spec *spec);
__attribute__((warn_unused_result)) marks_role *marks_find_role_slot(marks_book *book, uint8_t job, uint8_t work_class, uint8_t rung);
__attribute__((warn_unused_result)) marks_run *marks_find_run_mut(marks_book *book, uint64_t run);
__attribute__((warn_unused_result)) scorebook_cell *marks_find_cell_mut(marks_book *book, const scorebook_key *key);
__attribute__((warn_unused_result)) scorebook_piece *marks_find_piece_mut(scorebook_cell *cell, uint64_t item);
__attribute__((warn_unused_result)) int64_t marks_safe_time(const ev_head *head);

__attribute__((warn_unused_result)) const marks_book *marks_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *marks_emit_exam_done(ev_out *out, const crew_exam_done *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *marks_emit_role_set(ev_out *out, const crew_role_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool marks_emit_answered(ev_out *out, const crew_answered *event);

__attribute__((warn_unused_result)) uint8_t marks_ask_role(const marks_turn *turn, const marks_request *request, uint64_t *made);
__attribute__((warn_unused_result)) uint8_t marks_ask_exam(const marks_turn *turn, const marks_request *request, uint64_t *made);

void marks_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out);
void marks_on_work_judged(const ev_view *view, const ev_head *head, const crew_work_judged *event, ev_out *out);
void marks_on_seat_cost(const ev_view *view, const ev_head *head, const crew_seat_cost *event, ev_out *out);

void marks_book_on_asked(marks_book *book, const ev_head *head, const crew_asked *event, ev_bytes tail);
void marks_book_on_seat_given(marks_book *book, const ev_head *head, const crew_seat_given *event, ev_bytes tail);
void marks_book_on_seat_ended(marks_book *book, const ev_head *head, const crew_seat_ended *event);
void marks_book_on_seat_cost(marks_book *book, const ev_head *head, const crew_seat_cost *event);
void marks_book_on_work_judged(marks_book *book, const ev_head *head, const crew_work_judged *event);
void marks_book_on_exam_done(marks_book *book, const ev_head *head, const crew_exam_done *event, ev_bytes tail);
void marks_book_on_role_set(marks_book *book, const ev_head *head, const crew_role_set *event, ev_bytes tail);

#endif
