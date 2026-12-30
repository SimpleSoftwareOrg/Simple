#ifndef LIB_RT_EVGRAFT_SRC_EVGRAFT_INTERNAL_H
#define LIB_RT_EVGRAFT_SRC_EVGRAFT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evgraft/evgraft.h"

typedef struct evgraft_map_pair {
    const void *from;
    const void *into;
} evgraft_map_pair;

typedef struct evgraft_map {
    unsigned char *bytes;
    uint32_t count;
    uint32_t cap;
} evgraft_map;

typedef struct evgraft_arena {
    unsigned char *table;
    size_t table_used;
    size_t table_cap;
    unsigned char *state;
    size_t state_used;
    size_t state_cap;
    bool state_is_zero;
    evgraft_map entries;
    evgraft_map modules;
    evgraft_map catalogs;
} evgraft_arena;

typedef struct evgraft_walk_ctx {
    const ev_system *foreign;
    const ev_system *const *apps;
    uint16_t app_count;
    evgraft_report *report;
    evgraft_need_bytes *need;
    evgraft_arena *arena;
    uint32_t catalogs_seen;
} evgraft_walk_ctx;

typedef struct evgraft_inst_ref {
    uint16_t subsystem;
    uint16_t index;
    const ev_instance *instance;
} evgraft_inst_ref;

__attribute__((warn_unused_result)) uintptr_t evgraft_ptr_addr(const void *ptr);
void evgraft_report_clear(evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_fail(evgraft_report *report, evgraft_rc result, uint16_t subsystem, uint16_t instance);
__attribute__((warn_unused_result)) evgraft_rc evgraft_fail_limit(evgraft_report *report, uint64_t found, uint64_t limit, uint16_t index);
__attribute__((warn_unused_result)) evgraft_rc evgraft_fail_name(evgraft_report *report, evgraft_rc result, const char *name, uint16_t index);
void evgraft_copy_name(char dst[EVGRAFT_NAME_CAP], const char *src);
__attribute__((warn_unused_result)) bool evgraft_same_name(const char *left, const char *right);
__attribute__((warn_unused_result)) bool evgraft_name_valid(const char *name);
__attribute__((warn_unused_result)) bool evgraft_aligned(const void *ptr);
__attribute__((warn_unused_result)) bool evgraft_add_size(size_t *total, size_t add);
__attribute__((warn_unused_result)) bool evgraft_mul_size(size_t *out, size_t count, size_t item);
__attribute__((warn_unused_result)) size_t evgraft_align8(size_t bytes);
__attribute__((warn_unused_result)) bool evgraft_add_aligned(size_t *total, size_t bytes);
__attribute__((warn_unused_result)) bool evgraft_add_array(size_t *total, size_t count, size_t item);

__attribute__((warn_unused_result)) evgraft_rc evgraft_check_system(const ev_system *system, bool require_null_state, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_check_apps(const ev_system *const *apps, uint16_t app_count, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_check_catalog_bounds(const ev_catalog *catalog, uint16_t subsystem, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_check_entry_bounds(const ev_entry *entry, uint16_t subsystem, uint16_t index,
                                                                          evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_check_module_bounds(const ev_module *module, uint16_t subsystem, uint16_t instance,
                                                                           evgraft_report *report);

__attribute__((warn_unused_result)) const ev_entry *evgraft_find_app_entry(const evgraft_walk_ctx *ctx, const char *name, bool *found_name);
__attribute__((warn_unused_result)) const ev_catalog *evgraft_find_app_catalog(const evgraft_walk_ctx *ctx, const char *name);
__attribute__((warn_unused_result)) evgraft_rc evgraft_match_entry(evgraft_walk_ctx *ctx, const ev_entry *entry);
__attribute__((warn_unused_result)) evgraft_rc evgraft_match_catalog(evgraft_walk_ctx *ctx, const ev_catalog *catalog, uint16_t subsystem);
__attribute__((warn_unused_result)) evgraft_rc evgraft_match_system(evgraft_walk_ctx *ctx);

__attribute__((warn_unused_result)) bool evgraft_inst_at(const ev_system *system, uint16_t ordinal, evgraft_inst_ref *ref);
__attribute__((warn_unused_result)) bool evgraft_module_seen_before(const ev_system *system, uint16_t ordinal, const ev_module *module);
__attribute__((warn_unused_result)) bool evgraft_catalog_seen_before(const ev_system *sys, uint32_t stop_at, const ev_catalog *target);
__attribute__((warn_unused_result)) bool evgraft_entry_seen_before(const ev_system *system, uint32_t stop_at, const ev_entry *entry);
__attribute__((warn_unused_result)) evgraft_rc evgraft_count_system(evgraft_walk_ctx *ctx, evgraft_need_bytes *need);

__attribute__((warn_unused_result)) const void *evgraft_map_find(const evgraft_map *map, const void *from);
void evgraft_map_put(evgraft_map *map, const void *from, const void *into);
__attribute__((warn_unused_result)) void *evgraft_alloc_table(evgraft_arena *arena, size_t bytes);
__attribute__((warn_unused_result)) void *evgraft_alloc_state(evgraft_arena *arena, size_t bytes);
void evgraft_commit_system(evgraft_walk_ctx *ctx, ev_system *out);

_Static_assert(sizeof(uintptr_t) == sizeof(const void *), "pointer fits uintptr_t");

#endif
