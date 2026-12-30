#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

enum { SETTLE_PART_BYTES = 4096 };

const void *evgraft_map_find(const evgraft_map *map, const void *from) {
    evgraft_map_pair pair;
    for (uint32_t idx = 0; idx < map->count; idx++) {
        memcpy(&pair, map->bytes + (size_t)idx * sizeof pair, sizeof pair);
        if (pair.from == from) return pair.into;
    }
    return NULL;
}

void evgraft_map_put(evgraft_map *map, const void *from, const void *into) {
    evgraft_map_pair pair = {.from = from, .into = into};
    if (map->count >= map->cap) return;
    memcpy(map->bytes + (size_t)map->count * sizeof pair, &pair, sizeof pair);
    map->count++;
}

void *evgraft_alloc_table(evgraft_arena *arena, size_t bytes) {
    size_t span = evgraft_align8(bytes);
    void *ptr;
    if (span == 0) return NULL;
    ptr = arena->table + arena->table_used;
    arena->table_used += span;
    if (span > bytes) memset((unsigned char *)ptr + bytes, 0, span - bytes);
    return ptr;
}

void *evgraft_alloc_state(evgraft_arena *arena, size_t bytes) {
    size_t span = evgraft_align8(bytes);
    void *ptr;
    if (span == 0) return NULL;
    ptr = arena->state + arena->state_used;
    arena->state_used += span;
    return ptr;
}

static const ev_entry *copy_entry(evgraft_walk_ctx *ctx, const ev_entry *src) {
    ev_entry *dst = evgraft_alloc_table(ctx->arena, sizeof *dst);
    ev_field *fields = NULL;
    ev_field *tail_fields = NULL;
    *dst = *src;
    if (src->field_count > 0) {
        fields = evgraft_alloc_table(ctx->arena, (size_t)src->field_count * sizeof *fields);
        memcpy(fields, src->fields, (size_t)src->field_count * sizeof *fields);
    }
    if (src->tail_field_count > 0) {
        tail_fields = evgraft_alloc_table(ctx->arena, (size_t)src->tail_field_count * sizeof *tail_fields);
        memcpy(tail_fields, src->tail_fields, (size_t)src->tail_field_count * sizeof *tail_fields);
    }
    dst->fields = fields;
    dst->tail_fields = tail_fields;
    evgraft_map_put(&ctx->arena->entries, src, dst);
    return dst;
}

static const ev_entry *graft_entry(evgraft_walk_ctx *ctx, const ev_entry *src) {
    const ev_entry *mapped;
    const ev_entry *app_entry;
    if (src == NULL) return NULL;
    mapped = evgraft_map_find(&ctx->arena->entries, src);
    if (mapped != NULL) return mapped;
    app_entry = evgraft_find_app_entry(ctx, src->name, NULL);
    if (app_entry != NULL) {
        evgraft_map_put(&ctx->arena->entries, src, app_entry);
        return app_entry;
    }
    return copy_entry(ctx, src);
}

static const ev_entry *const *copy_catalog_entries(evgraft_walk_ctx *ctx, const ev_entry *const *src, uint16_t count) {
    const ev_entry **entries;
    if (count == 0) return NULL;
    entries = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *entries);
    for (uint16_t idx = 0; idx < count; idx++) entries[idx] = graft_entry(ctx, src[idx]);
    return entries;
}

static const ev_entry *const *copy_foreign_entries(evgraft_walk_ctx *ctx, const ev_entry *const *src, uint16_t count) {
    const ev_entry **entries;
    if (count == 0) return NULL;
    entries = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *entries);
    for (uint16_t idx = 0; idx < count; idx++) entries[idx] = graft_entry(ctx, src[idx]);
    return entries;
}

static const ev_catalog *copy_catalog_one(evgraft_walk_ctx *ctx, const ev_catalog *src,
                                          const ev_catalog *const *libraries, bool is_foreign) {
    const ev_catalog *mapped = src == NULL ? NULL : evgraft_map_find(&ctx->arena->catalogs, src);
    ev_catalog *dst;
    if (src == NULL || mapped != NULL) return mapped;
    dst = evgraft_alloc_table(ctx->arena, sizeof *dst);
    *dst = *src;
    dst->entries = is_foreign ? copy_foreign_entries(ctx, src->entries, src->entry_count)
                              : copy_catalog_entries(ctx, src->entries, src->entry_count);
    dst->libraries = libraries;
    evgraft_map_put(&ctx->arena->catalogs, src, dst);
    return dst;
}

static const ev_catalog *copy_catalog(evgraft_walk_ctx *ctx, const ev_catalog *src, bool is_foreign) {
    const ev_catalog *mapped = src == NULL ? NULL : evgraft_map_find(&ctx->arena->catalogs, src);
    const ev_catalog **libraries = NULL;
    if (src == NULL || mapped != NULL) return mapped;
    if (src->library_count > 0) {
        libraries = evgraft_alloc_table(ctx->arena, (size_t)src->library_count * sizeof *libraries);
        for (uint16_t lib = 0; lib < src->library_count; lib++) {
            libraries[lib] = copy_catalog_one(ctx, src->libraries[lib], NULL, false);
        }
    }
    return copy_catalog_one(ctx, src, libraries, is_foreign);
}

static ev_emit *copy_emits(evgraft_walk_ctx *ctx, const ev_emit *src, uint16_t count) {
    ev_emit *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].entry = graft_entry(ctx, src[idx].entry);
    }
    return dst;
}

static ev_handler *copy_handlers(evgraft_walk_ctx *ctx, const ev_handler *src, uint16_t count) {
    ev_handler *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].entry = graft_entry(ctx, src[idx].entry);
        dst[idx].emits = copy_emits(ctx, src[idx].emits, src[idx].emit_count);
    }
    return dst;
}

