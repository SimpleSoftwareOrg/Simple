#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

typedef struct drop_ctx {
    const ev_system *system;
    uintptr_t start;
    size_t bytes;
    evgraft_drop_report *report;
    uint16_t instance_ordinal;
    bool has_first;
} drop_ctx;

static bool in_range(const drop_ctx *ctx, uintptr_t addr) {
    return addr >= ctx->start && (addr - ctx->start) < ctx->bytes;
}

static void record_first(drop_ctx *ctx, uint16_t instance, uint32_t offset, const char *name) {
    if (ctx->has_first) return;
    ctx->has_first = true;
    ctx->report->first_instance = instance;
    ctx->report->first_offset = offset;
    evgraft_copy_name(ctx->report->first_name, name);
}

static void hit_table(drop_ctx *ctx, const void *ptr, const char *name) {
    if (ptr == NULL || !in_range(ctx, evgraft_ptr_addr(ptr))) return;
    ctx->report->table_hits++;
    record_first(ctx, EVGRAFT_NONE, 0, name);
}

static void hit_text(drop_ctx *ctx, const char *text) {
    if (text == NULL || !in_range(ctx, evgraft_ptr_addr(text))) return;
    ctx->report->text_hits++;
}

static void scan_entry(drop_ctx *ctx, const ev_entry *entry) {
    if (entry == NULL) return;
    hit_table(ctx, entry, entry->name);
    hit_text(ctx, entry->name);
    hit_table(ctx, entry->fields, entry->name);
    hit_table(ctx, entry->tail_fields, entry->name);
    for (uint16_t idx = 0; idx < entry->field_count; idx++) hit_text(ctx, entry->fields[idx].name);
    for (uint16_t idx = 0; idx < entry->tail_field_count; idx++) hit_text(ctx, entry->tail_fields[idx].name);
}

static void scan_catalog_only(drop_ctx *ctx, const ev_catalog *catalog) {
    if (catalog == NULL) return;
    hit_table(ctx, catalog, catalog->name);
    hit_text(ctx, catalog->name);
    hit_table(ctx, catalog->entries, catalog->name);
    for (uint16_t idx = 0; idx < catalog->entry_count; idx++) scan_entry(ctx, catalog->entries[idx]);
}

static void scan_catalog(drop_ctx *ctx, const ev_catalog *catalog) {
    if (catalog == NULL) return;
    scan_catalog_only(ctx, catalog);
    hit_table(ctx, catalog->libraries, catalog->name);
    for (uint16_t lib = 0; lib < catalog->library_count; lib++) scan_catalog_only(ctx, catalog->libraries[lib]);
}

static void scan_handlers(drop_ctx *ctx, const ev_module *module) {
    hit_table(ctx, module->handlers, module->name);
    for (uint16_t idx = 0; idx < module->handler_count; idx++) {
        const ev_handler *handler = &module->handlers[idx];
        scan_entry(ctx, handler->entry);
        hit_table(ctx, handler->emits, module->name);
        for (uint16_t emit = 0; emit < handler->emit_count; emit++) scan_entry(ctx, handler->emits[emit].entry);
    }
}

static void scan_selectors(drop_ctx *ctx, const ev_module *module) {
    hit_table(ctx, module->selectors, module->name);
    for (uint16_t idx = 0; idx < module->selector_count; idx++) {
        const ev_selector *sel = &module->selectors[idx];
        hit_text(ctx, sel->name);
        hit_table(ctx, sel->folds, sel->name);
        for (uint16_t fold = 0; fold < sel->fold_count; fold++) scan_entry(ctx, sel->folds[fold].entry);
    }
}

static void scan_module(drop_ctx *ctx, const ev_module *module) {
    hit_table(ctx, module, module->name);
    hit_text(ctx, module->name);
    scan_handlers(ctx, module);
    hit_table(ctx, module->reads, module->name);
    for (uint16_t idx = 0; idx < module->read_count; idx++) hit_text(ctx, module->reads[idx].selector);
    scan_selectors(ctx, module);
    hit_table(ctx, module->slots, module->name);
    for (uint16_t idx = 0; idx < module->slot_count; idx++) scan_entry(ctx, module->slots[idx]);
}

