#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"
#include "systems/outside/shared/outside_patience/tests/patiencefx.h"

enum { MICROS = 1000000, HTTP_TOP = 599, RETRY_TOP = 3600 };

static uint32_t step_of(const clock_tick *tick) {
    return tick->missed == UINT32_MAX ? UINT32_MAX : tick->missed + 1u;
}

static bool given_up_holds(const icash_sync_sync *sync, uint32_t step) {
    icash_ended ended;
    if (icash_sync_fuzz_left_after(sync, ICASH_SYNC_COUNT_CALL, step) != 0) return icash_sync_fuzz_outputs() == 0;
    if (icash_sync_fuzz_outputs() != 1 || !icash_sync_fuzz_output(ICASH_ENDED, &ended, sizeof ended)) return false;
    return ended.call == sync->call && ended.operation == sync->operation && ended.note == ICASH_NOTE_GIVEN_UP &&
           ended.outcome == OUTCALL_OUTCOME_TIMEOUT && ended.http_status == 0;
}

static bool may_start(const icash_sync_sync *sync, uint32_t step, int64_t time_us) {
    if (time_us < MICROS || icash_sync_fuzz_left_after(sync, ICASH_SYNC_COUNT_RETRY, step) != 0) return false;
    return sync->not_configured == 0 || icash_sync_fuzz_left_after(sync, ICASH_SYNC_COUNT_CONFIG, step) == 0;
}

static uint32_t budget_model(const icash_sync_sync *sync, uint16_t operation) {
    bool lists = (operation >= ICASH_OP_ITEMS && operation <= ICASH_OP_OPEN) ||
                 operation == ICASH_OP_GROUPS || operation == ICASH_OP_BACKFILL;
    bool reads = lists || operation == ICASH_OP_RECEIPT || operation == ICASH_OP_LINES;
    uint32_t longest = lists ? (uint32_t)ICASH_SYNC_BUDGET_LIST_MS : (uint32_t)ICASH_SYNC_BUDGET_MS;
    return reads ? patiencefx_limit(sync->late, operation, longest) : longest;
}

static bool want_holds(const icash_sync_sync *sync, const icash_started *started, const outcall_want *want) {
    return want->call == started->call && want->operation == started->operation &&
           want->service == ICASH_SYNC_SERVICE && want->attempts_max == ICASH_SYNC_ATTEMPTS &&
           want->budget_ms == budget_model(sync, started->operation) && memcmp(want->arg, started->arg, sizeof want->arg) == 0;
}

static bool backfill_start_holds(const icash_sync_sync *sync, const icash_started *started, uint32_t step,
                                 int64_t time_us) {
    if (started->operation != ICASH_OP_BACKFILL && started->operation != ICASH_OP_LINES) return true;
    return fuzz_backfill_due(sync, step, time_us / MICROS) && fuzz_backfill_picked(sync, started);
}

static bool started_holds(const icash_sync_sync *sync, uint32_t step, int64_t time_us) {
    icash_started started;
    outcall_want want;
    if (!icash_sync_fuzz_output(ICASH_STARTED, &started, sizeof started)) return false;
    if (!icash_sync_fuzz_output(ICASH_OUTCALL_WANT, &want, sizeof want) || !icash_sync_fuzz_known(started.operation)) return false;
    if (!backfill_start_holds(sync, &started, step, time_us)) return false;
    return started.call == (sync->call == UINT32_MAX ? 1u : sync->call + 1u) && want_holds(sync, &started, &want);
}

static bool tick_outputs_hold(const icash_sync_sync *sync, const fuzz_record *record) {
    const uint16_t order[] = {ICASH_STARTED, ICASH_OUTCALL_WANT};
    uint32_t doubt = fuzz_doubt_owed(sync);
    clock_tick tick;
    memcpy(&tick, record->payload, sizeof tick);
    if (icash_sync_fuzz_known(sync->operation)) return given_up_holds(sync, step_of(&tick));
    if (sync->operation == 0 && record->time_us >= MICROS && doubt < ICASH_SYNC_ADDS) return fuzz_doubt_tells(sync, doubt);
    if (sync->operation != 0 || icash_sync_fuzz_outputs() == 0) return icash_sync_fuzz_outputs() == 0;
    return may_start(sync, step_of(&tick), record->time_us) && icash_sync_fuzz_kinds(order, 2) &&
           started_holds(sync, step_of(&tick), record->time_us);
}

