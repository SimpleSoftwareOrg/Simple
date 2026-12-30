#ifndef LIB_RT_EVGRAFT_EVGRAFT_H
#define LIB_RT_EVGRAFT_EVGRAFT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evgraft/evgraft_export.h"

enum { EVGRAFT_NONE = 0xFFFF, EVGRAFT_NAME_CAP = EV_MAX_NAME_BYTES + 1 };

typedef enum {
    EVGRAFT_OK = 0,
    EVGRAFT_ARG,
    EVGRAFT_LIMIT,
    EVGRAFT_EXPORT_MISMATCH,
    EVGRAFT_CATALOG_LAYOUT,
    EVGRAFT_ENTRY_CHANGED,
    EVGRAFT_CATALOG_SHORT,
    EVGRAFT_CATALOG_MISMATCH,
    EVGRAFT_STATE_GIVEN,
    EVGRAFT_MEMORY,
    EVGRAFT_IN_USE
} evgraft_rc;

typedef struct evgraft_need_args {
    const ev_system *foreign;
    const ev_system *const *apps;
    uint16_t app_count;
} evgraft_need_args;

typedef struct evgraft_need_bytes {
    size_t table_bytes;
    size_t state_bytes;
    uint32_t entry_refs;
    uint32_t instances;
    uint32_t catalogs;
    uint32_t new_entries;
} evgraft_need_bytes;

typedef struct evgraft_args {
    const ev_system *foreign;
    const ev_system *const *apps;
    uint16_t app_count;
    void *table_mem;
    size_t table_bytes;
    void *state_mem;
    size_t state_bytes;
    bool state_is_zero;
} evgraft_args;

typedef struct evgraft_report {
    evgraft_rc result;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t index;
    bool grown;
    uint16_t grown_count;
    uint64_t found;
    uint64_t limit;
    char name[EVGRAFT_NAME_CAP];
    evcat_report catalog;
} evgraft_report;

typedef struct evgraft_range {
    const void *base;
    size_t bytes;
} evgraft_range;

typedef struct evgraft_drop_report {
    evgraft_rc result;
    uint64_t table_hits;
    uint64_t state_hits;
    uint64_t text_hits;
    uint16_t first_instance;
    uint32_t first_offset;
    char first_name[EVGRAFT_NAME_CAP];
} evgraft_drop_report;

__attribute__((warn_unused_result)) evgraft_rc evgraft_check_export(const evgraft_export *exported, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_need(const evgraft_need_args *args, evgraft_need_bytes *need, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_graft(ev_system *out, const evgraft_args *args, evgraft_report *report);
__attribute__((warn_unused_result)) const ev_entry *evgraft_entry_known(const ev_system *const *apps, uint16_t app_count, const ev_entry *entry);
__attribute__((warn_unused_result)) evgraft_rc evgraft_drop(const ev_system *system, const evgraft_range *range, evgraft_drop_report *report);
__attribute__((warn_unused_result)) const char *evgraft_result_name(evgraft_rc result);

#endif
