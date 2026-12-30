#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_OUTSIDE_STATUS_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_OUTSIDE_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum {
    OUTSIDE_STATUS_ADAPTERS = 4,
    OUTSIDE_STATUS_ICASH = 0,
    OUTSIDE_STATUS_ACCESS = 1,
    OUTSIDE_STATUS_D1 = 2,
    OUTSIDE_STATUS_VIVA = 3,
    OUTSIDE_STATUS_ADAPTER_BYTES = 40,
    OUTSIDE_STATUS_STATE_BYTES = 192,
    OUTSIDE_STATUS_FOLD_COUNT = 8,
    OUTSIDE_STATUS_SKIPPED_MAX = 65535,
    OUTSIDE_STATUS_LIST_ITEMS = 0,
    OUTSIDE_STATUS_LIST_GROUPS = 1,
    OUTSIDE_STATUS_LIST_COMPLETED = 2,
    OUTSIDE_STATUS_LIST_DELETED = 3,
    OUTSIDE_STATUS_LIST_OPEN = 4,
    OUTSIDE_STATUS_LISTS = 5
};

typedef struct outside_status_adapter {
    int64_t last_ok_s;
    int64_t last_failure_s;
    int64_t started_s;
    uint32_t call;
    uint32_t skipped;
    uint8_t last_outcome;
    uint8_t reserved[7];
} outside_status_adapter;

typedef struct outside_status_gone {
    int64_t last_s;
    uint32_t count;
    uint32_t refused;
} outside_status_gone;

typedef struct outside_status_list {
    uint32_t seen;
    uint32_t put;
    uint8_t cut[OUTSIDE_STATUS_LISTS];
    uint8_t pages;
    uint8_t reserved[2];
} outside_status_list;

typedef struct outside_status_status {
    outside_status_adapter adapters[OUTSIDE_STATUS_ADAPTERS];
    outside_status_gone gone;
    outside_status_list list;
} outside_status_status;

typedef struct outside_status_state {
    outside_status_status status;
} outside_status_state;

typedef struct outside_status_line {
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    uint8_t last_outcome;
    uint8_t in_flight;
    uint16_t skipped_records;
    uint32_t gone_count;
    int64_t gone_last_utc;
    uint32_t void_refused;
    uint8_t list_cut[OUTSIDE_STATUS_LISTS];
    uint8_t reserved[7];
} outside_status_line;

_Static_assert(sizeof(outside_status_adapter) == OUTSIDE_STATUS_ADAPTER_BYTES, "an adapter status is 40 bytes");
_Static_assert(offsetof(outside_status_adapter, call) == 24, "the open call follows the three times");
_Static_assert(offsetof(outside_status_adapter, last_outcome) == 32, "outside_status_adapter has no implicit padding");
_Static_assert(sizeof(outside_status_gone) == 16, "the gone count is 16 bytes");
_Static_assert(offsetof(outside_status_status, gone) == 160, "the gone count follows the four adapters");
_Static_assert(sizeof(outside_status_status) == OUTSIDE_STATUS_STATE_BYTES, "the selector is 192 bytes");
_Static_assert(sizeof(outside_status_list) == 16, "the list count is 16 bytes");
_Static_assert(offsetof(outside_status_status, list) == 176, "the list count follows the gone count");
_Static_assert(sizeof(outside_status_state) == OUTSIDE_STATUS_STATE_BYTES, "the module state is the selector");
_Static_assert(sizeof(outside_status_line) == 48, "outside_status_line has no implicit padding");

extern const ev_module outside_status_module;

__attribute__((warn_unused_result)) const outside_status_adapter *outside_status_adapter_of(const outside_status_status *state, uint32_t adapter);
__attribute__((warn_unused_result)) bool outside_status_line_of(const outside_status_status *state, uint32_t adapter, outside_status_line *line);

#endif