static ev_fold *copy_folds(evgraft_walk_ctx *ctx, const ev_fold *src, uint16_t count) {
    ev_fold *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].entry = graft_entry(ctx, src[idx].entry);
    }
    return dst;
}

static ev_selector *copy_selectors(evgraft_walk_ctx *ctx, const ev_selector *src, uint16_t count) {
    ev_selector *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].folds = copy_folds(ctx, src[idx].folds, src[idx].fold_count);
    }
    return dst;
}

static const ev_entry *const *copy_slots(evgraft_walk_ctx *ctx, const ev_entry *const *src, uint16_t count) {
    const ev_entry **dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) dst[idx] = graft_entry(ctx, src[idx]);
    return dst;
}

static const ev_module *copy_module(evgraft_walk_ctx *ctx, const ev_module *src) {
    const ev_module *mapped = evgraft_map_find(&ctx->arena->modules, src);
    ev_module *dst;
    ev_read *reads = NULL;
    if (mapped != NULL) return mapped;
    dst = evgraft_alloc_table(ctx->arena, sizeof *dst);
    *dst = *src;
    dst->handlers = copy_handlers(ctx, src->handlers, src->handler_count);
    if (src->read_count > 0) {
        reads = evgraft_alloc_table(ctx->arena, (size_t)src->read_count * sizeof *reads);
        memcpy(reads, src->reads, (size_t)src->read_count * sizeof *reads);
    }
    dst->reads = reads;
    dst->selectors = copy_selectors(ctx, src->selectors, src->selector_count);
    dst->slots = copy_slots(ctx, src->slots, src->slot_count);
    evgraft_map_put(&ctx->arena->modules, src, dst);
    return dst;
}

static void settle(unsigned char *state, const unsigned char *initial, size_t bytes) {
    static const unsigned char blank[SETTLE_PART_BYTES] = {0};
    size_t part;
    for (size_t offset = 0; offset < bytes; offset += part) {
        const unsigned char *wanted = initial == NULL ? blank : initial + offset;
        part = bytes - offset < SETTLE_PART_BYTES ? bytes - offset : SETTLE_PART_BYTES;
        if (memcmp(state + offset, wanted, part) != 0) memcpy(state + offset, wanted, part);
    }
}

static void settle_state(const evgraft_walk_ctx *ctx, unsigned char *state, const unsigned char *initial, size_t bytes) {
    if (initial == NULL && ctx->arena->state_is_zero) return;
    settle(state, initial, bytes);
    settle(state + bytes, NULL, evgraft_align8(bytes) - bytes);
}

static void copy_instance_state(evgraft_walk_ctx *ctx, const ev_instance *src, ev_instance *dst) {
    void *initial = NULL;
    unsigned char *state = NULL;
    if (src->state_bytes > 0) {
        state = evgraft_alloc_state(ctx->arena, src->state_bytes);
        if (src->initial != NULL) {
            initial = evgraft_alloc_table(ctx->arena, src->state_bytes);
            memcpy(initial, src->initial, src->state_bytes);
        }
        settle_state(ctx, state, initial, src->state_bytes);
    }
    dst->initial = initial;
    dst->state = state;
}

static void copy_instance(evgraft_walk_ctx *ctx, const ev_instance *src, ev_instance *dst) {
    ev_bind *binds = NULL;
    *dst = *src;
    dst->module = copy_module(ctx, src->module);
    if (src->bind_count > 0) {
        binds = evgraft_alloc_table(ctx->arena, (size_t)src->bind_count * sizeof *binds);
        memcpy(binds, src->binds, (size_t)src->bind_count * sizeof *binds);
    }
    dst->binds = binds;
    copy_instance_state(ctx, src, dst);
}

static ev_kind_ref *copy_inputs(evgraft_walk_ctx *ctx, const ev_kind_ref *src, uint16_t count) {
    ev_kind_ref *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].entry = graft_entry(ctx, src[idx].entry);
    }
    return dst;
}

static ev_kind_ref *copy_outlets(evgraft_walk_ctx *ctx, const ev_kind_ref *src, uint16_t count) {
    ev_kind_ref *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) {
        dst[idx] = src[idx];
        dst[idx].entry = graft_entry(ctx, src[idx].entry);
    }
    return dst;
}

static ev_instance *copy_instances(evgraft_walk_ctx *ctx, const ev_instance *src, uint16_t count) {
    ev_instance *dst;
    if (count == 0) return NULL;
    dst = evgraft_alloc_table(ctx->arena, (size_t)count * sizeof *dst);
    for (uint16_t idx = 0; idx < count; idx++) copy_instance(ctx, &src[idx], &dst[idx]);
    return dst;
}

void evgraft_commit_system(evgraft_walk_ctx *ctx, ev_system *out) {
    const ev_system *src = ctx->foreign;
    ev_subsystem *subs = NULL;
    *out = *src;
    if (src->subsystem_count > 0) {
        subs = evgraft_alloc_table(ctx->arena, (size_t)src->subsystem_count * sizeof *subs);
        for (uint16_t idx = 0; idx < src->subsystem_count; idx++) {
            subs[idx] = src->subsystems[idx];
            subs[idx].catalog = copy_catalog(ctx, src->subsystems[idx].catalog, false);
            subs[idx].instances = copy_instances(ctx, src->subsystems[idx].instances, src->subsystems[idx].instance_count);
        }
    }
    out->subsystems = subs;
    out->foreign = copy_catalog(ctx, src->foreign, true);
    out->shared = copy_instances(ctx, src->shared, src->shared_count);
    out->inputs = copy_inputs(ctx, src->inputs, src->input_count);
    out->outlets = copy_outlets(ctx, src->outlets, src->outlet_count);
}
