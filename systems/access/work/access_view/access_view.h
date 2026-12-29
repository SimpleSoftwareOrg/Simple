#ifndef SYSTEMS_ACCESS_WORK_ACCESS_VIEW_ACCESS_VIEW_H
#define SYSTEMS_ACCESS_WORK_ACCESS_VIEW_ACCESS_VIEW_H

#include <stdint.h>

#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/access/work/catalog/access_work_catalog.h"

enum {
    ACCESS_VIEW_TAKEN_MOST = 1024,
    ACCESS_VIEW_TEXT_BUDGET = 24000,
    ACCESS_VIEW_MORE_BYTES = 96,
    ACCESS_VIEW_DATA_MOST = 63265
};

typedef struct access_view_pending {
    uint64_t conn;
    uint64_t call;
    uint64_t middle;
} access_view_pending;

typedef struct access_view_took {
    uint64_t act;
    uint64_t reference;
    uint32_t by_person;
    uint32_t reserved;
} access_view_took;

typedef struct access_view_taken {
    uint32_t count;
    uint32_t reserved;
    access_view_took rows[ACCESS_VIEW_TAKEN_MOST];
} access_view_taken;

typedef struct access_view_state {
    access_view_pending pending;
    access_view_taken taken;
} access_view_state;

_Static_assert(sizeof(access_view_pending) == 24, "one call that waits is 24 bytes");
_Static_assert(sizeof(access_view_taken) == 24584, "who took whom in is 24,584 bytes");

extern const ev_module access_view_module;

__attribute__((warn_unused_result)) const rows_table *access_view_table_of(uint16_t tool);

#endif
