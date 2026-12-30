#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

bool evgraft_inst_at(const ev_system *system, uint16_t ordinal, evgraft_inst_ref *ref) {
    uint16_t left = ordinal;
    for (uint16_t sub = 0; sub < system->subsystem_count; sub++) {
        uint16_t count = system->subsystems[sub].instance_count;
        if (left < count) {
            *ref = (evgraft_inst_ref){sub, left, &system->subsystems[sub].instances[left]};
            return true;
        }
        left -= count;
    }
    if (left < system->shared_count) {
        *ref = (evgraft_inst_ref){EVGRAFT_NONE, left, &system->shared[left]};
        return true;
    }
    return false;
}

bool evgraft_module_seen_before(const ev_system *system, uint16_t ordinal, const ev_module *module) {
    evgraft_inst_ref earlier;
    for (uint16_t idx = 0; idx < ordinal; idx++) {
        if (evgraft_inst_at(system, idx, &earlier) && earlier.instance->module == module) return true;
    }
    return false;
}

typedef struct cat_seen_scan {
    const ev_catalog *target;
    uint32_t stop_at;
    uint32_t cur;
    bool seen;
} cat_seen_scan;

static bool catalog_at_seen_step(cat_seen_scan *scan, const ev_catalog *cat) {
    if (scan->cur >= scan->stop_at) return false;
    scan->cur++;
    if (cat == scan->target) {
        scan->seen = true;
        return false;
    }
    return true;
}

static bool catalog_tree_seen_step(cat_seen_scan *scan, const ev_catalog *cat) {
    if (cat == NULL) return true;
    if (!catalog_at_seen_step(scan, cat)) return false;
    for (uint16_t lib = 0; lib < cat->library_count; lib++) {
        if (cat->libraries[lib] != NULL && !catalog_at_seen_step(scan, cat->libraries[lib])) return false;
    }
    return true;
}

bool evgraft_catalog_seen_before(const ev_system *sys, uint32_t stop_at, const ev_catalog *target) {
    cat_seen_scan scan = {.target = target, .stop_at = stop_at, .cur = 0, .seen = false};
    for (uint16_t sub = 0; sub < sys->subsystem_count; sub++) {
        if (!catalog_tree_seen_step(&scan, sys->subsystems[sub].catalog)) return scan.seen;
    }
    (void)catalog_tree_seen_step(&scan, sys->foreign);
    return scan.seen;
}

typedef struct seen_scan {
    const ev_system *sys;
    const ev_entry *target;
    uint32_t stop_at;
    uint32_t cur;
    uint32_t cat_cur;
    bool seen;
} seen_scan;

static bool seen_step(seen_scan *scan, const ev_entry *entry) {
    if (scan->cur >= scan->stop_at) return false;
    scan->cur++;
    if (entry == scan->target) {
        scan->seen = true;
        return false;
    }
    return true;
}

static bool seen_cat_only(seen_scan *scan, const ev_catalog *cat) {
    uint32_t pos = scan->cat_cur;
    if (cat == NULL) return true;
    scan->cat_cur++;
    if (evgraft_catalog_seen_before(scan->sys, pos, cat)) return true;
    for (uint16_t idx = 0; idx < cat->entry_count; idx++) {
        if (!seen_step(scan, cat->entries[idx])) return false;
    }
    return true;
}

static bool seen_cat(seen_scan *scan, const ev_catalog *cat) {
    if (!seen_cat_only(scan, cat) || cat == NULL) return cat == NULL;
    for (uint16_t lib = 0; lib < cat->library_count; lib++) {
        if (!seen_cat_only(scan, cat->libraries[lib])) return false;
    }
    return true;
}

static bool seen_mod_handlers(seen_scan *scan, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->handler_count; idx++) {
        const ev_handler *handler = &mod->handlers[idx];
        if (!seen_step(scan, handler->entry)) return false;
        for (uint16_t emit = 0; emit < handler->emit_count; emit++) {
            if (handler->emits[emit].entry != NULL && !seen_step(scan, handler->emits[emit].entry)) return false;
        }
    }
    return true;
}

static bool seen_mod_rest(seen_scan *scan, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->selector_count; idx++) {
        const ev_selector *sel = &mod->selectors[idx];
        for (uint16_t fold = 0; fold < sel->fold_count; fold++) {
            if (!seen_step(scan, sel->folds[fold].entry)) return false;
        }
    }
    for (uint16_t idx = 0; idx < mod->slot_count; idx++) {
        if (mod->slots[idx] != NULL && !seen_step(scan, mod->slots[idx])) return false;
    }
    return true;
}

static bool seen_refs(seen_scan *scan, const ev_kind_ref *refs, uint16_t count) {
    for (uint16_t idx = 0; idx < count; idx++) {
        if (!seen_step(scan, refs[idx].entry)) return false;
    }
    return true;
}

