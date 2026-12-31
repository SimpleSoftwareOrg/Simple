#include "lib/base/core/narrow.h"
#include "lib/rt/evrehearse/src/evrehearse_internal.h"

enum { ROWS_MILLE = 1000 };

static uint32_t rows_of_system(const evdry *dry) {
    const evplan *plan = evdry_plan(dry);
    uint32_t rows = 0;
    if (plan == NULL) return 0;
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) rows += plan->systems[evdry_system(dry)].scope_entries[scope];
    return rows;
}

uint32_t evrehearse_row_count(evdry *const *systems, uint16_t system_count) {
    uint32_t rows = 0;
    if (systems == NULL || system_count > EV_MAX_SYSTEMS) return 0;
    for (uint16_t system = 0; system < system_count; system++) rows += rows_of_system(systems[system]);
    return rows;
}

uint32_t evrehearse_index_of(const evrehearse *run, uint16_t system, uint16_t kind) {
    const evdry *dry = system < run->config.application->system_count ? run->config.systems[system] : NULL;
    const evplan *plan = evdry_plan(dry);
    uint32_t row = run->first_row[system % EV_MAX_SYSTEMS];
    const evplan_system *layout;
    if (plan == NULL || evplan_kind_of(plan, evdry_system(dry), kind) == NULL) return UINT32_MAX;
    layout = &plan->systems[evdry_system(dry)];
    for (uint16_t scope = 0; scope < kind / EV_SCOPE_KINDS; scope++) row += layout->scope_entries[scope];
    return row + kind % EV_SCOPE_KINDS;
}

evrehearse_row *evrehearse_at(const evrehearse *run, uint16_t system, uint16_t kind) {
    uint32_t index = evrehearse_index_of(run, system, kind);
    return index == UINT32_MAX ? NULL : &run->config.rows[index];
}

const evrehearse_row *evrehearse_row_of(const evrehearse *run, uint16_t system, uint16_t kind) {
    return run == NULL || run->config.rows == NULL ? NULL : evrehearse_at(run, system, kind);
}

typedef struct rows_search {
    const evrehearse *run;
    evrehearse_silent *silent;
    uint32_t left;
    uint16_t system;
    uint8_t reserved[2];
} rows_search;

static bool rows_found(rows_search *search, const char *kind, const char *module) {
    if (search->left > 0) {
        search->left--;
        return false;
    }
    *search->silent = (evrehearse_silent){.kind = kind, .module = module, .system = search->system};
    return true;
}

static const char *rows_module(const evdry *dry, uint32_t handler) {
    const evplan_ref *ref = evplan_ref_at(evdry_plan(dry), handler);
    const evplan_instance *instance = ref == NULL ? NULL : evplan_instance_at(evdry_plan(dry), evdry_system(dry), ref->instance);
    return instance == NULL ? "" : instance->module->name;
}

static bool rows_search_kind(rows_search *search, const evdry *dry, uint16_t kind) {
    const evplan_kind *plan = evplan_kind_of(evdry_plan(dry), evdry_system(dry), kind);
    const evrehearse_row *row = evrehearse_at(search->run, search->system, kind);
    if (plan == NULL || plan->entry == NULL || row == NULL || row->made > 0) return false;
    if (row->stored == 0 && rows_found(search, plan->entry->name, NULL)) return true;
    for (uint16_t handler = 0; handler < plan->handler_count; handler++) {
        if (rows_found(search, plan->entry->name, rows_module(dry, plan->handlers + handler))) return true;
    }
    return false;
}

static bool rows_search_system(rows_search *search) {
    const evdry *dry = search->run->config.systems[search->system];
    const evplan *plan = evdry_plan(dry);
    if (plan == NULL) return false;
    for (uint32_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        uint32_t first = scope * EV_SCOPE_KINDS;
        for (uint32_t entry = 0; entry < plan->systems[evdry_system(dry)].scope_entries[scope]; entry++) {
            uint16_t kind = 0;
            if (!core_narrow_u16(first + entry, &kind)) return false;
            if (rows_search_kind(search, dry, kind)) return true;
        }
    }
    return false;
}

bool evrehearse_never(const evrehearse *run, uint32_t index, evrehearse_silent *silent) {
    rows_search search = {.run = run, .silent = silent, .left = index};
    if (run == NULL || silent == NULL || run->config.rows == NULL) return false;
    while (search.system < run->config.application->system_count) {
        if (rows_search_system(&search)) return true;
        search.system++;
    }
    return false;
}

uint64_t evrehearse_time_ns(const evrehearse_row *row, uint32_t per_mille) {
    uint64_t total = 0;
    uint64_t seen = 0;
    for (uint32_t slot = 0; slot < EVREHEARSE_TIME_SLOTS; slot++) total += row->times[slot];
    if (total == 0 || per_mille > ROWS_MILLE) return 0;
    for (uint32_t slot = 0; slot < EVREHEARSE_TIME_SLOTS; slot++) {
        seen += row->times[slot];
        if (seen > 0 && seen * ROWS_MILLE >= total * per_mille) return (uint64_t)1 << (slot + 1);
    }
    return 0;
}
