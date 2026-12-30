#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/outside/icash/icash_doc/icash_doc.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_glue.h"

enum { RECEIPTS_KIND_PUT_RECEIPT = 0, RECEIPTS_KIND_TAKEN_UP_TO = 1, RECEIPTS_KIND_LISTED = 2, RECEIPTS_KINDS = 3 };

enum { RECEIPTS_ROW_GO_ON = 0, RECEIPTS_ROW_STOP = 1, RECEIPTS_ROW_FAIL = 2 };

enum { RECEIPTS_TAKE_SKIP = 0, RECEIPTS_TAKE_DONE = 1, RECEIPTS_TAKE_FAIL = 2 };

enum { RECEIPTS_SLICE_MORE = 0, RECEIPTS_SLICE_DONE = 1, RECEIPTS_SLICE_MALFORMED = 2, RECEIPTS_SLICE_REFUSED = 3 };

enum {
    RECEIPTS_ROW_UNKNOWN = 0,
    RECEIPTS_ROW_NORMAL = 1,
    RECEIPTS_ROW_DELETED = 2,
    RECEIPTS_ROW_POS_OPEN = 3,
    RECEIPTS_ROW_TEMP = 4
};

enum {
    RECEIPTS_KEY_ID,
    RECEIPTS_KEY_STATUS,
    RECEIPTS_KEY_TYPE,
    RECEIPTS_KEY_COMPLETE,
    RECEIPTS_KEY_POS_COMPLETE,
    RECEIPTS_KEY_CREATE,
    RECEIPTS_KEY_REGISTER,
    RECEIPTS_KEY_PAYED,
    RECEIPTS_OP_KEYS
};

typedef struct receipts_verdict {
    icash_done done;
    uint8_t outcome;
    uint8_t reserved[7];
} receipts_verdict;

typedef struct receipts_op_row {
    uint32_t receipt;
    uint32_t reg_id;
    int64_t complete_utc;
    int64_t pos_complete_utc;
    int64_t create_utc;
    int64_t payed_cents;
    uint8_t status;
    uint8_t kind;
    bool receipt_ok;
    bool reg_ok;
    bool complete_ok;
    bool pos_complete_ok;
    bool create_ok;
    bool bad;
} receipts_op_row;

typedef struct receipts_receipt_row {
    receipts_op_row base;
    int64_t cash;
    int64_t card;
    int64_t other;
    int64_t tip;
    bool bad;
} receipts_receipt_row;

typedef struct receipts_payment {
    int64_t sum;
    uint32_t type;
    bool type_ok;
    bool sum_ok;
} receipts_payment;

typedef struct receipts_line {
    int64_t quantity;
    int64_t price;
    bool normal;
    bool tip;
    bool quantity_ok;
    bool price_ok;
} receipts_line;

typedef struct receipts_chunk {
    uint32_t ids[ICASH_LISTED_IDS];
    uint32_t prev;
    uint32_t last;
    uint8_t listing;
    uint8_t count;
    bool unsorted;
} receipts_chunk;

typedef struct receipts_run receipts_run;

typedef struct receipts_fields {
    const char *const *keys;
    uint8_t count;
    uint8_t (*field)(receipts_run *run, uint8_t key, jpull_kind_t kind);
} receipts_fields;

struct receipts_run {
    icash_doc_reader reader;
    icash_doc_survey survey;
    icash_arg arg;
    icash_done done;
    receipts_chunk chunk;
    receipts_receipt_row row;
    receipts_payment payment;
    receipts_line line;
    outcall_result base;
    receipts_verdict verdict;
    ev_out *out;
    const icash_parse_receipts_tills *tills;
    uint64_t shift;
    int64_t newest_utc;
    uint32_t last_read;
    uint32_t from_row;
    uint32_t from_offset;
    uint32_t row_offset;
    uint32_t next_offset;
    uint32_t commands;
    uint32_t emitted[RECEIPTS_KINDS];
    uint16_t operation;
    uint8_t ended;
    bool resumed;
    bool total_ok;
    bool untimely;
    bool stopped;
    bool failed;
};