bool evgraft_entry_seen_before(const ev_system *sys, uint32_t stop_at, const ev_entry *entry) {
    seen_scan scan = {.sys = sys, .target = entry, .stop_at = stop_at, .cur = 0, .cat_cur = 0, .seen = false};
    evgraft_inst_ref inst;
    for (uint16_t sub = 0; sub < sys->subsystem_count; sub++) {
        if (!seen_cat(&scan, sys->subsystems[sub].catalog)) return scan.seen;
    }
    if (!seen_cat(&scan, sys->foreign)) return scan.seen;
    if (!seen_refs(&scan, sys->inputs, sys->input_count)) return scan.seen;
    if (!seen_refs(&scan, sys->outlets, sys->outlet_count)) return scan.seen;
    for (uint16_t ord = 0; evgraft_inst_at(sys, ord, &inst); ord++) {
        if (evgraft_module_seen_before(sys, ord, inst.instance->module)) continue;
        if (!seen_mod_handlers(&scan, inst.instance->module) || !seen_mod_rest(&scan, inst.instance->module)) {
            return scan.seen;
        }
    }
    return scan.seen;
}

typedef struct count_scan {
    evgraft_walk_ctx *ctx;
    evgraft_need_bytes *need;
    uint32_t cur;
    uint32_t cat_cur;
    size_t table;
    bool overflow;
} count_scan;

static bool count_entry(count_scan *scan, const ev_entry *entry) {
    bool found_name = false;
    uint32_t pos = scan->cur;
    scan->cur++;
    scan->need->entry_refs++;
    if (evgraft_entry_seen_before(scan->ctx->foreign, pos, entry)) return true;
    (void)evgraft_find_app_entry(scan->ctx, entry->name, &found_name);
    if (found_name) return true;
    scan->need->new_entries++;
    if (!evgraft_add_aligned(&scan->table, sizeof(ev_entry)) ||
        !evgraft_add_array(&scan->table, entry->field_count, sizeof(ev_field)) ||
        !evgraft_add_array(&scan->table, entry->tail_field_count, sizeof(ev_field))) {
        scan->overflow = true;
        return false;
    }
    return true;
}

static bool count_cat_only(count_scan *scan, const ev_catalog *cat) {
    uint32_t pos = scan->cat_cur;
    if (cat == NULL) return true;
    scan->cat_cur++;
    if (evgraft_catalog_seen_before(scan->ctx->foreign, pos, cat)) return true;
    for (uint16_t idx = 0; idx < cat->entry_count; idx++) {
        if (!count_entry(scan, cat->entries[idx])) return false;
    }
    return true;
}

static bool count_cat_entries(count_scan *scan, const ev_catalog *cat) {
    if (!count_cat_only(scan, cat) || cat == NULL) return cat == NULL;
    for (uint16_t lib = 0; lib < cat->library_count; lib++) {
        if (!count_cat_only(scan, cat->libraries[lib])) return false;
    }
    return true;
}

static bool count_mod_handlers(count_scan *scan, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->handler_count; idx++) {
        const ev_handler *handler = &mod->handlers[idx];
        if (!count_entry(scan, handler->entry)) return false;
        for (uint16_t emit = 0; emit < handler->emit_count; emit++) {
            if (handler->emits[emit].entry != NULL && !count_entry(scan, handler->emits[emit].entry)) return false;
        }
    }
    return true;
}

static bool count_mod_rest(count_scan *scan, const ev_module *mod) {
    for (uint16_t idx = 0; idx < mod->selector_count; idx++) {
        const ev_selector *sel = &mod->selectors[idx];
        for (uint16_t fold = 0; fold < sel->fold_count; fold++) {
            if (!count_entry(scan, sel->folds[fold].entry)) return false;
        }
    }
    for (uint16_t idx = 0; idx < mod->slot_count; idx++) {
        if (mod->slots[idx] != NULL && !count_entry(scan, mod->slots[idx])) return false;
    }
    return true;
}

static bool count_mod_entries(count_scan *scan, const ev_module *mod) {
    return count_mod_handlers(scan, mod) && count_mod_rest(scan, mod);
}

static bool count_refs(count_scan *scan, const ev_kind_ref *refs, uint16_t count) {
    for (uint16_t idx = 0; idx < count; idx++) {
        if (!count_entry(scan, refs[idx].entry)) return false;
    }
    return true;
}

static bool count_all_entries(count_scan *scan, const ev_system *sys) {
    evgraft_inst_ref inst;
    for (uint16_t sub = 0; sub < sys->subsystem_count; sub++) {
        if (!count_cat_entries(scan, sys->subsystems[sub].catalog)) return false;
    }
    if (!count_cat_entries(scan, sys->foreign)) return false;
    if (!count_refs(scan, sys->inputs, sys->input_count)) return false;
    if (!count_refs(scan, sys->outlets, sys->outlet_count)) return false;
    for (uint16_t ord = 0; evgraft_inst_at(sys, ord, &inst); ord++) {
        if (evgraft_module_seen_before(sys, ord, inst.instance->module)) continue;
        if (!count_mod_entries(scan, inst.instance->module)) return false;
    }
    return true;
}

