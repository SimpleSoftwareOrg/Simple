#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_GUARD_RECORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_GUARD_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum { RUN_PATCH_GUARDED_BYTES = 32, RUN_PATCH_GUARDED_ROWS_MAX = 2048 };

typedef struct run_patch_guarded {
    uint64_t run_id;
    uint32_t list_bytes;
    uint32_t files;
    uint32_t owner_files;
    uint32_t unread_files;
    uint32_t rows_bytes;
    uint32_t spare_count;
} run_patch_guarded;

_Static_assert(sizeof(run_patch_guarded) == RUN_PATCH_GUARDED_BYTES, "run.patch.guarded is 32 bytes");
_Static_assert(offsetof(run_patch_guarded, files) == 12, "run.patch.guarded.files at 12");
_Static_assert(offsetof(run_patch_guarded, rows_bytes) == 24, "run.patch.guarded.rows_bytes at 24");

#endif
