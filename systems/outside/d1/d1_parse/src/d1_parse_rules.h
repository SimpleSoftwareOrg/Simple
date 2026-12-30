#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_RULES_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_row/d1_row.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/d1/d1_text/d1_text.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    D1_PARSE_TOKEN_BYTES = 36864, D1_PARSE_DEPTH = 8, D1_PARSE_ERROR_ROWS = 7,
    D1_PARSE_FAMILY_CONTENT = D1_ROW_MISSING + 1
};

enum {
    D1_PARSE_AT_ROOT, D1_PARSE_AT_TOP, D1_PARSE_AT_ERRORS, D1_PARSE_AT_ERROR, D1_PARSE_AT_RESULTS, D1_PARSE_AT_RESULT,
    D1_PARSE_AT_META, D1_PARSE_AT_ROWS, D1_PARSE_AT_ROW, D1_PARSE_AT_AFTER
};

typedef enum d1_parse_walked { D1_PARSE_COMPLETE, D1_PARSE_BROKEN, D1_PARSE_STOPPED, D1_PARSE_PAUSED } d1_parse_walked;

enum { D1_PARSE_OUTCOME_PAUSED = 255 };

enum {
    D1_PARSE_PUT_EVENT, D1_PARSE_PUT_NAME, D1_PARSE_PUT_SLUG, D1_PARSE_PUT_BRAND, D1_PARSE_PUT_EVENT_SERIES,
    D1_PARSE_PUT_SERIES, D1_PARSE_PUT_EVENT_GAP, D1_PARSE_PUT_SERIES_GAP, D1_PARSE_PUT_RESV, D1_PARSE_PUT_CANCELLED,
    D1_PARSE_PUT_DROP, D1_PARSE_PUT_CONTENT, D1_PARSE_PUT_TICKETS, D1_PARSE_PUT_IMAGES, D1_PARSE_PUTS
};

typedef struct d1_parse_checked {
    bool present, valid;
    uint8_t status, party;
    uint16_t arrival_min;
    char table[RESERVATIONS_TABLE_BYTES];
    uint64_t notes_hash;
} d1_parse_checked;

typedef struct d1_parse_span {
    ev_out *out;
    const d1_parse_brands *brands;
    const d1_content_base *image_base;
    d1_seen_view seen;
    uint32_t first_row, slice_end, resume_offset, pause_offset, element, issued, spare_gaps;
    bool live, paused, misplaced, emit_failed, quiet, tracing;
} d1_parse_span;

typedef struct d1_parse_envelope {
    bool shape_bad, stopped, success, error_taken, result_taken, result_seen, result_failed, code_ok;
    uint8_t error_row, place, member;
    uint32_t skip_depth;
    int64_t error_code, changes;
} d1_parse_envelope;

typedef struct d1_parse_page {
    uint16_t rows, skipped, limit;
    uint8_t flags;
    bool has_prev, last_good;
    uint8_t prev[D1_ID_BYTES], last_row[D1_ID_BYTES], after_issued[D1_ID_BYTES];
    int64_t last_ms;
    uint16_t id_count;
    bool ids_over;
    uint8_t ids[D1_PARSE_MISSING_PAGE][D1_ID_BYTES];
} d1_parse_page;

typedef struct d1_parse_walker {
    jpull_t parser;
    d1_parse_span slice;
    d1_parse_envelope envelope;
    d1_parse_page page;
    d1_parse_checked checked;
    uint16_t operation;
    uint8_t family, kind;
    uint32_t columns;
    uint8_t arg[D1_ARG_BYTES];
    uint64_t trace;
    d1_row row;
    d1_content content;
    char content_tail[CALENDAR_CONTENT_TAIL_MAX];
    unsigned char packed[D1_ROW_TEXT_ROOM];
    char token[D1_PARSE_TOKEN_BYTES];
} d1_parse_walker;

typedef struct d1_parse_job {
    uint64_t go_seq;
    uint32_t call, retry_after_s, first_row, resume_offset;
    uint16_t operation, http_status;
    uint8_t exchanged;
    bool inline_body;
    const uint8_t *arg, *hash;
    const d1_content_base *image_base;
    d1_seen_view seen;
    core_str_t body;
} d1_parse_job;

