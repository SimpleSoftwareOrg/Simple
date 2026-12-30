#include "lib/base/core/narrow.h"
#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"
#include "systems/outside/shared/outside_patience/outside_patience.h"

enum { MICROS_PER_SECOND = 1000000 };

static const uint16_t stream_operations[D1_SYNC_STREAMS] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES,
                                                           D1_OP_RESV_ALL, D1_OP_RESV_MISSING, D1_OP_EVENT_CONTENT};

static const uint32_t stream_periods[D1_SYNC_STREAMS] = {D1_SYNC_RESV_PERIOD_S, D1_SYNC_CALENDAR_PERIOD_S,
                                                         D1_SYNC_CALENDAR_PERIOD_S, D1_SYNC_RECONCILE_PERIOD_S,
                                                         D1_SYNC_RECONCILE_PERIOD_S, D1_SYNC_CALENDAR_PERIOD_S};

int64_t d1_sync_seconds(int64_t time_us) {
    if (time_us <= 0) return 0;
    return time_us / MICROS_PER_SECOND;
}

uint16_t d1_sync_add_count(uint16_t count, uint16_t more) {
    return core_at_most_u16((uint64_t)count + more, D1_SYNC_COUNT_MAX);
}

static uint16_t bit_of(uint32_t count) {
    return (1u << count) & UINT16_MAX;
}

void d1_sync_set_count(d1_sync_sync *sync, uint32_t count, uint32_t seconds) {
    if (count >= D1_SYNC_COUNTS) return;
    sync->left_s[count] = seconds;
    sync->fresh = sync->fresh | bit_of(count);
}

uint32_t d1_sync_left_after(const d1_sync_sync *sync, uint32_t count, uint32_t step_s) {
    uint32_t left;
    if (sync == NULL || count >= D1_SYNC_COUNTS) return 0;
    left = sync->left_s[count];
    if ((sync->fresh & bit_of(count)) != 0u) return left;
    return left > step_s ? left - step_s : 0u;
}

bool d1_sync_count_over(const d1_sync_sync *sync, uint32_t count, uint32_t step_s) {
    return d1_sync_left_after(sync, count, step_s) == 0u;
}

void d1_sync_count_down(d1_sync_sync *sync, uint32_t step_s) {
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) {
        sync->left_s[count] = d1_sync_left_after(sync, count, step_s);
    }
    sync->fresh = 0;
}

uint32_t d1_sync_step_of(uint32_t missed) {
    return missed < UINT32_MAX ? missed + 1u : UINT32_MAX;
}

uint8_t d1_sync_outcome_of(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_LOST ? OUTCALL_OUTCOME_UNKNOWN : outcome;
}

bool d1_sync_operation_known(uint16_t operation) {
    return operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_EVENT_CONTENT;
}

bool d1_sync_is_change(uint16_t operation) {
    return operation == D1_OP_CHECK || operation == D1_OP_PUSH;
}

uint8_t d1_sync_stream_of(uint16_t operation) {
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        if (stream_operations[stream] == operation) return stream;
    }
    return D1_SYNC_NO_STREAM;
}

uint16_t d1_sync_operation_of(uint8_t stream) {
    return stream < D1_SYNC_STREAMS ? stream_operations[stream] : D1_SYNC_OPERATION_NONE;
}

uint32_t d1_sync_period_s(uint8_t stream) {
    return stream < D1_SYNC_STREAMS ? stream_periods[stream] : (uint32_t)D1_SYNC_RECONCILE_PERIOD_S;
}

static const uint32_t d1_sync_backoff_factor = 2;

uint32_t d1_sync_retry_s(uint8_t rounds) {
    uint32_t wait = D1_SYNC_RETRY_FIRST_S;
    for (uint8_t round = 1; round < rounds && wait < D1_SYNC_RETRY_MAX_S; round++) wait *= d1_sync_backoff_factor;
    return wait < D1_SYNC_RETRY_MAX_S ? wait : D1_SYNC_RETRY_MAX_S;
}

uint32_t d1_sync_wait_s(uint8_t streak, uint32_t retry_after_s) {
    uint32_t asked = retry_after_s < D1_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : D1_SYNC_RETRY_AFTER_MAX_S;
    uint32_t retry = d1_sync_retry_s(streak);
    return asked > retry ? asked : retry;
}

uint32_t d1_sync_budget_of(const d1_sync_sync *sync, uint16_t operation) {
    if (operation == D1_OP_PUSH) return D1_SYNC_BUDGET_WRITE_MS;
    return outside_patience_ms(sync->late, operation, D1_SYNC_BUDGET_READ_MS);
}
