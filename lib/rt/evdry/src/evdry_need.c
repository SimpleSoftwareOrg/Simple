#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evdry/src/evdry_internal.h"

static const char *const EVDRY_NAMES[] = {
    "ok",
    "refused",
    "argument",
    "system",
    "record-type",
    "sequence",
    "unknown-kind",
    "not-input",
    "invalid",
    "no-room",
    "limit",
    "memory",
    "graft",
    "plan",
    "twin",
    "spoiled",
};

static const char EVDRY_UNKNOWN_NAME[] = "unknown-result";

_Static_assert(sizeof EVDRY_NAMES / sizeof EVDRY_NAMES[0] == EVDRY_SPOILED + 1, "one name per result");

const char *evdry_result_name(evdry_rc result) {
    if ((uint32_t)result > (uint32_t)EVDRY_SPOILED) return EVDRY_UNKNOWN_NAME;
    return EVDRY_NAMES[result];
}

bool evdry_aligned(const void *pointer) {
    uintptr_t address = 0;
    memcpy(&address, &pointer, sizeof address);
    return address % EV_ALIGN == 0;
}

size_t evdry_align8_value(size_t bytes) {
    size_t rem = bytes % EV_ALIGN;
    if (rem == 0) return bytes;
    if (bytes > SIZE_MAX - (EV_ALIGN - rem)) return 0;
    return bytes + (EV_ALIGN - rem);
}

bool evdry_align8_add(size_t base, size_t extra, size_t *out) {
    size_t padded = evdry_align8_value(extra);
    if (extra != 0 && padded == 0) return false;
    if (base > SIZE_MAX - padded) return false;
    *out = base + padded;
    return true;
}

void evdry_report_clear(evdry_report *report) {
    if (report == NULL) return;
    memset(report, 0, sizeof *report);
    report->kind = EV_NO_KIND;
}

evdry_rc evdry_fail(evdry_report *report, evdry_rc result) {
    if (report != NULL) report->result = result;
    return result;
}

bool evdry_record_fits(const ev_entry *entry, uint32_t *bytes) {
    uint32_t payload;
    uint32_t aligned;
    if (entry == NULL) return false;
    if (entry->fixed_bytes > EV_MAX_PAYLOAD_BYTES) return false;
    if (entry->tail_max_bytes > EV_MAX_PAYLOAD_BYTES - entry->fixed_bytes) return false;
    payload = entry->fixed_bytes + entry->tail_max_bytes;
    aligned = ((payload + (EV_ALIGN - 1u)) / EV_ALIGN) * EV_ALIGN;
    if (aligned > EV_MAX_STEP_BYTES - EV_RECORD_EVENT_OVERHEAD) return false;
    *bytes = EV_RECORD_EVENT_OVERHEAD + aligned;
    return true;
}

static bool add_lib_bytes(const evdry_standin_counts *counts, size_t base, size_t *total) {
    size_t size = base;
    if (!evdry_align8_add(size, (size_t)counts->lib_count * sizeof(ev_catalog), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->lib_count * sizeof(const ev_catalog *), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->lib_entries * sizeof(const ev_entry *), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->lib_count * (EV_MAX_NAME_BYTES + 1u), &size)) return false;
    *total = size;
    return true;
}

static bool add_standin_bytes(const evdry_standin_counts *counts, size_t graft_bytes, size_t *total) {
    size_t size = graft_bytes;
    if (!counts->has_peer) {
        *total = size;
        return true;
    }
    if (!evdry_align8_add(size, (size_t)counts->entry_count * sizeof(const ev_entry *), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->input_count * sizeof(ev_kind_ref), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->outlet_count * sizeof(ev_kind_ref), &size)) return false;
    if (!evdry_align8_add(size, (size_t)counts->route_count * sizeof(ev_route), &size)) return false;
    return add_lib_bytes(counts, size, total);
}

static bool checked_add_u32(uint32_t left, uint32_t right, uint32_t *out) {
    if (right > UINT32_MAX - left) return false;
    *out = left + right;
    return true;
}

static bool add_plan_counts(const ev_system *system, const evdry_standin_counts *counts, evdry_need_bytes *need) {
    const ev_system *systems[1] = {system};
    ev_application probe = {.name = "probe", .systems = systems, .system_count = 1};
    evplan_counts base;
    uint32_t kinds;
    uint32_t refs;
    if (!evplan_need(&probe, &base)) return false;
    kinds = base.kinds;
    refs = base.refs;
    if (counts->has_peer) {
        if (!checked_add_u32(kinds, ev_rt_catalog.entry_count, &kinds)) return false;
        if (!checked_add_u32(kinds, counts->entry_count, &kinds)) return false;
        if (!checked_add_u32(refs, counts->route_count, &refs)) return false;
    }
    need->kinds = kinds;
    need->refs = refs;
    need->instances = base.instances;
    return true;
}

static evdry_rc check_graft_need(const evdry_need_args *args, evgraft_need_bytes *graft, evdry_report *report) {
    evgraft_need_args gargs = {.foreign = args->system, .apps = args->apps, .app_count = args->app_count};
    evgraft_rc result = evgraft_need(&gargs, graft, report == NULL ? NULL : &report->graft);
    return result == EVGRAFT_OK ? EVDRY_OK : evdry_fail(report, EVDRY_GRAFT);
}

static evdry_rc fill_need(const evdry_need_args *args, const evgraft_need_bytes *graft, evdry_need_bytes *need,
                          evdry_report *report) {
    evdry_standin_counts counts;
    size_t graft_bytes = 0;
    size_t total_bytes = 0;
    if (!evdry_foreign_counts(args->system, args->system_index, &counts, report)) {
        return evdry_fail(report, EVDRY_LIMIT);
    }
    if (!evdry_align8_add(0, graft->table_bytes, &graft_bytes)) return evdry_fail(report, EVDRY_LIMIT);
    if (!add_standin_bytes(&counts, graft_bytes, &total_bytes)) return evdry_fail(report, EVDRY_LIMIT);
    if (!add_plan_counts(args->system, &counts, need)) return evdry_fail(report, EVDRY_LIMIT);
    need->table_bytes = total_bytes;
    need->state_bytes = graft->state_bytes;
    need->graft_table_bytes = graft_bytes;
    need->standin_inputs = counts.input_count;
    need->standin_outlets = counts.outlet_count;
    need->standin_routes = counts.route_count;
    need->has_peer = counts.has_peer;
    return EVDRY_OK;
}

evdry_rc evdry_need(const evdry_need_args *args, evdry_need_bytes *need, evdry_report *report) {
    evgraft_need_bytes graft;
    evdry_report_clear(report);
    if (args == NULL || args->system == NULL || need == NULL ||
        !evdry_place_holds(args->system, args->application, args->system_index)) {
        return evdry_fail(report, EVDRY_ARG);
    }
    *need = (evdry_need_bytes){0};
    if (args->application != NULL) return evdry_place_need(args, need) ? EVDRY_OK : evdry_fail(report, EVDRY_LIMIT);
    if (check_graft_need(args, &graft, report) != EVDRY_OK) return EVDRY_GRAFT;
    return fill_need(args, &graft, need, report);
}
