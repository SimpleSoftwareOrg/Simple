#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

static const char *const RESULT_NAMES[] = {
    "ok",
    "bad-argument",
    "limit-exceeded",
    "export-mismatch",
    "catalog-layout",
    "entry-changed",
    "catalog-short",
    "catalog-mismatch",
    "state-given",
    "insufficient-memory",
    "foreign-in-use",
};

static const char UNKNOWN_RESULT[] = "unknown-result";

_Static_assert(sizeof RESULT_NAMES / sizeof RESULT_NAMES[0] == EVGRAFT_IN_USE + 1, "one name per result");

const char *evgraft_result_name(evgraft_rc result) {
    if ((uint32_t)result > (uint32_t)EVGRAFT_IN_USE) return UNKNOWN_RESULT;
    return RESULT_NAMES[result];
}

uintptr_t evgraft_ptr_addr(const void *ptr) {
    uintptr_t addr = 0;
    memcpy(&addr, &ptr, sizeof addr);
    return addr;
}

void evgraft_report_clear(evgraft_report *report) {
    if (report == NULL) return;
    memset(report, 0, sizeof *report);
    report->subsystem = EVGRAFT_NONE;
    report->instance = EVGRAFT_NONE;
    report->index = EVGRAFT_NONE;
    report->catalog = (evcat_report){EVCAT_OK, EVCAT_NO_INDEX, EVCAT_NO_INDEX, false};
}

evgraft_rc evgraft_fail(evgraft_report *report, evgraft_rc result, uint16_t subsystem, uint16_t instance) {
    if (report != NULL) {
        report->result = result;
        report->subsystem = subsystem;
        report->instance = instance;
    }
    return result;
}

evgraft_rc evgraft_fail_limit(evgraft_report *report, uint64_t found, uint64_t limit, uint16_t index) {
    if (report != NULL) {
        report->result = EVGRAFT_LIMIT;
        report->index = index;
        report->found = found;
        report->limit = limit;
    }
    return EVGRAFT_LIMIT;
}

void evgraft_copy_name(char dst[EVGRAFT_NAME_CAP], const char *src) {
    size_t len = 0;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (len < EV_MAX_NAME_BYTES && src[len] != '\0') {
        dst[len] = src[len];
        len++;
    }
    dst[len] = '\0';
}

evgraft_rc evgraft_fail_name(evgraft_report *report, evgraft_rc result, const char *name, uint16_t index) {
    if (report != NULL) {
        report->result = result;
        report->index = index;
        evgraft_copy_name(report->name, name);
    }
    return result;
}

bool evgraft_name_valid(const char *name) {
    const char *end;
    if (name == NULL) return false;
    end = memchr(name, '\0', EV_MAX_NAME_BYTES + 1);
    return end != NULL && end != name;
}

bool evgraft_same_name(const char *left, const char *right) {
    size_t left_len;
    size_t right_len;
    if (!evgraft_name_valid(left) || !evgraft_name_valid(right)) return false;
    if (left[0] != right[0]) return false;
    left_len = strlen(left);
    right_len = strlen(right);
    return left_len == right_len && memcmp(left, right, left_len) == 0;
}

bool evgraft_aligned(const void *ptr) {
    return (evgraft_ptr_addr(ptr) % EV_ALIGN) == 0;
}

bool evgraft_add_size(size_t *total, size_t add) {
    if (add > SIZE_MAX - *total) return false;
    *total += add;
    return true;
}

bool evgraft_mul_size(size_t *out, size_t count, size_t item) {
    if (item != 0 && count > SIZE_MAX / item) return false;
    *out = count * item;
    return true;
}

size_t evgraft_align8(size_t bytes) {
    size_t rem = bytes % EV_ALIGN;
    if (rem == 0) return bytes;
    if (EV_ALIGN - rem > SIZE_MAX - bytes) return SIZE_MAX;
    return bytes + (EV_ALIGN - rem);
}

bool evgraft_add_aligned(size_t *total, size_t bytes) {
    size_t aligned = evgraft_align8(bytes);
    if (bytes > 0 && aligned == SIZE_MAX) return false;
    return evgraft_add_size(total, aligned);
}

bool evgraft_add_array(size_t *total, size_t count, size_t item) {
    size_t raw = 0;
    if (!evgraft_mul_size(&raw, count, item)) return false;
    return evgraft_add_aligned(total, raw);
}

