#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

void icash_parse_receipts_run_open(receipts_run *run, ev_out *out, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]) {
    memset(run, 0, sizeof *run);
    run->out = out;
    run->operation = operation;
    memcpy(&run->arg, arg, sizeof run->arg);
}

static bool list_shape(const icash_doc_survey *survey) {
    return survey->data == ICASH_DOC_SHAPE_OBJECT && survey->list == ICASH_DOC_SHAPE_ARRAY;
}

static uint8_t resumed_slice(receipts_run *run, core_str_t body) {
    if (!icash_parse_receipts_is_list(run->operation)) return RECEIPTS_SLICE_MALFORMED;
    if (run->from_row == 0 || run->from_row >= run->from_offset) return RECEIPTS_SLICE_MALFORMED;
    if (!icash_doc_resume(&run->reader, body, run->from_offset)) return RECEIPTS_SLICE_MALFORMED;
    run->shift = (uint64_t)run->from_offset - icash_doc_prefix_bytes();
    return icash_parse_receipts_listing(run);
}

static void first_done(receipts_run *run) {
    memset(&run->done, 0, sizeof run->done);
    run->done.last_id = run->arg.prev_id;
    run->total_ok = run->survey.total_ok != 0;
    run->done.total = run->total_ok ? run->survey.total : 0;
}

static bool no_such_receipt(const receipts_run *run) {
    return icash_parse_receipts_is_detail(run->operation) && run->survey.message == ICASH_DOC_MESSAGE_NO_SUCH_OPERATION;
}

static uint8_t settled_absent(receipts_run *run) {
    first_done(run);
    run->done.status = 0;
    run->done.skipped = 1;
    run->done.flags = ICASH_PARSE_RECEIPTS_NO_SUCH_RECEIPT;
    return RECEIPTS_SLICE_DONE;
}

uint8_t icash_parse_receipts_slice(receipts_run *run, core_str_t body) {
    if (run->resumed) return resumed_slice(run, body);
    if (!icash_doc_read_survey(&run->reader, body, &run->survey)) return RECEIPTS_SLICE_MALFORMED;
    if (run->survey.status == ICASH_DOC_STATUS_ZERO) {
        return no_such_receipt(run) ? settled_absent(run) : RECEIPTS_SLICE_REFUSED;
    }
    if (run->survey.status != ICASH_DOC_STATUS_ONE || !icash_doc_open(&run->reader, body)) {
        return RECEIPTS_SLICE_MALFORMED;
    }
    first_done(run);
    if (icash_parse_receipts_is_detail(run->operation)) return icash_parse_receipts_receipt(run);
    if (!icash_parse_receipts_is_list(run->operation) || !list_shape(&run->survey)) return RECEIPTS_SLICE_MALFORMED;
    return icash_parse_receipts_listing(run);
}

void icash_parse_receipts_emit_verdict(ev_out *out, const outcall_result *base, const receipts_verdict *verdict) {
    outcall_result result = *base;
    result.outcome = verdict->outcome;
    memcpy(result.done_arg, &verdict->done, sizeof result.done_arg);
    icash_parse_receipts_put_result(out, &result);
}

static void emit_next(ev_out *out, const icash_parse_receipts_walk *walk, const receipts_run *run) {
    icash_parse_next next;
    memset(&next, 0, sizeof next);
    next.go_seq = walk->go_seq;
    next.call = walk->call;
    next.operation = walk->operation;
    next.phase = run->total_ok ? ICASH_PARSE_RECEIPTS_PHASE_TOTAL : 0;
    next.offset = run->next_offset;
    next.rows = run->done.rows;
    memcpy(next.hash, walk->hash, sizeof next.hash);
    memcpy(next.arg, walk->arg, sizeof next.arg);
    memcpy(next.done, &run->done, sizeof next.done);
    icash_parse_receipts_put_next(out, &next);
}

static void emit_data(ev_out *out, const outcall_result *base, const receipts_run *run) {
    outcall_result result = *base;
    icash_done done = run->done;
    done.answer = ICASH_ANSWER_DATA;
    result.commands = run->commands;
    result.outcome = OUTCALL_OUTCOME_OK;
    memcpy(result.done_arg, &done, sizeof result.done_arg);
    icash_parse_receipts_put_result(out, &result);
}

void icash_parse_receipts_conclude(ev_out *out, const icash_parse_receipts_walk *walk, const outcall_result *base,
                                   const receipts_run *run) {
    receipts_verdict verdict;
    uint8_t ended = run->ended;
    bool last_slice = walk->slices >= ICASH_PARSE_RECEIPTS_SLICES_MAX - 1u;
    if (ended == RECEIPTS_SLICE_MORE && (walk->open == 0 || last_slice)) ended = RECEIPTS_SLICE_MALFORMED;
    if (ended == RECEIPTS_SLICE_MORE) {
        emit_next(out, walk, run);
        return;
    }
    if (ended == RECEIPTS_SLICE_DONE) {
        emit_data(out, base, run);
        return;
    }
    icash_parse_receipts_verdict_of(ICASH_ANSWER_MALFORMED, OUTCALL_OUTCOME_BAD_ANSWER, &verdict);
    icash_parse_receipts_emit_verdict(out, base, &verdict);
}
