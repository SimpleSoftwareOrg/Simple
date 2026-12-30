#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evdry/src/evdry_internal.h"

static const char PEER_WORD[] = "peer";

static uint16_t make_kind(uint16_t scope, uint16_t index) {
    uint16_t kind = index;
    for (uint16_t step = 0; step < scope; step++) kind += EV_SCOPE_KINDS;
    return kind;
}

static size_t prefix_length(const char *name) {
    size_t len = 0;
    if (name == NULL) return 0;
    while (len <= EV_MAX_NAME_BYTES && name[len] != '\0' && name[len] != '.') len++;
    return len;
}

static bool same_prefix(const char *left, size_t left_len, const char *right, size_t right_len) {
    if (left_len == 0 || left_len != right_len || left_len > EV_MAX_NAME_BYTES) return false;
    return memcmp(left, right, left_len) == 0;
}

static bool is_peer_prefix(const char *name, size_t len) {
    return same_prefix(name, len, PEER_WORD, sizeof PEER_WORD - 1u);
}

static uint16_t resolve_kind(const ev_application *probe, const evwire_place *place, uint16_t kind) {
    if (kind / EV_SCOPE_KINDS != EV_SCOPE_SLOT) return kind;
    return evwire_slot_kind(probe, place, kind % EV_SCOPE_KINDS);
}

static uint32_t module_handler_flags(const ev_application *probe, const evwire_place *place, const ev_module *module,
                                     uint16_t target) {
    uint32_t flags = 0;
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        const ev_handler *row = &module->handlers[handler];
        if (resolve_kind(probe, place, row->kind) == target) flags |= EVDRY_USE_CONSUME;
        for (uint16_t emit = 0; emit < row->emit_count; emit++) {
            if (resolve_kind(probe, place, row->emits[emit].kind) == target) flags |= EVDRY_USE_EMIT;
        }
    }
    return flags;
}

static uint32_t module_fold_flags(const ev_application *probe, const evwire_place *place, const ev_module *module,
                                  uint16_t target) {
    uint32_t flags = 0;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const ev_selector *part = &module->selectors[selector];
        for (uint16_t fold = 0; fold < part->fold_count; fold++) {
            if (resolve_kind(probe, place, part->folds[fold].kind) == target) flags |= EVDRY_USE_CONSUME;
        }
    }
    return flags;
}

static uint32_t system_input_flags(const ev_system *system, uint16_t target) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].kind == target) return EVDRY_USE_EMIT;
    }
    return 0;
}

static uint32_t instance_flags(const ev_application *probe, const evwire_place *place, uint16_t target) {
    const ev_instance *instance = evwire_instance(probe, place);
    if (instance == NULL || instance->module == NULL) return 0;
    return module_handler_flags(probe, place, instance->module, target) |
           module_fold_flags(probe, place, instance->module, target);
}

static uint32_t foreign_flags(const ev_system *system, uint16_t index) {
    const ev_system *systems[1] = {system};
    ev_application probe = {.name = "probe", .systems = systems, .system_count = 1};
    uint16_t target = make_kind(EV_SCOPE_FOREIGN, index);
    uint32_t flags = system_input_flags(system, target);
    for (uint16_t sub = 0; sub < system->subsystem_count; sub++) {
        const ev_subsystem *part = &system->subsystems[sub];
        for (uint16_t inst = 0; inst < part->instance_count; inst++) {
            evwire_place place = {.system = 0, .subsystem = sub, .instance = inst};
            flags |= instance_flags(&probe, &place, target);
        }
    }
    for (uint16_t inst = 0; inst < system->shared_count; inst++) {
        evwire_place place = {.system = 0, .subsystem = EVWIRE_NONE, .instance = inst};
        flags |= instance_flags(&probe, &place, target);
    }
    return flags;
}

static bool tally_foreign_entry(const ev_system *system, uint16_t index, evdry_standin_counts *counts) {
    uint32_t flags = foreign_flags(system, index);
    if ((flags & EVDRY_USE_CONSUME) != 0) {
        if (counts->input_count >= EV_MAX_INPUTS) return false;
        counts->input_count++;
    }
    if ((flags & EVDRY_USE_EMIT) != 0) {
        if (counts->outlet_count >= EV_MAX_OUTLETS) return false;
        counts->outlet_count++;
    }
    return true;
}

