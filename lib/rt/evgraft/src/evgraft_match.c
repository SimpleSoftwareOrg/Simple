#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

static const ev_entry *find_in_catalog_only(const ev_catalog *catalog, const char *name) {
    if (catalog == NULL) return NULL;
    for (uint16_t idx = 0; idx < catalog->entry_count; idx++) {
        const ev_entry *entry = catalog->entries[idx];
        if (evgraft_same_name(entry->name, name)) return entry;
    }
    return NULL;
}

static const ev_entry *find_in_catalog(const ev_catalog *catalog, const char *name) {
    const ev_entry *hit = find_in_catalog_only(catalog, name);
    if (hit != NULL || catalog == NULL) return hit;
    for (uint16_t lib = 0; lib < catalog->library_count; lib++) {
        hit = find_in_catalog_only(catalog->libraries[lib], name);
        if (hit != NULL) return hit;
    }
    return NULL;
}

static const ev_entry *find_entry_in_app(const ev_system *app, const char *name) {
    for (uint16_t sub = 0; sub < app->subsystem_count; sub++) {
        const ev_entry *hit = find_in_catalog(app->subsystems[sub].catalog, name);
        if (hit != NULL) return hit;
    }
    return find_in_catalog(app->foreign, name);
}

const ev_entry *evgraft_find_app_entry(const evgraft_walk_ctx *ctx, const char *name, bool *found_name) {
    const ev_entry *hit = find_in_catalog(&ev_rt_catalog, name);
    for (uint16_t sys = 0; hit == NULL && sys < ctx->app_count; sys++) {
        hit = find_entry_in_app(ctx->apps[sys], name);
    }
    if (found_name != NULL) *found_name = (hit != NULL);
    return hit;
}

static const ev_catalog *find_catalog_in_tree(const ev_catalog *catalog, const char *name) {
    if (catalog == NULL) return NULL;
    if (evgraft_same_name(catalog->name, name)) return catalog;
    for (uint16_t lib = 0; lib < catalog->library_count; lib++) {
        const ev_catalog *hit = catalog->libraries[lib];
        if (hit != NULL && evgraft_same_name(hit->name, name)) return hit;
    }
    return NULL;
}

const ev_catalog *evgraft_find_app_catalog(const evgraft_walk_ctx *ctx, const char *name) {
    for (uint16_t sys = 0; sys < ctx->app_count; sys++) {
        const ev_system *app = ctx->apps[sys];
        for (uint16_t sub = 0; sub < app->subsystem_count; sub++) {
            const ev_catalog *hit = find_catalog_in_tree(app->subsystems[sub].catalog, name);
            if (hit != NULL) return hit;
        }
        const ev_catalog *hit = find_catalog_in_tree(app->foreign, name);
        if (hit != NULL) return hit;
    }
    return NULL;
}

static evgraft_rc compare_entry_hash(evgraft_walk_ctx *ctx, const ev_entry *foreign, const ev_entry *app_entry) {
    uint8_t foreign_hash[EVCAT_HASH_BYTES];
    uint8_t app_hash[EVCAT_HASH_BYTES];
    if (!evcat_entry_hash(foreign, foreign_hash)) {
        return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_LAYOUT, foreign->name, EVGRAFT_NONE);
    }
    if (!evcat_entry_hash(app_entry, app_hash)) {
        return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_LAYOUT, app_entry->name, EVGRAFT_NONE);
    }
    if (memcmp(foreign_hash, app_hash, EVCAT_HASH_BYTES) != 0) {
        return evgraft_fail_name(ctx->report, EVGRAFT_ENTRY_CHANGED, foreign->name, EVGRAFT_NONE);
    }
    return EVGRAFT_OK;
}

evgraft_rc evgraft_match_entry(evgraft_walk_ctx *ctx, const ev_entry *entry) {
    evcat_report cat_report;
    bool found_name = false;
    const ev_entry *app_entry;
    if (evcat_entry_check(entry, &cat_report) != EVCAT_OK) {
        if (ctx->report != NULL) ctx->report->catalog = cat_report;
        return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_LAYOUT, entry->name, cat_report.entry);
    }
    app_entry = evgraft_find_app_entry(ctx, entry->name, &found_name);
    if (!found_name) return EVGRAFT_OK;
    return compare_entry_hash(ctx, entry, app_entry);
}

static evgraft_rc match_catalog_prefix(evgraft_walk_ctx *ctx, const ev_catalog *foreign, const ev_catalog *app) {
    if (foreign->entry_count < app->entry_count) {
        return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_SHORT, foreign->name, app->entry_count);
    }
    for (uint16_t idx = 0; idx < app->entry_count; idx++) {
        if (!evgraft_same_name(foreign->entries[idx]->name, app->entries[idx]->name)) {
            return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_MISMATCH, foreign->entries[idx]->name, idx);
        }
    }
    if (foreign->entry_count > app->entry_count && ctx->report != NULL) {
        uint16_t grown = ctx->report->grown_count;
        grown++;
        ctx->report->grown = true;
        ctx->report->grown_count = grown;
    }
    return EVGRAFT_OK;
}

static evgraft_rc check_catalog_layout(evgraft_walk_ctx *ctx, const ev_catalog *catalog, uint16_t subsystem) {
    evcat_report cat_report;
    if (evcat_check(catalog, &cat_report) == EVCAT_OK) return EVGRAFT_OK;
    if (ctx->report != NULL) {
        ctx->report->catalog = cat_report;
        ctx->report->subsystem = subsystem;
    }
    return evgraft_fail_name(ctx->report, EVGRAFT_CATALOG_LAYOUT, catalog->name, cat_report.entry);
}