static bool ended_matches(const icash_sync_sync *sync, const outcall_done *done, const icash_ended *ended) {
    uint8_t outcome = done->outcome > OUTCALL_OUTCOME_LOST ? OUTCALL_OUTCOME_UNKNOWN : done->outcome;
    uint32_t retry = done->retry_after_s < RETRY_TOP ? done->retry_after_s : RETRY_TOP;
    uint16_t http = done->http_status <= HTTP_TOP ? done->http_status : 0u;
    return ended->call == sync->call && ended->operation == sync->operation && ended->outcome == outcome &&
           ended->retry_after_s == retry && ended->http_status == http && ended->commands == done->commands &&
           memcmp(ended->done, done->done_arg, sizeof ended->done) == 0;
}

static bool result_kind(uint16_t kind) {
    return kind == OUTSIDE_FOREIGN_POS_CHANGE_DONE || kind == OUTSIDE_FOREIGN_POS_CHANGE_REFUSED ||
           kind == OUTSIDE_FOREIGN_POS_CATEGORY_DONE || kind == OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED;
}

static bool answers(const icash_sync_sync *sync, const outcall_done *done) {
    if (!icash_sync_fuzz_known(sync->operation) || done->service != ICASH_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

static bool ended_output_matches(const icash_sync_sync *sync, const outcall_done *done) {
    icash_ended ended;
    return icash_sync_fuzz_output(ICASH_ENDED, &ended, sizeof ended) && ended_matches(sync, done, &ended);
}

static bool no_such_receipt(const icash_sync_sync *sync, const icash_done *result) {
    return sync->operation == ICASH_OP_RECEIPT && result->status == 0 && result->skipped != 0 &&
           (result->flags & ICASH_SYNC_NO_SUCH_RECEIPT) != 0;
}

static bool spent(const icash_sync_sync *sync) {
    for (uint32_t row = 0; row < ICASH_ABSENT_CAP; row++) {
        const icash_absent_row *line = &sync->absent.rows[row];
        if (line->receipt != 0 && line->receipt == sync->arg.item_id) return line->puts >= ICASH_ABSENT_PUTS;
    }
    return false;
}

static bool marked_as(outcall_done *marked, const icash_sync_sync *sync, uint8_t status) {
    icash_done result;
    memcpy(&result, marked->done_arg, sizeof result);
    result.status = status;
    memcpy(marked->done_arg, &result, sizeof result);
    return ended_output_matches(sync, marked);
}

static bool marked_holds(const icash_sync_sync *sync, const outcall_done *done) {
    outcall_done marked = *done;
    icash_done result;
    memcpy(&result, marked.done_arg, sizeof result);
    if (!no_such_receipt(sync, &result)) return false;
    return marked_as(&marked, sync, MONEY_RECEIPT_VOID) || (spent(sync) && marked_as(&marked, sync, MONEY_RECEIPT_OPEN));
}

static bool two_outputs_hold(const icash_sync_sync *sync, const outcall_done *done) {
    money_sales_receipt put;
    icash_done result;
    memcpy(&result, done->done_arg, sizeof result);
    if (icash_sync_fuzz_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put)) {
        return no_such_receipt(sync, &result) && !spent(sync) && put.receipt == sync->arg.item_id && put.status == MONEY_RECEIPT_VOID &&
               ended_output_matches(sync, done);
    }
    if (!result_kind(icash_sync_fuzz_output_kind(0)) || done->outcome > OUTCALL_OUTCOME_REFUSED) return false;
    return ended_output_matches(sync, done);
}

static bool done_outputs_hold(const icash_sync_sync *sync, const fuzz_record *record) {
    outcall_done done;
    uint32_t outputs = icash_sync_fuzz_outputs();
    memcpy(&done, record->payload, sizeof done);
    if (!answers(sync, &done)) return outputs == 0;
    if (outputs < 1 || outputs > 2 || icash_sync_fuzz_output_kind(outputs - 1u) != ICASH_ENDED) return false;
    if (outputs == 2) return two_outputs_hold(sync, &done);
    return ended_output_matches(sync, &done) || marked_holds(sync, &done);
}

static bool listed_valid(const icash_listed *listed) {
    if (listed->listing < ICASH_LISTING_COMPLETED || listed->listing > ICASH_LISTING_BACKFILL) return false;
    if (listed->count > ICASH_LISTED_IDS || listed->reserved != 0 || listed->flags > ICASH_LISTED_FLAGS_MAX) return false;
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) {
        if ((index < listed->count) != (listed->ids[index] != 0)) return false;
    }
    return true;
}

