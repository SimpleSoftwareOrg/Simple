#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { RETRY_MOST = 3600, STATUS_MOST = 599, SLICE_ROWS = 64, ROWS_MOST = 832, PAYEE_SLICE = 32, PAYEES_MOST = 128 };

static uint8_t driver_outcome(uint8_t driver) {
    static const uint8_t outcomes[10] = {OUTCALL_OUTCOME_OK,          OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE,
                                         OUTCALL_OUTCOME_TIMEOUT,     OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,
                                         OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_LIMITED,  OUTCALL_OUTCOME_TOO_LARGE,
                                         OUTCALL_OUTCOME_UNKNOWN};
    return driver < 10u ? outcomes[driver] : (uint8_t)OUTCALL_OUTCOME_UNKNOWN;
}

void viva_fuzz_record_set(viva_fuzz_record *record, uint16_t kind, const void *payload, uint32_t len) {
    memset(record, 0, sizeof *record);
    record->kind = kind;
    record->len = len;
    memcpy(record->payload, payload, len);
}

void viva_fuzz_expect_add(viva_fuzz_expect *expect, uint16_t kind, const void *payload, uint32_t len) {
    viva_parse_fuzz_require(expect->count < VIVA_FUZZ_EXPECTED_MAX);
    viva_fuzz_record_set(&expect->records[expect->count], kind, payload, len);
    expect->count++;
}

static void result_base(const viva_fuzz_call *call, bool first, outcall_result *result) {
    memset(result, 0, sizeof *result);
    result->go_seq = 1;
    result->retry_after_s = call->answered.retry_after_s < RETRY_MOST ? call->answered.retry_after_s : RETRY_MOST;
    result->http_status = call->answered.status <= STATUS_MOST ? call->answered.status : 0u;
    result->exchanged = call->answered.exchanged != 0 ? 1u : 0u;
    if (first) return;
    result->http_status = VIVA_PARSE_HTTP_OK;
    result->exchanged = 1;
}

static void plain_result(viva_fuzz_call *call, uint8_t outcome, const void *done) {
    outcall_result result;
    result_base(call, true, &result);
    result.outcome = outcome;
    memcpy(result.done_arg, done, sizeof result.done_arg);
    viva_fuzz_expect_add(&call->expect, VIVA_OUTCALL_RESULT, &result, sizeof result);
}

static uint32_t commands_of(uint16_t operation, const viva_done *done) {
    uint32_t extra = 0;
    if (operation == VIVA_OP_SALES) {
        extra += (done->flags & VIVA_DONE_STARTED_FROM_CONFIG) != 0 ? 1u : 0u;
        extra += (done->flags & VIVA_DONE_MARKED) != 0 ? 1u : 0u;
    }
    if (operation == VIVA_OP_BENEFICIARIES && (done->flags & VIVA_DONE_LIST_COMPLETE) != 0) extra = 1;
    return done->put + extra;
}

void viva_fuzz_expect_result(viva_fuzz_call *call, uint8_t outcome, const viva_done *done, bool first) {
    outcall_result result;
    viva_done kept;
    memset(&kept, 0, sizeof kept);
    result_base(call, first, &result);
    result.outcome = outcome;
    kept.from_utc = done->from_utc;
    kept.to_utc = done->to_utc;
    kept.error_code = done->error_code;
    kept.answer = done->answer;
    if (done->answer == VIVA_ANSWER_DATA) {
        kept = *done;
        result.commands = commands_of(call->operation, done);
    }
    memcpy(result.done_arg, &kept, sizeof kept);
    viva_fuzz_expect_add(&call->expect, VIVA_OUTCALL_RESULT, &result, sizeof result);
}

void viva_fuzz_expect_next(viva_fuzz_call *call, uint32_t offset, uint32_t rows, const viva_done *done) {
    viva_parse_next next;
    viva_parse_slice slice;
    memset(&next, 0, sizeof next);
    memset(&slice, 0, sizeof slice);
    next.go_seq = 1;
    next.call = BENCH_CALL;
    next.operation = call->operation;
    next.phase = call->operation == VIVA_OP_BENEFICIARIES ? 1u : 0u;
    next.offset = offset;
    next.rows = rows;
    memcpy(next.hash, call->answered.blob_hash, sizeof next.hash);
    memcpy(next.arg, &call->arg, sizeof next.arg);
    memcpy(next.done, done, sizeof next.done);
    viva_fuzz_expect_add(&call->expect, VIVA_PARSE_NEXT, &next, sizeof next);
    slice.go_seq = 1;
    slice.offset = offset;
    slice.rows = rows;
    slice.phase = next.phase;
    memcpy(slice.hash, next.hash, sizeof slice.hash);
    viva_fuzz_expect_add(&call->expect, VIVA_PARSE_SLICE, &slice, sizeof slice);
}

