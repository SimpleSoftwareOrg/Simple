#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static uint64_t range_digest(const evstep_watch *watch, uint32_t from, uint32_t upto) {
    uint32_t end = upto < watch->bytes ? upto : watch->bytes;
    if (from >= end) return 0;
    return evstep_word_digest(watch->state + from, end - from);
}

static uint64_t head_digest(const evstep_watch *watch) {
    return range_digest(watch, 0, EVSTEP_GUARD_BYTES);
}

static uint64_t tail_digest(const evstep_watch *watch) {
    uint32_t from = watch->bytes < EVSTEP_GUARD_BYTES ? 0 : watch->bytes - EVSTEP_GUARD_BYTES;
    return range_digest(watch, from, watch->bytes);
}

static uint64_t edges(const evstep_near *near, uint32_t index) {
    uint64_t low = index > 0 ? tail_digest(&near->watches[index - 1u]) : 0;
    uint64_t high = index + 1u < near->count ? head_digest(&near->watches[index + 1u]) : 0;
    return evstep_word_chain(low, high);
}

static uint64_t window(const evstep_watch *watch, const evstep_span *span) {
    uint32_t start;
    uint32_t end;
    if (span->base == NULL) return evstep_word_chain(head_digest(watch), tail_digest(watch));
    start = span->offset;
    end = span->offset + span->bytes;
    return evstep_word_chain(range_digest(watch, start < EVSTEP_GUARD_BYTES ? 0 : start - EVSTEP_GUARD_BYTES, start),
                             range_digest(watch, end, watch->bytes - end < EVSTEP_GUARD_BYTES ? watch->bytes
                                                                                              : end + EVSTEP_GUARD_BYTES));
}

static uint64_t near_digest(const evstep_near *near, const evstep_guard *guard) {
    const evstep_watch *watch = &near->watches[guard->near_index];
    return evstep_word_chain(window(watch, &guard->near_owned), edges(near, guard->near_index));
}

static const unsigned char *home_base(const evstep_work *work, const evstep_span *span) {
    if (span != NULL) return span->base;
    return work->turn.instance == NULL ? NULL : work->turn.instance->state;
}

void evstep_near_before(evstep_work *work, const evstep_span *span) {
    evstep_near *near = work->engine->near;
    work->guard.near_owned = span == NULL ? (evstep_span){.base = NULL, .offset = 0, .bytes = 0} : *span;
    work->guard.near_index = evstep_near_find(near, home_base(work, span));
    if (work->guard.near_index >= near->count) return;
    work->guard.states = near_digest(near, &work->guard);
    work->guard.near_span = span == NULL ? 0 : evstep_span_sum(near, &near->watches[work->guard.near_index], span);
}

bool evstep_near_hold(evstep_work *work) {
    evstep_near *near = work->engine->near;
    evstep_watch *watch;
    work->guard.total_known = false;
    if (work->guard.near_index >= near->count) return true;
    if (near_digest(near, &work->guard) != work->guard.states) return false;
    if (work->guard.near_owned.base == NULL) return true;
    watch = &near->watches[work->guard.near_index];
    watch->sum += evstep_span_sum(near, watch, &work->guard.near_owned) - work->guard.near_span;
    return true;
}