static evgraft_rc match_catalog_one(evgraft_walk_ctx *ctx, const ev_catalog *catalog, uint16_t subsystem) {
    const ev_catalog *app;
    evgraft_rc res;
    uint32_t pos = ctx->catalogs_seen;
    ctx->catalogs_seen++;
    if (evgraft_catalog_seen_before(ctx->foreign, pos, catalog)) return EVGRAFT_OK;
    res = check_catalog_layout(ctx, catalog, subsystem);
    if (res != EVGRAFT_OK) return res;
    app = evgraft_find_app_catalog(ctx, catalog->name);
    if (app != NULL) res = match_catalog_prefix(ctx, catalog, app);
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < catalog->entry_count; idx++) {
        res = evgraft_match_entry(ctx, catalog->entries[idx]);
    }
    return res;
}

evgraft_rc evgraft_match_catalog(evgraft_walk_ctx *ctx, const ev_catalog *catalog, uint16_t subsystem) {
    evgraft_rc res = match_catalog_one(ctx, catalog, subsystem);
    for (uint16_t lib = 0; res == EVGRAFT_OK && lib < catalog->library_count; lib++) {
        res = match_catalog_one(ctx, catalog->libraries[lib], subsystem);
    }
    return res;
}

static bool entry_listed(const ev_catalog *catalog, const ev_entry *entry) {
    if (catalog == NULL) return false;
    for (uint16_t idx = 0; idx < catalog->entry_count; idx++) {
        if (catalog->entries[idx] == entry) return true;
    }
    return false;
}

static bool entry_listed_in_tree(const ev_catalog *catalog, const ev_entry *entry) {
    if (entry_listed(catalog, entry)) return true;
    for (uint16_t lib = 0; catalog != NULL && lib < catalog->library_count; lib++) {
        if (entry_listed(catalog->libraries[lib], entry)) return true;
    }
    return false;
}

static bool entry_matched(const ev_system *sys, const ev_entry *entry) {
    for (uint16_t sub = 0; sub < sys->subsystem_count; sub++) {
        if (entry_listed_in_tree(sys->subsystems[sub].catalog, entry)) return true;
    }
    return entry_listed_in_tree(sys->foreign, entry);
}

static evgraft_rc match_reference(evgraft_walk_ctx *ctx, const ev_entry *entry) {
    return entry_matched(ctx->foreign, entry) ? EVGRAFT_OK : evgraft_match_entry(ctx, entry);
}

static evgraft_rc match_handlers(evgraft_walk_ctx *ctx, const ev_module *module) {
    evgraft_rc res = EVGRAFT_OK;
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < module->handler_count; idx++) {
        const ev_handler *handler = &module->handlers[idx];
        res = match_reference(ctx, handler->entry);
        for (uint16_t emit = 0; res == EVGRAFT_OK && emit < handler->emit_count; emit++) {
            if (handler->emits[emit].entry != NULL) res = match_reference(ctx, handler->emits[emit].entry);
        }
    }
    return res;
}

static evgraft_rc match_selectors(evgraft_walk_ctx *ctx, const ev_module *module) {
    evgraft_rc res = EVGRAFT_OK;
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < module->selector_count; idx++) {
        const ev_selector *selector = &module->selectors[idx];
        for (uint16_t fold = 0; res == EVGRAFT_OK && fold < selector->fold_count; fold++) {
            res = match_reference(ctx, selector->folds[fold].entry);
        }
    }
    return res;
}

static evgraft_rc match_slots(evgraft_walk_ctx *ctx, const ev_module *module) {
    evgraft_rc res = EVGRAFT_OK;
    for (uint16_t idx = 0; res == EVGRAFT_OK && idx < module->slot_count; idx++) {
        if (module->slots[idx] != NULL) res = match_reference(ctx, module->slots[idx]);
    }
    return res;
}

static evgraft_rc match_module(evgraft_walk_ctx *ctx, const ev_module *module) {
    evgraft_rc res = match_handlers(ctx, module);
    if (res == EVGRAFT_OK) res = match_selectors(ctx, module);
    if (res == EVGRAFT_OK) res = match_slots(ctx, module);
    return res;
}

static evgraft_rc match_refs(evgraft_walk_ctx *ctx, const ev_kind_ref *refs, uint16_t count) {
    for (uint16_t idx = 0; idx < count; idx++) {
        evgraft_rc res = match_reference(ctx, refs[idx].entry);
        if (res != EVGRAFT_OK) return res;
    }
    return EVGRAFT_OK;
}

evgraft_rc evgraft_match_system(evgraft_walk_ctx *ctx) {
    const ev_system *sys = ctx->foreign;
    evgraft_inst_ref inst;
    evgraft_rc res = EVGRAFT_OK;
    for (uint16_t sub = 0; res == EVGRAFT_OK && sub < sys->subsystem_count; sub++) {
        res = evgraft_match_catalog(ctx, sys->subsystems[sub].catalog, sub);
    }
    if (res == EVGRAFT_OK && sys->foreign != NULL) res = evgraft_match_catalog(ctx, sys->foreign, EVGRAFT_NONE);
    if (res == EVGRAFT_OK) res = match_refs(ctx, sys->inputs, sys->input_count);
    if (res == EVGRAFT_OK) res = match_refs(ctx, sys->outlets, sys->outlet_count);
    for (uint16_t ord = 0; res == EVGRAFT_OK && evgraft_inst_at(sys, ord, &inst); ord++) {
        if (!evgraft_module_seen_before(sys, ord, inst.instance->module)) {
            res = match_module(ctx, inst.instance->module);
        }
    }
    return res;
}