static bool seen_prefix_before(const ev_catalog *foreign, uint16_t index, const char *name, size_t len) {
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        const char *prev = foreign->entries[earlier]->name;
        if (same_prefix(prev, prefix_length(prev), name, len)) return true;
    }
    return false;
}

static bool count_foreign_libs(const ev_catalog *foreign, evdry_standin_counts *counts) {
    for (uint16_t index = 0; index < foreign->entry_count; index++) {
        const char *name = foreign->entries[index]->name;
        size_t len = prefix_length(name);
        if (len == 0 || len > EV_MAX_NAME_BYTES) return false;
        if (is_peer_prefix(name, len)) continue;
        counts->lib_entries++;
        if (seen_prefix_before(foreign, index, name, len)) continue;
        if (counts->lib_count >= EV_MAX_LIBRARIES) return false;
        counts->lib_count++;
    }
    return true;
}

static bool count_all_foreign(const ev_system *system, evdry_standin_counts *counts) {
    counts->has_peer = true;
    counts->entry_count = system->foreign->entry_count;
    for (uint16_t index = 0; index < counts->entry_count; index++) {
        if (!tally_foreign_entry(system, index, counts)) return false;
    }
    if (!count_foreign_libs(system->foreign, counts)) return false;
    if (counts->outlet_count > EV_MAX_ROUTES - counts->input_count) return false;
    counts->route_count = counts->input_count;
    counts->route_count += counts->outlet_count;
    return true;
}

bool evdry_foreign_counts(const ev_system *system, uint16_t system_index, evdry_standin_counts *counts,
                          evdry_report *report) {
    *counts = (evdry_standin_counts){0};
    if (system->foreign == NULL) {
        counts->has_peer = system_index == 1;
        counts->entry_count = 0;
        return true;
    }
    if (!count_all_foreign(system, counts)) {
        (void)evdry_fail(report, EVDRY_LIMIT);
        return false;
    }
    return true;
}

static void *standin_take(evdry_standin_mem *mem, size_t bytes) {
    size_t span = evdry_align8_value(bytes);
    void *result;
    if (span == 0 || span > mem->remaining) return NULL;
    result = mem->cursor;
    mem->cursor += span;
    mem->remaining -= span;
    memset(result, 0, span);
    return result;
}

typedef struct peer_build {
    evdry *dry;
    const ev_entry **entries;
    ev_kind_ref *inputs;
    ev_kind_ref *outlets;
    ev_route *routes;
    ev_catalog *libs;
    const ev_catalog **lib_ptrs;
    const ev_entry **lib_entries;
    char *lib_names;
    uint16_t in_used;
    uint16_t out_used;
    uint16_t route_used;
    uint16_t lib_used;
    uint16_t lib_entry_used;
    uint32_t largest_input;
    uint32_t largest_outlet;
} peer_build;

static bool append_peer_in(peer_build *build, uint16_t index, uint16_t peer_index, const ev_entry *entry) {
    uint16_t foreign_kind = make_kind(EV_SCOPE_FOREIGN, index);
    uint16_t peer_kind = make_kind(EV_SCOPE_FIRST_SUBSYSTEM, index);
    uint32_t rec_bytes = 0;
    if (!evdry_record_fits(entry, &rec_bytes)) return false;
    if (rec_bytes > build->largest_input) build->largest_input = rec_bytes;
    build->inputs[build->in_used] = (ev_kind_ref){.kind = peer_kind, .entry = entry};
    build->in_used++;
    build->routes[build->route_used] = (ev_route){.from = peer_index, .from_kind = peer_kind,
                                                  .into = build->dry->system_index, .into_kind = foreign_kind,
                                                  .entry = entry, .backfill = false};
    build->route_used++;
    return true;
}

