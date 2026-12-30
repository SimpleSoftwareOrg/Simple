#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

bool evlink_init(evlink *links, const evlink_args *args) {
    if (links == NULL || args == NULL || args->plan == NULL || args->file == NULL) return false;
    if (!evlink_aligned(args->windows) || args->window_bytes % EVLINK_ALIGN != 0) return false;
    if (args->window_bytes < RAWFILE_MIN_WINDOW_BYTES) return false;
    memset(links, 0, sizeof *links);
    links->args = *args;
    if (!args->replay) evlink_routes_from_build(links);
    return true;
}

static bool in_range(const evlink *links) {
    return links->import_state == EVLINK_IMPORT_BEGUN;
}

static void mark_step(evlink *links, const rawfile_record *record) {
    links->last_step_group = record->group;
    links->stepped_since_open = true;
}

static evlink_rc apply_received(evlink *links, const rawfile_record *record) {
    uint16_t target = ev_system_place(record->system);
    evlink_rc result;
    if (in_range(links)) return EVLINK_OK;
    if (record->system == 0) return EVLINK_SYSTEMS;
    if (target >= evlink_system_total(links) && !evlink_is_future(links, target)) return EVLINK_SYSTEMS;
    if (links->args.replay) result = evlink_model_received(links, record, target);
    else result = evlink_recover_received(links, record, target);
    if (result == EVLINK_OK) mark_step(links, record);
    return result;
}

static evlink_rc apply_event(evlink *links, const rawfile_record *record) {
    evlink_note_event(links, record);
    if (!in_range(links)) mark_step(links, record);
    return EVLINK_OK;
}

static evlink_rc apply_one(evlink *links, const rawfile_record *record) {
    if (evlink_inside_ended_group(links, record)) return EVLINK_ORDER;
    if (record->type == RAWFILE_OPEN) return evlink_open_apply(links, record);
    if (record->type == RAWFILE_IMPORT) return evlink_import_apply(links, record);
    if (record->type == RAWFILE_RECEIVED) return apply_received(links, record);
    return record->type == RAWFILE_EVENT ? apply_event(links, record) : EVLINK_OK;
}

evlink_rc evlink_apply(evlink *links, const rawfile_record *record) {
    evlink_rc result;
    if (links == NULL || record == NULL) return EVLINK_ARG;
    result = apply_one(links, record);
    if (result == EVLINK_OK) links->noted_end = record->offset + record->size;
    return result;
}

static evlink_rc begin_place(evlink *links) {
    uint64_t end;
    evlink_rc result;
    links->begun = true;
    end = rawfile_synced_end(links->args.file);
    evlink_routes_place(links, end);
    evlink_targets_place(links, end);
    evlink_history_done(links);
    result = evlink_history_start(links);
    evlink_note_seek(links);
    if (result == EVLINK_OK) links->starts++;
    return result;
}

evlink_rc evlink_begin(evlink *links) {
    evlink_rc result;
    if (links == NULL || links->args.replay) return EVLINK_ARG;
    evlink_dropped_reset(links);
    if (links->import_state == EVLINK_IMPORT_BEGUN) return EVLINK_IMPORT;
    if (links->unsafe > 0) return EVLINK_UNSAFE;
    result = evlink_routes_dropped(links);
    if (result != EVLINK_OK) return result;
    return begin_place(links);
}

uint64_t evlink_starts(const evlink *links) {
    return links == NULL ? 0 : links->starts;
}

uint64_t evlink_import_end(const evlink *links) {
    return links == NULL ? 0 : links->import_end;
}

uint64_t evlink_last_step_group(const evlink *links) {
    return links == NULL ? 0 : links->last_step_group;
}

static bool listed(const evlink_outlets *outlets, uint16_t kind) {
    uint16_t index;
    for (index = 0; index < outlets->count && index < EV_MAX_OUTLETS; index++) {
        if (outlets->kinds[index] == kind) return true;
    }
    return false;
}

bool evlink_prior_outlet(const evlink *links, uint16_t system, uint16_t kind) {
    const evlink_outlets *in_force;
    if (links == NULL || !links->opened || links->last_step_group == 0 || system >= EV_MAX_SYSTEMS) return false;
    if (kind == EV_KIND_STEP_REFUSED) return true;
    in_force = links->stepped_since_open ? &links->latest[system] : &links->prior[system];
    return listed(in_force, kind);
}