typedef struct receipts_room {
    receipts_run run;
    icash_parse_receipts_receipts after;
    ev_head head;
} receipts_room;

_Static_assert(sizeof(receipts_room) <= sizeof(icash_parse_receipts_scratch), "the run and a copy of the receipts fit the scratch");

__attribute__((warn_unused_result)) int32_t icash_parse_receipts_clamp(int64_t value);
__attribute__((warn_unused_result)) bool icash_parse_receipts_local_utc(core_str_t text, int64_t *utc);

__attribute__((warn_unused_result)) bool icash_parse_receipts_to_data(icash_doc_reader *reader, jpull_kind_t *kind);
__attribute__((warn_unused_result)) bool icash_parse_receipts_members(receipts_run *run, const receipts_fields *fields, bool *repeated);
__attribute__((warn_unused_result)) bool icash_parse_receipts_walk_rows(receipts_run *run, const receipts_fields *fields);
__attribute__((warn_unused_result)) bool icash_parse_receipts_issue(receipts_run *run, uint8_t which, const void *record);
__attribute__((warn_unused_result)) bool icash_parse_receipts_room(const receipts_run *run, uint32_t puts, uint32_t listed);

__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_op_field(receipts_run *run, uint8_t key, jpull_kind_t kind);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_register_of(const icash_parse_receipts_tills *tills, const receipts_op_row *row);
__attribute__((warn_unused_result)) bool icash_parse_receipts_kind_ok(const receipts_op_row *row);
__attribute__((warn_unused_result)) bool icash_parse_receipts_pay_type_in(const uint32_t *ids, uint8_t count, uint32_t value);
__attribute__((warn_unused_result)) int32_t icash_parse_receipts_night(int64_t utc);

__attribute__((warn_unused_result)) bool icash_parse_receipts_chunk_add(receipts_run *run, uint32_t receipt);
__attribute__((warn_unused_result)) bool icash_parse_receipts_chunk_flush(receipts_run *run, bool end);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_listing(receipts_run *run);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_listing_row(receipts_run *run, bool repeated);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_receipt(receipts_run *run);

__attribute__((warn_unused_result)) const icash_parse_receipts_tills *icash_parse_receipts_tills_of(const ev_view *view);
__attribute__((warn_unused_result)) bool icash_parse_receipts_walk_in_ranges(const icash_parse_receipts_walk *walk);
__attribute__((warn_unused_result)) bool icash_parse_receipts_put_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) bool icash_parse_receipts_put_next(ev_out *out, const icash_parse_next *event);

void icash_parse_receipts_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
__attribute__((warn_unused_result)) bool icash_parse_receipts_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_parse_receipts_slice_decide(const ev_view *view, const ev_head *head, const icash_parse_slice *event, ev_out *out);
void icash_parse_receipts_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void icash_parse_receipts_run_open(receipts_run *run, ev_out *out, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_slice(receipts_run *run, core_str_t body);

void icash_parse_receipts_verdict_of(uint8_t answer, uint8_t outcome, receipts_verdict *verdict);
void icash_parse_receipts_http(uint16_t status, receipts_verdict *verdict);
__attribute__((warn_unused_result)) uint8_t icash_parse_receipts_driver_outcome(uint8_t outcome);
void icash_parse_receipts_error(const icash_doc_survey *survey, receipts_verdict *verdict);

__attribute__((warn_unused_result)) const icash_parse_receipts_go *icash_parse_receipts_go_of(const icash_parse_receipts_receipts *receipts,
                                                                                              uint64_t go_seq);
__attribute__((warn_unused_result)) bool icash_parse_receipts_is_list(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_parse_receipts_is_mine(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_parse_receipts_is_detail(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_parse_receipts_emit_verdict(ev_out *out, const outcall_result *base, const receipts_verdict *verdict);
__attribute__((warn_unused_result)) bool icash_parse_receipts_conclude(ev_out *out, const icash_parse_receipts_walk *walk, const outcall_result *base,
                                                                       const receipts_run *run);

#endif