static bool append_peer_out(peer_build *build, uint16_t index, uint16_t peer_index, const ev_entry *entry) {
    uint16_t foreign_kind = make_kind(EV_SCOPE_FOREIGN, index);
    uint16_t peer_kind = make_kind(EV_SCOPE_FIRST_SUBSYSTEM, index);
    uint32_t rec_bytes = 0;
    uint32_t extra = EV_RECORD_RECEIVED_OVERHEAD - EV_RECORD_EVENT_OVERHEAD;
    uint32_t routed_bytes;
    if (!evdry_record_fits(entry, &rec_bytes)) return false;
    if (rec_bytes > UINT32_MAX - extra) return false;
    routed_bytes = rec_bytes + extra;
    if (routed_bytes > build->largest_outlet) build->largest_outlet = routed_bytes;
    build->outlets[build->out_used] = (ev_kind_ref){.kind = peer_kind, .entry = entry};
    build->out_used++;
    build->routes[build->route_used] = (ev_route){.from = build->dry->system_index, .from_kind = foreign_kind,
                                                  .into = peer_index, .into_kind = peer_kind, .entry = entry,
                                                  .backfill = false};
    build->route_used++;
    return true;
}

static bool append_peer_entry(peer_build *build, uint16_t index, uint16_t peer_index) {
    const ev_entry *entry = build->dry->grafted.foreign->entries[index];
    uint32_t flags = foreign_flags(&build->dry->grafted, index);
    build->entries[index] = entry;
    if ((flags & EVDRY_USE_CONSUME) != 0 && !append_peer_in(build, index, peer_index, entry)) return false;
    if ((flags & EVDRY_USE_EMIT) != 0 && !append_peer_out(build, index, peer_index, entry)) return false;
    return true;
}

static bool fill_one_library(peer_build *build, const ev_catalog *foreign, const char *name, size_t len) {
    char *lib_name = build->lib_names + (size_t)build->lib_used * (EV_MAX_NAME_BYTES + 1u);
    uint16_t start = build->lib_entry_used;
    uint16_t count = 0;
    memcpy(lib_name, name, len);
    lib_name[len] = '\0';
    for (uint16_t index = 0; index < foreign->entry_count; index++) {
        const char *candidate = foreign->entries[index]->name;
        if (!same_prefix(candidate, prefix_length(candidate), name, len)) continue;
        build->lib_entries[build->lib_entry_used] = foreign->entries[index];
        build->lib_entry_used++;
        count++;
    }
    build->libs[build->lib_used] = (ev_catalog){.name = lib_name, .scope = EV_SCOPE_LIBRARY,
                                                .entries = build->lib_entries + start, .entry_count = count};
    build->lib_ptrs[build->lib_used] = &build->libs[build->lib_used];
    build->lib_used++;
    return true;
}

static bool build_libraries(peer_build *build, const ev_catalog *foreign) {
    for (uint16_t index = 0; index < foreign->entry_count; index++) {
        const char *name = foreign->entries[index]->name;
        size_t len = prefix_length(name);
        if (is_peer_prefix(name, len) || seen_prefix_before(foreign, index, name, len)) continue;
        if (!fill_one_library(build, foreign, name, len)) return false;
    }
    return true;
}

static bool alloc_lib_arrays(peer_build *build, evdry_standin_mem *mem, const evdry_standin_counts *counts) {
    if (counts->lib_count == 0) return true;
    build->libs = standin_take(mem, (size_t)counts->lib_count * sizeof(ev_catalog));
    if (build->libs == NULL) return false;
    build->lib_ptrs = standin_take(mem, (size_t)counts->lib_count * sizeof(const ev_catalog *));
    if (build->lib_ptrs == NULL) return false;
    build->lib_entries = standin_take(mem, (size_t)counts->lib_entries * sizeof(const ev_entry *));
    if (build->lib_entries == NULL) return false;
    build->lib_names = standin_take(mem, (size_t)counts->lib_count * (EV_MAX_NAME_BYTES + 1u));
    return build->lib_names != NULL;
}

static bool alloc_peer_arrays(peer_build *build, evdry_standin_mem *mem, const evdry_standin_counts *counts) {
    if (counts->entry_count == 0) return true;
    build->entries = standin_take(mem, (size_t)counts->entry_count * sizeof(const ev_entry *));
    if (build->entries == NULL) return false;
    if (counts->input_count > 0) {
        build->inputs = standin_take(mem, (size_t)counts->input_count * sizeof(ev_kind_ref));
        if (build->inputs == NULL) return false;
    }
    if (counts->outlet_count > 0) {
        build->outlets = standin_take(mem, (size_t)counts->outlet_count * sizeof(ev_kind_ref));
        if (build->outlets == NULL) return false;
    }
    if (counts->route_count > 0) {
        build->routes = standin_take(mem, (size_t)counts->route_count * sizeof(ev_route));
        if (build->routes == NULL) return false;
    }
    return alloc_lib_arrays(build, mem, counts);
}

