#include "lib/ds/idlerule/idlerule.h"

#include <stdbool.h>
#include <stdint.h>

static uint64_t amount_of(int64_t figure) {
    return figure > 0 ? (uint64_t)figure : 0;
}

static uint64_t larger(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

static uint32_t at_most(uint64_t wanted, uint32_t most) {
    if (wanted >= most) return most;
    return wanted & UINT32_MAX;
}

static uint64_t pieces_for(uint64_t amount, uint64_t piece) {
    return amount / piece + (amount % piece != 0 ? 1u : 0u);
}

static uint64_t missing(int64_t kept, int64_t has) {
    return has >= 0 && has < kept ? (uint64_t)(kept - has) : 0;
}

static uint64_t pieces_beside(int64_t has, int64_t kept, int64_t piece) {
    return has > kept ? (uint64_t)((has - kept) / piece) : 0;
}

static uint32_t step_of(uint32_t running) {
    return running < IDLERULE_RUNNING_A_STEP ? 1u : running / IDLERULE_RUNNING_A_STEP;
}

static bool settings_fit(const idlerule_settings *settings) {
    bool kept = settings->kept_processor_milli >= 0 && settings->kept_memory_kib >= 0;
    bool limits = settings->highest_heat >= 0 && settings->highest_wait_milli >= 0;
    return settings->on && kept && limits && settings->piece_memory_kib > 0;
}

static bool waits_too_long(int64_t wait, int64_t highest) {
    return wait < 0 || wait > highest;
}

static uint64_t over_processor(const idlerule_settings *settings, const idlerule_now *now) {
    return pieces_for(missing(settings->kept_processor_milli, now->free_processor_milli), IDLERULE_PIECE_MILLI);
}

static uint64_t over_memory(const idlerule_settings *settings, const idlerule_now *now) {
    uint64_t wanted = missing(settings->kept_memory_kib, now->free_memory_kib);
    if (now->work_waits) wanted += amount_of(now->work_memory_kib);
    return pieces_for(wanted, amount_of(settings->piece_memory_kib));
}

static uint64_t over_work(const idlerule_now *now) {
    if (!now->work_waits) return 0;
    return now->work_memory_kib < 0 ? UINT32_MAX : 1u;
}

static uint64_t over_limits(const idlerule_settings *settings, const idlerule_now *now, uint32_t running) {
    bool hot = now->heat > settings->highest_heat;
    bool processor = waits_too_long(now->processor_wait_milli, settings->highest_wait_milli);
    bool memory = waits_too_long(now->memory_wait_milli, settings->highest_wait_milli);
    return hot || processor || memory ? step_of(running) : 0;
}

static uint64_t too_many(const idlerule_settings *settings, const idlerule_now *now, uint32_t running) {
    uint64_t stop = running > settings->most_pieces ? running - settings->most_pieces : 0;
    stop = larger(stop, over_processor(settings, now));
    stop = larger(stop, over_memory(settings, now));
    stop = larger(stop, over_work(now));
    return larger(stop, over_limits(settings, now, running));
}

static uint32_t room_for(const idlerule_settings *settings, const idlerule_now *now, uint32_t running) {
    int64_t highest = settings->highest_wait_milli;
    bool cool = now->heat >= 0 && now->heat < settings->highest_heat;
    bool calm = now->processor_wait_milli < highest && now->memory_wait_milli < highest;
    uint32_t start = at_most(step_of(running), settings->most_pieces - running);
    start = at_most(pieces_beside(now->free_memory_kib, settings->kept_memory_kib, settings->piece_memory_kib), start);
    start = at_most(pieces_beside(now->free_processor_milli, settings->kept_processor_milli, IDLERULE_PIECE_MILLI), start);
    return cool && calm ? start : 0;
}

idlerule_answer idlerule_next(const idlerule_settings *settings, const idlerule_now *now, uint32_t running) {
    uint64_t stop = settings_fit(settings) ? too_many(settings, now, running) : UINT32_MAX;
    if (stop > 0) return (idlerule_answer){.stop = at_most(stop, running)};
    return (idlerule_answer){.start = room_for(settings, now, running)};
}