_Static_assert(sizeof(d1_parse_walker) <= D1_PARSE_SCRATCH_BYTES, "the walker fits the scratch");
_Static_assert(D1_TEXT_ID_BYTES == D1_ID_BYTES, "a text id is a d1 id");
_Static_assert(D1_ROW_GUEST_MAX == RESERVATIONS_NAME_MAX && D1_ROW_PHONE_MAX == RESERVATIONS_PHONE_MAX &&
                   D1_ROW_EMAIL_MAX == RESERVATIONS_EMAIL_MAX && D1_ROW_NOTES_MAX == RESERVATIONS_NOTES_MAX &&
                   D1_ROW_REASON_MAX == RESERVATIONS_REASON_MAX,
               "a row holds the texts of a reservation");
_Static_assert(D1_TABLE_BYTES == RESERVATIONS_TABLE_BYTES && D1_ROW_LANG_BYTES == RESERVATIONS_LANG_BYTES,
               "a row holds the table and the language of a reservation");
_Static_assert((int)D1_ROW_STATUS_ACTIVE == (int)RESERVATIONS_STATUS_ACTIVE &&
                   (int)D1_ROW_STATUS_CANCELLED == (int)RESERVATIONS_STATUS_CANCELLED,
               "a row has the states of a reservation");

void d1_parse_run(const d1_parse_job *job, const d1_parse_brands *brands, d1_parse_walker *walker, ev_out *out);
void d1_parse_give_up(const d1_parse_job *job, uint8_t outcome, ev_out *out);
__attribute__((warn_unused_result)) const d1_parse_book *d1_parse_call_of(const d1_parse_walk *walk, uint64_t go_seq);
__attribute__((warn_unused_result)) bool d1_parse_claims(const d1_parse_walk *walk, uint64_t go_seq);
__attribute__((warn_unused_result)) bool d1_parse_slice_open(const d1_parse_walk *walk, const d1_parse_slice *event);
__attribute__((warn_unused_result)) bool d1_parse_arg_ok(uint16_t operation, const uint8_t *arg);
void d1_parse_walker_start(d1_parse_walker *walker, uint16_t operation, const uint8_t *arg);
__attribute__((warn_unused_result)) d1_parse_walked d1_parse_walk_run(d1_parse_walker *walker, core_str_t body);
void d1_parse_hush(d1_parse_walker *walker, uint8_t family, bool (*issue)(d1_parse_walker *walker));

void d1_parse_row_end(d1_parse_walker *walker);
void d1_parse_row_other(d1_parse_walker *walker);
void d1_parse_resv_end(d1_parse_walker *walker);
void d1_parse_content_end(d1_parse_walker *walker);
__attribute__((warn_unused_result)) bool d1_parse_is_list_op(uint16_t operation);
__attribute__((warn_unused_result)) uint16_t d1_parse_one_more(uint16_t count);
__attribute__((warn_unused_result)) bool d1_parse_issue(d1_parse_walker *walker, uint32_t put, const void *fixed, core_str_t tail);
__attribute__((warn_unused_result)) bool d1_parse_put(ev_out *out, uint32_t put, const void *fixed, core_str_t tail);
__attribute__((warn_unused_result)) bool d1_parse_put_brands(d1_parse_walker *walker);
__attribute__((warn_unused_result)) bool d1_parse_sweep_end(d1_parse_walker *walker, uint32_t put, uint8_t *verdict);
__attribute__((warn_unused_result)) bool d1_parse_drops(d1_parse_walker *walker);

__attribute__((warn_unused_result)) uint8_t d1_parse_finish(d1_parse_walker *walker, uint16_t http_status, uint8_t done[D1_DONE_BYTES]);
__attribute__((warn_unused_result)) uint8_t d1_parse_answer(d1_parse_walker *walker, uint16_t http_status, core_str_t body, uint8_t done[D1_DONE_BYTES]);

__attribute__((warn_unused_result)) size_t d1_parse_error_row(core_str_t message, uint8_t kind);
__attribute__((warn_unused_result)) uint8_t d1_parse_error_verdict(size_t row, int64_t code, uint16_t http_status, char reason[D1_PARSE_REASON_BYTES]);

#endif
