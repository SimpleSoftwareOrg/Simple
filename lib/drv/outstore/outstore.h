#ifndef LIB_DRV_OUTSTORE_OUTSTORE_H
#define LIB_DRV_OUTSTORE_OUTSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/foreign.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/outindex/outindex.h"
#include "lib/ds/outbook/outbook.h"

enum {
    OUTSTORE_FILES = OUTBOOK_ROWS,
    OUTSTORE_PAGE = 1024,
    OUTSTORE_WAITING = 630,
    OUTSTORE_CHECKED = 8192,
    OUTSTORE_PATH_BYTES = 1088,
    OUTSTORE_NAME_BYTES = 65
};

enum {
    OUTSTORE_TURN_ORDERS = 1024,
    OUTSTORE_TURN_BYTES = 268435456,
    OUTSTORE_HOUR_S = 3600,
    OUTSTORE_SPARE = 1024
};

typedef enum outstore_rc {
    OUTSTORE_OK = 0,
    OUTSTORE_MISSING,
    OUTSTORE_NOT_GIVEN,
    OUTSTORE_TOO_LARGE,
    OUTSTORE_NO_ROOM,
    OUTSTORE_BUSY,
    OUTSTORE_DAMAGED,
    OUTSTORE_FULL,
    OUTSTORE_FAILED,
    OUTSTORE_ARGUMENT
} outstore_rc;

typedef struct outstore_opener_ops {
    int64_t (*open_file)(void *context, outbook_place place, const char *name);
} outstore_opener_ops;

typedef struct outstore_opener {
    void *context;
    const outstore_opener_ops *ops;
} outstore_opener;

typedef struct outstore_folders {
    core_str_t paths[OUTBOOK_PLACES];
    char path[OUTSTORE_PATH_BYTES];
} outstore_folders;

typedef struct outstore_config {
    ports_kfs_t folders[OUTBOOK_PLACES];
    outstore_opener opener;
    outindex *index;
    uint64_t limits[OUTBOOK_PLACES];
    uint64_t start_s;
    void *room;
    size_t room_bytes;
} outstore_config;

typedef struct outstore_owner {
    uint64_t workspace;
    uint64_t edit;
    uint32_t hour;
    bool pinned;
} outstore_owner;

typedef struct outstore_source {
    const ports_foreign *files;
    core_str_t name;
} outstore_source;

typedef struct outstore_ended {
    uint64_t workspace;
    const outbook_digest *keep;
    uint32_t keep_count;
} outstore_ended;

typedef struct outstore_round {
    uint64_t now_s;
    const outstore_ended *ended;
    uint32_t ended_count;
} outstore_round;

typedef struct outstore_report {
    uint32_t moved;
    uint32_t dropped;
    uint32_t lost;
    uint32_t turns;
    uint32_t unseen;
    bool disk_full;
} outstore_report;

typedef struct outstore_entry {
    outindex_digest digest;
    uint64_t size;
    uint64_t used_s;
    uint64_t workspace;
    outbook_place place;
    uint32_t rows;
    bool twice;
    bool gone;
} outstore_entry;

typedef struct outstore {
    outstore_config config;
    uint32_t waiting_count;
    uint32_t entry_count;
    uint32_t memory_count;
    uint32_t gone_count;
    uint32_t going_count;
    uint32_t unpin_failed;
    bool tight;
    outbook book;
    outbook_memory book_memory;
    outindex_result waiting[OUTSTORE_WAITING];
    outindex_digest checked[OUTSTORE_CHECKED];
    bool is_checked[OUTSTORE_CHECKED];
    ports_kfs_dirent_t page[OUTSTORE_PAGE];
    outstore_entry entries[OUTSTORE_FILES];
    outindex_digest gone[OUTINDEX_KEYS];
    outbook_row rows[OUTBOOK_ROWS];
    uint32_t queues[OUTBOOK_QUEUES][OUTBOOK_ROWS];
} outstore;

__attribute__((warn_unused_result)) bool outstore_init(outstore *store, const outstore_config *config);
__attribute__((warn_unused_result)) outstore_rc outstore_put(outstore *store, core_str_t bytes, const outstore_owner *owner, outindex_digest *digest);
__attribute__((warn_unused_result)) outstore_rc outstore_put_file(outstore *store, const outstore_source *source, const outstore_owner *owner,
                                                                  outindex_digest *digest);
__attribute__((warn_unused_result)) outstore_rc outstore_use(outstore *store, const outindex_digest *digest, const outstore_owner *owner);
__attribute__((warn_unused_result)) outstore_rc outstore_note(outstore *store, const outindex_result *results, size_t count);
__attribute__((warn_unused_result)) outstore_rc outstore_open(outstore *store, const outindex_digest *digest, int32_t *descriptor);
__attribute__((warn_unused_result)) outstore_rc outstore_pin(outstore *store, const outindex_digest *digests, size_t count);
__attribute__((warn_unused_result)) outstore_rc outstore_unpin(outstore *store, const outindex_digest *digests, size_t count);
__attribute__((warn_unused_result)) outstore_rc outstore_settle(outstore *store, const outstore_round *round, outstore_report *report);
__attribute__((warn_unused_result)) int64_t outstore_open_real(void *context, outbook_place place, const char *name);

#endif