static void scan_state_words(drop_ctx *ctx, const unsigned char *state, uint32_t bytes, const char *name) {
    enum { WORD_BYTES = sizeof(uintptr_t) };
    if (state == NULL || bytes < WORD_BYTES) return;
    for (uint32_t off = 0; off <= bytes - WORD_BYTES; off += WORD_BYTES) {
        uintptr_t word = 0;
        memcpy(&word, state + off, sizeof word);
        if (in_range(ctx, word)) {
            ctx->report->state_hits++;
            record_first(ctx, ctx->instance_ordinal, off, name);
        }
    }
}

static void scan_instance(drop_ctx *ctx, const ev_instance *inst) {
    if (!evgraft_module_seen_before(ctx->system, ctx->instance_ordinal, inst->module)) {
        scan_module(ctx, inst->module);
    }
    hit_table(ctx, inst->state, inst->module->name);
    hit_table(ctx, inst->initial, inst->module->name);
    hit_table(ctx, inst->binds, inst->module->name);
    scan_state_words(ctx, inst->state, inst->state_bytes, inst->module->name);
    ctx->instance_ordinal++;
}

static void scan_refs(drop_ctx *ctx, const ev_kind_ref *refs, uint16_t count, const char *name) {
    hit_table(ctx, refs, name);
    for (uint16_t idx = 0; idx < count; idx++) scan_entry(ctx, refs[idx].entry);
}

static void scan_system(drop_ctx *ctx, const ev_system *sys) {
    hit_table(ctx, sys, sys->name);
    hit_text(ctx, sys->name);
    hit_table(ctx, sys->subsystems, sys->name);
    for (uint16_t sub = 0; sub < sys->subsystem_count; sub++) {
        const ev_subsystem *part = &sys->subsystems[sub];
        hit_text(ctx, part->name);
        scan_catalog(ctx, part->catalog);
        hit_table(ctx, part->instances, part->name);
        for (uint16_t idx = 0; idx < part->instance_count; idx++) scan_instance(ctx, &part->instances[idx]);
    }
    scan_catalog(ctx, sys->foreign);
    hit_table(ctx, sys->shared, sys->name);
    for (uint16_t idx = 0; idx < sys->shared_count; idx++) scan_instance(ctx, &sys->shared[idx]);
    scan_refs(ctx, sys->inputs, sys->input_count, sys->name);
    scan_refs(ctx, sys->outlets, sys->outlet_count, sys->name);
}

static evgraft_rc run_drop_scan(const ev_system *system, const evgraft_range *range, evgraft_drop_report *target) {
    drop_ctx ctx = {.system = system, .start = evgraft_ptr_addr(range->base), .bytes = range->bytes,
                    .report = target, .instance_ordinal = 0, .has_first = false};
    scan_system(&ctx, system);
    target->result = (target->table_hits > 0 || target->state_hits > 0) ? EVGRAFT_IN_USE : EVGRAFT_OK;
    return target->result;
}

evgraft_rc evgraft_drop(const ev_system *system, const evgraft_range *range, evgraft_drop_report *report) {
    evgraft_drop_report local;
    evgraft_drop_report *target = report != NULL ? report : &local;
    evgraft_report check;
    evgraft_rc res;
    memset(target, 0, sizeof *target);
    target->first_instance = EVGRAFT_NONE;
    if (system == NULL || range == NULL || range->base == NULL || range->bytes == 0) {
        target->result = EVGRAFT_ARG;
        return EVGRAFT_ARG;
    }
    evgraft_report_clear(&check);
    res = evgraft_check_system(system, false, &check);
    if (res != EVGRAFT_OK) {
        target->result = res;
        return res;
    }
    return run_drop_scan(system, range, target);
}