evgraft_rc evgraft_check_export(const evgraft_export *exported, evgraft_report *report) {
    evgraft_report_clear(report);
    if (exported == NULL || exported->system == NULL) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    if (!evgraft_export_ok(exported)) return evgraft_fail(report, EVGRAFT_EXPORT_MISMATCH, EVGRAFT_NONE, EVGRAFT_NONE);
    return EVGRAFT_OK;
}

static bool listed(const void *ptr, uint16_t count) {
    return ptr != NULL || count == 0;
}

evgraft_rc evgraft_check_entry_bounds(const ev_entry *entry, uint16_t subsystem, uint16_t index,
                                      evgraft_report *report) {
    if (entry == NULL || entry->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, EVGRAFT_NONE);
    if (entry->field_count > EV_MAX_FIELDS) return evgraft_fail_limit(report, entry->field_count, EV_MAX_FIELDS, index);
    if (entry->tail_field_count > EV_MAX_FIELDS) {
        return evgraft_fail_limit(report, entry->tail_field_count, EV_MAX_FIELDS, index);
    }
    if (!listed(entry->fields, entry->field_count) || !listed(entry->tail_fields, entry->tail_field_count)) {
        return evgraft_fail(report, EVGRAFT_ARG, subsystem, EVGRAFT_NONE);
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_catalog_entries(const ev_catalog *catalog, uint16_t subsystem, evgraft_report *report) {
    for (uint16_t idx = 0; idx < catalog->entry_count; idx++) {
        evgraft_rc res = evgraft_check_entry_bounds(catalog->entries[idx], subsystem, idx, report);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_library(const ev_catalog *lib, uint16_t subsystem, uint16_t lib_idx, evgraft_report *report) {
    if (lib == NULL || lib->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, lib_idx);
    if (lib->library_count > EV_MAX_LIBRARIES) {
        return evgraft_fail_limit(report, lib->library_count, EV_MAX_LIBRARIES, lib_idx);
    }
    if (lib->library_count != 0) return evgraft_fail(report, EVGRAFT_CATALOG_LAYOUT, subsystem, lib_idx);
    if (lib->entry_count > EV_MAX_ENTRIES) {
        return evgraft_fail_limit(report, lib->entry_count, EV_MAX_ENTRIES, lib_idx);
    }
    if (!listed(lib->entries, lib->entry_count)) return evgraft_fail(report, EVGRAFT_ARG, subsystem, lib_idx);
    return check_catalog_entries(lib, subsystem, report);
}

evgraft_rc evgraft_check_catalog_bounds(const ev_catalog *catalog, uint16_t subsystem, evgraft_report *report) {
    evgraft_rc res;
    if (catalog == NULL || catalog->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, EVGRAFT_NONE);
    if (catalog->entry_count > EV_MAX_ENTRIES) {
        return evgraft_fail_limit(report, catalog->entry_count, EV_MAX_ENTRIES, EVGRAFT_NONE);
    }
    if (catalog->library_count > EV_MAX_LIBRARIES) {
        return evgraft_fail_limit(report, catalog->library_count, EV_MAX_LIBRARIES, EVGRAFT_NONE);
    }
    if (!listed(catalog->entries, catalog->entry_count) || !listed(catalog->libraries, catalog->library_count)) {
        return evgraft_fail(report, EVGRAFT_ARG, subsystem, EVGRAFT_NONE);
    }
    res = check_catalog_entries(catalog, subsystem, report);
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < catalog->library_count; idx++) {
        res = check_library(catalog->libraries[idx], subsystem, idx, report);
    }
    return res;
}

static evgraft_rc check_emits(const ev_handler *handler, uint16_t subsystem, uint16_t instance,
                              evgraft_report *report) {
    for (uint16_t emit = 0; emit < handler->emit_count; emit++) {
        const ev_entry *entry = handler->emits[emit].entry;
        if (entry == NULL && handler->emits[emit].kind / EV_SCOPE_KINDS != EV_SCOPE_SLOT) {
            return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
        }
        if (entry != NULL) {
            evgraft_rc res = evgraft_check_entry_bounds(entry, subsystem, emit, report);
            if (res != EVGRAFT_OK) return res;
        }
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_handlers(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                 evgraft_report *report) {
    for (uint16_t idx = 0; idx < module->handler_count; idx++) {
        const ev_handler *handler = &module->handlers[idx];
        evgraft_rc res;
        if (handler->emit_count > EV_MAX_EMITS) {
            return evgraft_fail_limit(report, handler->emit_count, EV_MAX_EMITS, idx);
        }
        if (!listed(handler->emits, handler->emit_count) || handler->entry == NULL || handler->handle == NULL) {
            return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
        }
        res = evgraft_check_entry_bounds(handler->entry, subsystem, idx, report);
        if (res == EVGRAFT_OK) res = check_emits(handler, subsystem, instance, report);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_selectors(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                  evgraft_report *report) {
    for (uint16_t idx = 0; idx < module->selector_count; idx++) {
        const ev_selector *selector = &module->selectors[idx];
        if (selector->fold_count > EV_MAX_FOLDS) {
            return evgraft_fail_limit(report, selector->fold_count, EV_MAX_FOLDS, idx);
        }
        if (selector->name == NULL || !listed(selector->folds, selector->fold_count)) {
            return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
        }
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            const ev_fold *row = &selector->folds[fold];
            evgraft_rc res;
            if (row->entry == NULL || row->fold == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
            res = evgraft_check_entry_bounds(row->entry, subsystem, fold, report);
            if (res != EVGRAFT_OK) return res;
        }
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_slots_reads(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                    evgraft_report *report) {
    for (uint16_t idx = 0; idx < module->read_count; idx++) {
        if (module->reads[idx].selector == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
    }
    for (uint16_t idx = 0; idx < module->slot_count; idx++) {
        evgraft_rc res;
        if (module->slots[idx] == NULL) continue;
        res = evgraft_check_entry_bounds(module->slots[idx], subsystem, idx, report);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_module_sizes(const ev_module *module, uint16_t instance, evgraft_report *report) {
    if (module->state_bytes > EV_MAX_STATE_BYTES) {
        return evgraft_fail_limit(report, module->state_bytes, EV_MAX_STATE_BYTES, instance);
    }
    if (module->scratch_bytes > EV_MAX_SCRATCH_BYTES) {
        return evgraft_fail_limit(report, module->scratch_bytes, EV_MAX_SCRATCH_BYTES, instance);
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_module_caps(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                    evgraft_report *report) {
    if (module == NULL || module->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
    if (module->handler_count > EV_MAX_HANDLERS) {
        return evgraft_fail_limit(report, module->handler_count, EV_MAX_HANDLERS, instance);
    }
    if (module->read_count > EV_MAX_READS) {
        return evgraft_fail_limit(report, module->read_count, EV_MAX_READS, instance);
    }
    if (module->selector_count > EV_MAX_SELECTORS) {
        return evgraft_fail_limit(report, module->selector_count, EV_MAX_SELECTORS, instance);
    }
    if (module->slot_count > EV_MAX_SLOTS) {
        return evgraft_fail_limit(report, module->slot_count, EV_MAX_SLOTS, instance);
    }
    return check_module_sizes(module, instance, report);
}

evgraft_rc evgraft_check_module_bounds(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                       evgraft_report *report) {
    evgraft_rc res = check_module_caps(module, subsystem, instance, report);
    if (res != EVGRAFT_OK) return res;
    if (!listed(module->handlers, module->handler_count) || !listed(module->reads, module->read_count) ||
        !listed(module->selectors, module->selector_count) || !listed(module->slots, module->slot_count)) {
        return evgraft_fail(report, EVGRAFT_ARG, subsystem, instance);
    }
    res = check_handlers(module, subsystem, instance, report);
    if (res == EVGRAFT_OK) res = check_selectors(module, subsystem, instance, report);
    if (res == EVGRAFT_OK) res = check_slots_reads(module, subsystem, instance, report);
    return res;
}

static evgraft_rc check_instance(const ev_instance *inst, bool require_null_state, uint16_t sub,
                                 evgraft_report *report) {
    if (inst->bind_count > EV_MAX_BINDS) return evgraft_fail_limit(report, inst->bind_count, EV_MAX_BINDS, EVGRAFT_NONE);
    if (inst->state_bytes > EV_MAX_STATE_BYTES) {
        return evgraft_fail_limit(report, inst->state_bytes, EV_MAX_STATE_BYTES, EVGRAFT_NONE);
    }
    if (!listed(inst->binds, inst->bind_count)) return evgraft_fail(report, EVGRAFT_ARG, sub, EVGRAFT_NONE);
    if (require_null_state && inst->state != NULL) return evgraft_fail(report, EVGRAFT_STATE_GIVEN, sub, EVGRAFT_NONE);
    return evgraft_check_module_bounds(inst->module, sub, EVGRAFT_NONE, report);
}

static evgraft_rc check_refs(const ev_kind_ref *refs, uint16_t count, uint16_t cap, evgraft_report *report) {
    if (count > cap) return evgraft_fail_limit(report, count, cap, EVGRAFT_NONE);
    if (!listed(refs, count)) return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    for (uint16_t idx = 0; idx < count; idx++) {
        evgraft_rc res = evgraft_check_entry_bounds(refs[idx].entry, EVGRAFT_NONE, idx, report);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_system_caps(const ev_system *system, evgraft_report *report) {
    if (system == NULL || system->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    if (system->subsystem_count > EV_MAX_SUBSYSTEMS) {
        return evgraft_fail_limit(report, system->subsystem_count, EV_MAX_SUBSYSTEMS, EVGRAFT_NONE);
    }
    if (system->shared_count > EV_MAX_SHARED) {
        return evgraft_fail_limit(report, system->shared_count, EV_MAX_SHARED, EVGRAFT_NONE);
    }
    if (!listed(system->subsystems, system->subsystem_count) || !listed(system->shared, system->shared_count)) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_subsystem(const ev_subsystem *sub, uint16_t sub_idx, bool require_null_state,
                                  evgraft_report *report) {
    evgraft_rc res;
    if (sub->name == NULL) return evgraft_fail(report, EVGRAFT_ARG, sub_idx, EVGRAFT_NONE);
    if (sub->instance_count > EV_MAX_INSTANCES) {
        return evgraft_fail_limit(report, sub->instance_count, EV_MAX_INSTANCES, sub_idx);
    }
    if (!listed(sub->instances, sub->instance_count)) return evgraft_fail(report, EVGRAFT_ARG, sub_idx, EVGRAFT_NONE);
    res = evgraft_check_catalog_bounds(sub->catalog, sub_idx, report);
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < sub->instance_count; idx++) {
        res = check_instance(&sub->instances[idx], require_null_state, sub_idx, report);
        if (res != EVGRAFT_OK && report != NULL) report->instance = idx;
    }
    return res;
}

static evgraft_rc check_system_instances(const ev_system *system, bool require_null_state, evgraft_report *report) {
    evgraft_rc res = EVGRAFT_OK;
    for (uint16_t sub = 0; res == EVGRAFT_OK && sub < system->subsystem_count; sub++) {
        res = check_subsystem(&system->subsystems[sub], sub, require_null_state, report);
    }
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < system->shared_count; idx++) {
        res = check_instance(&system->shared[idx], require_null_state, EVGRAFT_NONE, report);
        if (res != EVGRAFT_OK && report != NULL) report->instance = idx;
    }
    return res;
}

evgraft_rc evgraft_check_system(const ev_system *system, bool require_null_state, evgraft_report *report) {
    evgraft_rc res = check_system_caps(system, report);
    if (res == EVGRAFT_OK) res = check_refs(system->inputs, system->input_count, EV_MAX_INPUTS, report);
    if (res == EVGRAFT_OK) res = check_refs(system->outlets, system->outlet_count, EV_MAX_OUTLETS, report);
    if (res == EVGRAFT_OK && system->foreign != NULL) {
        res = evgraft_check_catalog_bounds(system->foreign, EVGRAFT_NONE, report);
    }
    if (res == EVGRAFT_OK) res = check_system_instances(system, require_null_state, report);
    return res;
}

evgraft_rc evgraft_check_apps(const ev_system *const *apps, uint16_t app_count, evgraft_report *report) {
    if (app_count > EV_MAX_SYSTEMS) return evgraft_fail_limit(report, app_count, EV_MAX_SYSTEMS, EVGRAFT_NONE);
    if (!listed(apps, app_count)) return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    for (uint16_t idx = 0; idx < app_count; idx++) {
        evgraft_rc res = evgraft_check_system(apps[idx], false, report);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}