static bool count_catalog_one(const ev_catalog *catalog, count_scan *scan) {
    uint32_t pos = scan->cat_cur;
    if (catalog == NULL) return true;
    scan->cat_cur++;
    if (evgraft_catalog_seen_before(scan->ctx->foreign, pos, catalog)) return true;
    scan->need->catalogs++;
    return evgraft_add_aligned(&scan->table, sizeof(ev_catalog)) &&
           evgraft_add_array(&scan->table, catalog->entry_count, sizeof(const ev_entry *)) &&
           evgraft_add_array(&scan->table, catalog->library_count, sizeof(const ev_catalog *));
}

static bool count_catalog(const ev_catalog *catalog, count_scan *scan) {
    if (!count_catalog_one(catalog, scan) || catalog == NULL) return catalog == NULL;
    for (uint16_t lib = 0; lib < catalog->library_count; lib++) {
        if (!count_catalog_one(catalog->libraries[lib], scan)) return false;
    }
    return true;
}

static bool count_module(const ev_module *module, size_t *table) {
    bool good = evgraft_add_aligned(table, sizeof(ev_module));
    good = good && evgraft_add_array(table, module->handler_count, sizeof(ev_handler));
    good = good && evgraft_add_array(table, module->read_count, sizeof(ev_read));
    good = good && evgraft_add_array(table, module->selector_count, sizeof(ev_selector));
    good = good && evgraft_add_array(table, module->slot_count, sizeof(const ev_entry *));
    for (uint16_t idx = 0; good && idx < module->handler_count; idx++) {
        good = evgraft_add_array(table, module->handlers[idx].emit_count, sizeof(ev_emit));
    }
    for (uint16_t idx = 0; good && idx < module->selector_count; idx++) {
        good = evgraft_add_array(table, module->selectors[idx].fold_count, sizeof(ev_fold));
    }
    return good;
}

static bool count_instances(const ev_system *sys, count_scan *scan) {
    evgraft_inst_ref ref;
    for (uint16_t ord = 0; evgraft_inst_at(sys, ord, &ref); ord++) {
        const ev_instance *inst = ref.instance;
        scan->need->instances++;
        if (!evgraft_add_array(&scan->table, inst->bind_count, sizeof(ev_bind))) return false;
        if (inst->initial != NULL && inst->state_bytes > 0 && !evgraft_add_aligned(&scan->table, inst->state_bytes)) {
            return false;
        }
        if (inst->state_bytes > 0 && !evgraft_add_aligned(&scan->need->state_bytes, inst->state_bytes)) return false;
        if (!evgraft_module_seen_before(sys, ord, inst->module) && !count_module(inst->module, &scan->table)) {
            return false;
        }
    }
    return true;
}

static bool count_base_tables(const ev_system *sys, count_scan *scan) {
    bool good = evgraft_add_array(&scan->table, sys->subsystem_count, sizeof(ev_subsystem));
    good = good && evgraft_add_array(&scan->table, sys->shared_count, sizeof(ev_instance));
    good = good && evgraft_add_array(&scan->table, sys->input_count, sizeof(ev_kind_ref));
    good = good && evgraft_add_array(&scan->table, sys->outlet_count, sizeof(ev_kind_ref));
    for (uint16_t sub = 0; good && sub < sys->subsystem_count; sub++) {
        good = evgraft_add_array(&scan->table, sys->subsystems[sub].instance_count, sizeof(ev_instance));
        good = good && count_catalog(sys->subsystems[sub].catalog, scan);
    }
    if (good && sys->foreign != NULL) good = count_catalog(sys->foreign, scan);
    return good;
}

evgraft_rc evgraft_count_system(evgraft_walk_ctx *ctx, evgraft_need_bytes *need) {
    count_scan scan = {.ctx = ctx, .need = need};
    bool good;
    *need = (evgraft_need_bytes){0};
    good = count_base_tables(ctx->foreign, &scan);
    if (good) good = count_instances(ctx->foreign, &scan);
    scan.cat_cur = 0;
    if (good) good = count_all_entries(&scan, ctx->foreign) && !scan.overflow;
    if (good) good = evgraft_add_array(&scan.table, need->entry_refs, sizeof(evgraft_map_pair));
    if (good) good = evgraft_add_array(&scan.table, need->instances, sizeof(evgraft_map_pair));
    if (good) good = evgraft_add_array(&scan.table, need->catalogs, sizeof(evgraft_map_pair));
    if (!good) return evgraft_fail_limit(ctx->report, SIZE_MAX, SIZE_MAX, EVGRAFT_NONE);
    need->table_bytes = scan.table;
    return EVGRAFT_OK;
}