static void malformed(viva_fuzz_call *call, uint8_t outcome, viva_done *done) {
    done->answer = VIVA_ANSWER_MALFORMED;
    done->error_code = 0;
    viva_fuzz_expect_result(call, outcome, done, true);
}

static void token_expect(viva_fuzz_call *call) {
    const outcall_answered *answered = &call->answered;
    viva_done refused = {.answer = VIVA_ANSWER_MALFORMED};
    viva_done_token token = {.answer = VIVA_ANSWER_TOKEN};
    uint64_t lifetime = answered->plain_number[0];
    bool given = answered->captured != 0 && answered->plain_count > 0 && answered->plain_state[0] == 1u &&
                 lifetime >= VIVA_TOKEN_LIFE_MIN_S && lifetime <= VIVA_TOKEN_LIFE_MAX_S;
    if (answered->status == 429u) {
        refused.answer = VIVA_ANSWER_HTTP_ERROR;
        plain_result(call, OUTCALL_OUTCOME_LIMITED, &refused);
    } else if (answered->status == 400u || answered->status == 401u) {
        refused.answer = VIVA_ANSWER_TOKEN_REFUSED;
        plain_result(call, OUTCALL_OUTCOME_UNAUTHORIZED, &refused);
    } else if (answered->status == 200u && given) {
        token.expires_in_s = (uint32_t)lifetime;
        plain_result(call, OUTCALL_OUTCOME_OK, &token);
    } else {
        plain_result(call, OUTCALL_OUTCOME_BAD_ANSWER, &refused);
    }
}

static bool start_day(const viva_fuzz_call *call, int32_t *day) {
    int64_t now = call->arg.now_utc;
    if (now <= 0) return false;
    if (call->config.start_set != 0) {
        *day = call->config.start_day;
        return *day >= BANK_DAY_MIN && *day <= BANK_DAY_MAX;
    }
    if (now <= VIVA_PARSE_DEFAULT_HISTORY_S) return false;
    *day = eutime_local_day(now - VIVA_PARSE_DEFAULT_HISTORY_S, VIVA_PARSE_UTC_OFFSET_S);
    return true;
}

static bool window(const viva_fuzz_call *call, viva_done *done) {
    const viva_arg *arg = &call->arg;
    int32_t day = 0;
    int64_t start;
    if (!start_day(call, &day)) return false;
    start = eutime_local_to_utc(day, VIVA_PARSE_START_SECOND_OF_DAY, VIVA_PARSE_UTC_OFFSET_S);
    if (call->operation == VIVA_OP_SALES && arg->from_utc == 0) {
        done->from_utc = start;
        done->to_utc = start + VIVA_PARSE_START_WINDOW_S;
        return start > 0;
    }
    if (call->operation == VIVA_OP_SALES) {
        done->from_utc = arg->from_utc;
        done->to_utc = arg->to_utc;
        return arg->from_utc >= 0 && arg->to_utc > arg->from_utc && arg->to_utc - arg->from_utc <= VIVA_PARSE_WINDOW_LIMIT_S;
    }
    if (call->operation != VIVA_OP_ACCOUNT_TXNS) return true;
    done->from_utc = arg->from_utc == 0 ? start : arg->from_utc;
    done->to_utc = arg->to_utc == 0 ? arg->now_utc : arg->to_utc;
    return arg->page != 0 && done->from_utc > 0 && done->to_utc > 0;
}

static bool status_expect(viva_fuzz_call *call, viva_done *done) {
    uint16_t status = call->answered.status;
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    if (status == 200u) return true;
    done->answer = VIVA_ANSWER_HTTP_ERROR;
    if (status == 429u) outcome = OUTCALL_OUTCOME_LIMITED;
    if (status == 401u || status == 403u) outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    if (status == 204u && call->operation == VIVA_OP_ACCOUNT_TXNS) {
        done->answer = VIVA_ANSWER_END;
        outcome = OUTCALL_OUTCOME_OK;
    }
    viva_fuzz_expect_result(call, outcome, done, true);
    return false;
}

static bool shape_ok(const viva_fuzz_call *call) {
    const viva_fuzz_envelope *envelope = &call->envelope;
    if (call->operation != VIVA_OP_SALES) return envelope->root == VIVA_FUZZ_ROOT_ARRAY;
    if (envelope->root != VIVA_FUZZ_ROOT_OBJECT || envelope->success != VIVA_FUZZ_FLAG_TRUE) return false;
    return !envelope->error_bad && envelope->error_code == 0 && envelope->list == VIVA_FUZZ_LIST_ARRAY;
}

