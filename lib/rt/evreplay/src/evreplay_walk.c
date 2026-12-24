#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static bool is_stream(const rawfile_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static void new_group(evreplay *replay) {
    if (replay->produced > 0 && replay->produced <= replay->area_cap) memset(replay->area, 0, replay->produced);
    replay->produced = 0;
    replay->compared = 0;
    replay->refused = false;
    replay->unrouted_step = false;
}

static uint16_t system_of(const rawfile_record *record) {
    return (uint16_t)(record->system - 1u);
}

static bool is_newer(const evreplay *replay, const rawfile_record *record) {
    uint16_t system = system_of(record);
    if (!replay->config.fold_only || record->system == 0) return false;
    if (evlink_is_future(&replay->links, system)) return true;
    return evlink_ahead_covers(&replay->links, system, record->head.kind);
}

static evreplay_rc check_known(evreplay *replay, const rawfile_record *record) {
    const evplan_kind *row;
    if (record->system == 0 || record->system > evreplay_systems(replay)) {
        return evreplay_fail(replay, EVREPLAY_SYSTEMS, record);
    }
    row = evplan_kind_of(&replay->plan, system_of(record), record->head.kind);
    if (row == NULL || row->entry == NULL) return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    if (evcat_layout(row->entry, record->payload, record->head.len) != EVCAT_VALID) {
        return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    }
    return EVREPLAY_SAME;
}

static evreplay_rc check_stored(evreplay *replay, const rawfile_record *record, bool newer) {
    uint64_t *next;
    evreplay_rc result = newer ? EVREPLAY_SAME : check_known(replay, record);
    if (result != EVREPLAY_SAME) return result;
    next = &replay->next_seq[record->system - 1u];
    if (record->head.seq != *next || record->head.seq == UINT64_MAX) {
        return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    }
    (*next)++;
    return EVREPLAY_SAME;
}

static evreplay_rc continue_step(evreplay *replay, const rawfile_record *record) {
    evreplay_rc result = evreplay_compare(replay, record);
    if (result != EVREPLAY_SAME) return result;
    return evreplay_link(replay, record);
}

static bool continues_unrouted(const evreplay *replay, const rawfile_record *record) {
    if (!replay->unrouted_step || record->type != RAWFILE_EVENT || record->head.cause == 0) return false;
    return (uint32_t)record->system == (uint32_t)replay->step_system + 1u;
}

static evreplay_rc fold_unrouted(evreplay *replay, const rawfile_record *record) {
    evreplay_rc result = evreplay_link(replay, record);
    if (result != EVREPLAY_SAME) return result;
    return evreplay_fold_unrouted(replay, record);
}

static evreplay_rc take_record(evreplay *replay, const rawfile_record *record) {
    bool stream = is_stream(record);
    evreplay_rc result = stream ? check_stored(replay, record, false) : EVREPLAY_SAME;
    if (result != EVREPLAY_SAME) return result;
    if (replay->in_step) return continue_step(replay, record);
    if (continues_unrouted(replay, record)) return fold_unrouted(replay, record);
    replay->unrouted_step = false;
    result = evreplay_link(replay, record);
    if (result != EVREPLAY_SAME || !stream) return result;
    if (evreplay_in_range(replay)) return evreplay_fold_stored(replay, record);
    return evreplay_start(replay, record);
}

static evreplay_rc fold_only_record(evreplay *replay, const rawfile_record *record) {
    bool stream = is_stream(record);
    bool newer = stream && is_newer(replay, record);
    evreplay_rc result = stream ? check_stored(replay, record, newer) : EVREPLAY_SAME;
    if (result == EVREPLAY_SAME) result = evreplay_link(replay, record);
    if (result != EVREPLAY_SAME || !stream) return result;
    if (!newer) return evreplay_fold_stored(replay, record);
    replay->report.skipped++;
    return EVREPLAY_SAME;
}

bool evreplay_visit(void *context, const rawfile_record *record) {
    evreplay *replay = context;
    evreplay_rc result;
    if (replay == NULL || record == NULL) return false;
    replay->report.records++;
    if (!replay->in_step && record->offset == record->group) {
        if (!evreplay_group_ends(replay, record->offset)) return false;
        new_group(replay);
    }
    result = replay->config.fold_only ? fold_only_record(replay, record) : take_record(replay, record);
    if (result == EVREPLAY_SAME) return true;
    replay->report.result = result;
    return false;
}

static evreplay_rc unfinished_step(evreplay *replay) {
    replay->report.system = replay->step_system;
    return evreplay_differ(replay, replay->report.offset, 0);
}

evreplay_rc evreplay_after_walk(evreplay *replay) {
    evreplay_rc result;
    if (replay->in_step) return unfinished_step(replay);
    if (!evreplay_sums_hold(replay)) return EVREPLAY_DIFFERENT;
    new_group(replay);
    if (!replay->config.fold_only) {
        result = evreplay_unfinished_import(replay);
        if (result != EVREPLAY_SAME) return result;
    }
    return evreplay_pending_total(replay);
}