static bool queued_ids_hold(const icash_sync_sync *sync, const icash_queued *queued) {
    static icash_sync_sync grown;
    if (queued->count > ICASH_LISTED_IDS || queued->overflow > 1u || (queued->count == 0 && queued->overflow == 0)) {
        return false;
    }
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) {
        if ((index < queued->count) != (queued->ids[index] != 0)) return false;
    }
    grown = *sync;
    for (uint32_t index = 0; index < queued->count; index++) {
        grown.queue[((uint32_t)grown.queue_head + grown.queue_len) % ICASH_SYNC_QUEUE_CAP] = queued->ids[index];
        grown.queue_len++;
    }
    return sync->queue_len + queued->count > ICASH_SYNC_QUEUE_CAP ||
           fuzz_queue_holds(sync, &grown, queued->ids, queued->count);
}

static bool listed_outputs_hold(const icash_sync_sync *sync, const fuzz_record *record) {
    icash_listed listed;
    icash_queued queued;
    memcpy(&listed, record->payload, sizeof listed);
    if (!listed_valid(&listed) || icash_sync_fuzz_outputs() == 0) return icash_sync_fuzz_outputs() == 0;
    if (listed.listing == ICASH_LISTING_BACKFILL) return false;
    if (listed.listing == ICASH_LISTING_OPEN && (listed.flags & ICASH_LISTED_UNSORTED) != 0) return false;
    if (icash_sync_fuzz_outputs() != 1 || !icash_sync_fuzz_output(ICASH_QUEUED, &queued, sizeof queued)) return false;
    return queued.listing == listed.listing && queued_ids_hold(sync, &queued);
}

static const icash_sync_sent *booked(const icash_sync_sync *sync, uint64_t seq) {
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP; index++) {
        if (sync->book[index].open != 0 && sync->book[index].seq == seq) return &sync->book[index];
    }
    return NULL;
}

static bool write_of(uint16_t operation) {
    return operation >= ICASH_OP_ADD && operation <= ICASH_OP_GROUP_UPDATE && operation != ICASH_OP_GROUPS;
}

static bool refused_outputs_hold(const icash_sync_sync *sync, const fuzz_record *record) {
    ev_step_refused refusal;
    icash_unsure unsure;
    const icash_sync_sent *found;
    memcpy(&refusal, record->payload, sizeof refusal);
    found = booked(sync, refusal.origin_seq);
    if (refusal.origin_seq == 0 || refusal.origin_system != BENCH_SYSTEM || found == NULL) return icash_sync_fuzz_outputs() == 0;
    if (!write_of(found->operation)) return icash_sync_fuzz_outputs() == 0;
    if (icash_sync_fuzz_outputs() != 1 || !icash_sync_fuzz_output(ICASH_UNSURE, &unsure, sizeof unsure)) return false;
    return unsure.change == found->change && unsure.operation == found->operation;
}

bool icash_sync_fuzz_outputs_hold(const icash_sync_sync *sync, uint16_t kind, const fuzz_record *record) {
    if (kind == ICASH_CLOCK_TICK) return tick_outputs_hold(sync, record);
    if (kind == ICASH_OUTCALL_DONE) return done_outputs_hold(sync, record);
    if (kind == ICASH_LISTED) return listed_outputs_hold(sync, record);
    return refused_outputs_hold(sync, record);
}