static bool body_expect(viva_fuzz_call *call, viva_done *done) {
    const viva_fuzz_envelope *envelope = &call->envelope;
    if (call->blob_missing || envelope->broken) {
        malformed(call, OUTCALL_OUTCOME_BAD_ANSWER, done);
        return false;
    }
    if (shape_ok(call)) return true;
    if (envelope->root != VIVA_FUZZ_ROOT_OBJECT ||
        (envelope->success != VIVA_FUZZ_FLAG_FALSE && (envelope->error_bad || envelope->error_code == 0))) {
        malformed(call, OUTCALL_OUTCOME_BAD_ANSWER, done);
        return false;
    }
    done->answer = VIVA_ANSWER_API_ERROR;
    done->error_code = envelope->error_bad ? 0u : envelope->error_code;
    viva_fuzz_expect_result(call, OUTCALL_OUTCOME_REFUSED, done, true);
    return false;
}

static bool size_expect(viva_fuzz_call *call, viva_done *done) {
    if (call->operation == VIVA_OP_BENEFICIARIES) return true;
    if (call->elements > ROWS_MOST) {
        malformed(call, OUTCALL_OUTCOME_TOO_LARGE, done);
        return false;
    }
    if (!call->blob && call->elements > SLICE_ROWS) {
        malformed(call, OUTCALL_OUTCOME_BAD_ANSWER, done);
        return false;
    }
    return true;
}

void viva_fuzz_expect_call(viva_fuzz_call *call) {
    static const uint8_t zero[VIVA_DONE_BYTES];
    viva_done done;
    memset(&done, 0, sizeof done);
    call->expect.count = 0;
    if (call->driver != 0) {
        plain_result(call, driver_outcome(call->driver), zero);
        return;
    }
    if (call->operation == VIVA_OP_TOKEN) {
        token_expect(call);
        return;
    }
    if (!window(call, &done)) {
        memset(&done, 0, sizeof done);
        malformed(call, OUTCALL_OUTCOME_BAD_ANSWER, &done);
        return;
    }
    if (!status_expect(call, &done) || !body_expect(call, &done) || !size_expect(call, &done)) return;
    if (call->operation == VIVA_OP_BENEFICIARIES) viva_fuzz_expect_payees(call, &done);
    else viva_fuzz_expect_walk(call, &done);
}

static void put_mark(viva_fuzz_call *call, int64_t up_to, viva_done *done, uint8_t flag) {
    bank_cardpay_mark mark = {.up_to_utc = up_to};
    viva_fuzz_expect_add(&call->expect, OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark);
    done->flags |= flag;
}

static void walk_rows(viva_fuzz_call *call, uint32_t first, uint32_t last, viva_done *done) {
    for (uint32_t index = first; index < last; index++) {
        const viva_fuzz_record *record = &call->records[index];
        done->rows++;
        if (!call->puts[index]) {
            done->skipped++;
            continue;
        }
        viva_fuzz_expect_add(&call->expect, record->kind, record->payload, record->len);
        done->put++;
        if (call->operation == VIVA_OP_SALES) {
            const bank_cardpay_sale *sale = (const bank_cardpay_sale *)(const void *)record->payload;
            if (sale->ins_utc > done->newest_utc) done->newest_utc = sale->ins_utc;
        }
    }
}

static void walk_end(viva_fuzz_call *call, viva_done *done, bool first) {
    if (call->operation == VIVA_OP_ACCOUNT_TXNS && done->rows < VIVA_PARSE_TXN_PAGE_ROWS) {
        done->flags |= VIVA_DONE_LIST_COMPLETE;
    }
    if (call->operation == VIVA_OP_SALES && (call->arg.flags & VIVA_ARG_LAST_WINDOW) != 0 && call->arg.mark_utc > 0) {
        put_mark(call, call->arg.mark_utc, done, VIVA_DONE_MARKED);
    }
    done->answer = VIVA_ANSWER_DATA;
    viva_fuzz_expect_result(call, OUTCALL_OUTCOME_OK, done, first);
}

void viva_fuzz_expect_walk(viva_fuzz_call *call, viva_done *done) {
    for (uint32_t step = 0;; step++) {
        uint32_t first = step * SLICE_ROWS;
        uint32_t last = call->elements - first > SLICE_ROWS ? first + SLICE_ROWS : call->elements;
        if (step == 0 && call->operation == VIVA_OP_SALES && call->arg.from_utc == 0 && done->from_utc > 0) {
            put_mark(call, done->from_utc, done, VIVA_DONE_STARTED_FROM_CONFIG);
        }
        walk_rows(call, first, last, done);
        if (last == call->elements) {
            walk_end(call, done, step == 0);
            return;
        }
        if (step >= VIVA_PARSE_SLICES_MAX - 1u) {
            done->answer = VIVA_ANSWER_MALFORMED;
            viva_fuzz_expect_result(call, OUTCALL_OUTCOME_BAD_ANSWER, done, step == 0);
            return;
        }
        viva_fuzz_expect_next(call, call->starts[last], last, done);
    }
}