static bool raise_step_budget(uint32_t bound, uint32_t *step_bytes) {
    uint32_t needed;
    if (bound > UINT32_MAX - EV_STEP_REFUSAL_BYTES) return false;
    needed = bound + EV_STEP_REFUSAL_BYTES;
    if (needed > *step_bytes) *step_bytes = needed;
    return true;
}

static bool compute_peer_budget(const peer_build *build, uint32_t *step_out, uint32_t *inbox_out) {
    uint32_t step_bytes = EVDRY_MIN_PEER_STEP;
    uint32_t largest = build->largest_input;
    if (build->largest_outlet > largest) largest = build->largest_outlet;
    if (largest > 0 && !raise_step_budget(largest, &step_bytes)) return false;
    if (step_bytes > EV_MAX_STEP_BYTES) return false;
    if (build->largest_input > EV_MAX_INBOX_BYTES) return false;
    *step_out = step_bytes;
    *inbox_out = build->in_used > 0 ? build->largest_input : 0;
    return true;
}

static void init_peer_catalog(peer_build *build, const evdry_standin_counts *counts) {
    evdry *dry = build->dry;
    if (counts->entry_count == 0) return;
    dry->peer_catalog = (ev_catalog){.name = "standin.peer", .scope = EV_SCOPE_FIRST_SUBSYSTEM,
                                     .entries = build->entries, .entry_count = counts->entry_count,
                                     .libraries = build->lib_ptrs, .library_count = build->lib_used};
    dry->peer_sub = (ev_subsystem){.name = "peer", .catalog = &dry->peer_catalog};
}

static evdry_rc finish_peer(peer_build *build, uint16_t peer_index, const evdry_standin_counts *counts,
                            evdry_report *report) {
    evdry *dry = build->dry;
    uint32_t step_bytes = 0;
    uint32_t inbox_bytes = 0;
    bool has_catalog = counts->entry_count > 0;
    if (!compute_peer_budget(build, &step_bytes, &inbox_bytes)) return evdry_fail(report, EVDRY_LIMIT);
    init_peer_catalog(build, counts);
    dry->peer = (ev_system){.name = "standin", .subsystems = has_catalog ? &dry->peer_sub : NULL,
                            .subsystem_count = has_catalog ? 1 : 0, .inputs = build->inputs,
                            .input_count = build->in_used, .outlets = build->outlets,
                            .outlet_count = build->out_used, .step_bytes = step_bytes, .inbox_bytes = inbox_bytes,
                            .inbox_inputs = build->in_used > 0 ? 1 : 0};
    dry->app_systems[dry->system_index] = &dry->grafted;
    dry->app_systems[peer_index] = &dry->peer;
    dry->application = (ev_application){.name = "evdry", .systems = dry->app_systems, .system_count = sizeof dry->app_systems / sizeof dry->app_systems[0],
                                        .routes = build->routes, .route_count = build->route_used};
    return EVDRY_OK;
}

evdry_rc evdry_build_standin(evdry *dry, const evdry_standin_args *args, evdry_report *report) {
    evdry_standin_mem mem = {.cursor = args->memory, .remaining = args->bytes};
    peer_build build = {.dry = dry};
    uint16_t peer_index = dry->system_index == 0 ? 1 : 0;
    if (!args->counts->has_peer) {
        dry->app_systems[0] = &dry->grafted;
        dry->application = (ev_application){.name = "evdry", .systems = dry->app_systems, .system_count = 1};
        return EVDRY_OK;
    }
    if (!alloc_peer_arrays(&build, &mem, args->counts)) return evdry_fail(report, EVDRY_MEMORY);
    if (dry->grafted.foreign != NULL) {
        for (uint16_t index = 0; index < args->counts->entry_count; index++) {
            if (!append_peer_entry(&build, index, peer_index)) return evdry_fail(report, EVDRY_LIMIT);
        }
        if (!build_libraries(&build, dry->grafted.foreign)) return evdry_fail(report, EVDRY_LIMIT);
    }
    return finish_peer(&build, peer_index, args->counts, report);
}
