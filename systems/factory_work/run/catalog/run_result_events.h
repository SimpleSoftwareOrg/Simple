#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_RESULT_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_RESULT_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_PATCH_READY_BYTES = 96,
    RUN_PATCH_FAILED_BYTES = 16,
    RUN_PUBLISH_WANTED_BYTES = 128,
    RUN_PUBLISHED_BYTES = 56,
    RUN_PUBLISH_FAILED_BYTES = 16,
    RUN_PULL_SEEN_BYTES = 24,
    RUN_PULL_MERGE_BYTES = 16,
    RUN_REPORT_READ_BYTES = 16,
    RUN_PATCH_CHECK_BYTES = 80,
    RUN_PUBLISH_FOUND_BYTES = 56,
    RUN_RESULT_HASH_BYTES = 32,
    RUN_PATCH_READY_RESERVED = 4,
    RUN_PATCH_CHECK_RESERVED = 3,
    RUN_PUBLISH_FOUND_RESERVED = 3,
    RUN_PATCH_FAILED_RESERVED = 6,
    RUN_RESULT_HEX = 40,
    RUN_PUBLISH_WANTED_RESERVED = 5,
    RUN_PUBLISH_FAILED_RESERVED = 6,
    RUN_PULL_SEEN_RESERVED = 3,
    RUN_PULL_MERGE_RESERVED = 3,
    RUN_REPORT_READ_RESERVED = 5
};

enum { RUN_PATCH_ROWS_MAX = 8192, RUN_PATCH_LAST_STEP = 0, RUN_PUBLISH_TITLE_MAX = 200, RUN_PUBLISH_LAST_STEP = 15 };

enum {
    RUN_PATCH_GOOD = 0,
    RUN_PATCH_EMPTY = 1,
    RUN_PATCH_MALFORMED = 2,
    RUN_PATCH_TOO_MANY_FILES = 3,
    RUN_PATCH_DENIED_PATH = 4,
    RUN_PATCH_LINK = 5,
    RUN_PATCH_SUBMODULE = 6,
    RUN_PATCH_BINARY = 7,
    RUN_PATCH_ODD_PATH = 8,
    RUN_PATCH_TOO_LARGE = 9,
    RUN_PATCH_BAD_MODE = 10
};

enum { RUN_PATCH_WHY_SECRET = 10, RUN_PATCH_WHY_UNCHECKED = 11, RUN_PATCH_WHY_CONTAINER = 12 };

enum { RUN_PULL_OPEN = 1, RUN_PULL_MERGED = 2, RUN_PULL_CLOSED = 3 };

enum { RUN_MERGE_CLEAR = 1, RUN_MERGE_CONFLICT = 2, RUN_MERGE_UNKNOWN = 3 };

typedef struct run_patch_ready {
    uint64_t run_id;
    uint32_t bytes;
    uint32_t added;
    uint32_t removed;
    uint16_t files;
    uint8_t verdict;
    uint8_t has_report;
    uint8_t patch[RUN_RESULT_HASH_BYTES];
    uint8_t report[RUN_RESULT_HASH_BYTES];
    uint32_t rows_bytes;
    uint8_t reserved[RUN_PATCH_READY_RESERVED];
} run_patch_ready;

typedef struct run_patch_failed {
    uint64_t run_id;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[RUN_PATCH_FAILED_RESERVED];
} run_patch_failed;

typedef struct run_publish_wanted {
    uint64_t run_id;
    uint32_t issue;
    uint32_t patch_bytes;
    uint8_t patch[RUN_RESULT_HASH_BYTES];
    uint8_t report[RUN_RESULT_HASH_BYTES];
    char base[RUN_RESULT_HEX];
    uint16_t title_bytes;
    uint8_t has_report;
    uint8_t reserved[RUN_PUBLISH_WANTED_RESERVED];
} run_publish_wanted;

typedef struct run_published {
    uint64_t run_id;
    uint32_t issue;
    uint32_t pull;
    char head[RUN_RESULT_HEX];
} run_published;

typedef struct run_publish_failed {
    uint64_t run_id;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[RUN_PUBLISH_FAILED_RESERVED];
} run_publish_failed;

typedef struct run_pull_seen {
    uint64_t run_id;
    uint32_t pull;
    uint16_t total;
    uint16_t passed;
    uint16_t failed;
    uint16_t pending;
    uint8_t state;
    uint8_t reserved[RUN_PULL_SEEN_RESERVED];
} run_pull_seen;

typedef struct run_pull_merge {
    uint64_t run_id;
    uint32_t pull;
    uint8_t merge;
    uint8_t reserved[RUN_PULL_MERGE_RESERVED];
} run_pull_merge;

typedef struct run_report_read {
    uint64_t run_id;
    uint8_t met;
    uint8_t not_met;
    uint8_t not_checked;
    uint8_t reserved[RUN_REPORT_READ_RESERVED];
} run_report_read;

typedef struct run_patch_check {
    uint64_t run_id;
    uint32_t bytes;
    uint8_t has_report;
    uint8_t reserved[RUN_PATCH_CHECK_RESERVED];
    uint8_t patch[RUN_RESULT_HASH_BYTES];
    uint8_t report[RUN_RESULT_HASH_BYTES];
} run_patch_check;

typedef struct run_publish_found {
    uint64_t run_id;
    uint32_t pull;
    uint8_t step;
    uint8_t reserved[RUN_PUBLISH_FOUND_RESERVED];
    char head[RUN_RESULT_HEX];
} run_publish_found;

_Static_assert(sizeof(run_patch_ready) == RUN_PATCH_READY_BYTES, "run.patch.ready is 96 bytes");
_Static_assert(offsetof(run_patch_ready, rows_bytes) == 88, "run.patch.ready.rows_bytes at 88");
_Static_assert(sizeof(run_patch_failed) == RUN_PATCH_FAILED_BYTES, "run.patch.failed is 16 bytes");
_Static_assert(offsetof(run_patch_failed, reason) == 9, "run.patch.failed.reason at 9");
_Static_assert(sizeof(run_publish_wanted) == RUN_PUBLISH_WANTED_BYTES, "run.publish.wanted is 128 bytes");
_Static_assert(offsetof(run_publish_wanted, title_bytes) == 120, "run.publish.wanted.title_bytes at 120");
_Static_assert(sizeof(run_published) == RUN_PUBLISHED_BYTES, "run.published is 56 bytes");
_Static_assert(offsetof(run_published, head) == 16, "run.published.head at 16");
_Static_assert(sizeof(run_publish_failed) == RUN_PUBLISH_FAILED_BYTES, "run.publish.failed is 16 bytes");
_Static_assert(offsetof(run_publish_failed, reason) == 9, "run.publish.failed.reason at 9");
_Static_assert(sizeof(run_pull_seen) == RUN_PULL_SEEN_BYTES, "run.pull.seen is 24 bytes");
_Static_assert(offsetof(run_pull_seen, state) == 20, "run.pull.seen.state at 20");
_Static_assert(sizeof(run_pull_merge) == RUN_PULL_MERGE_BYTES, "run.pull.merge is 16 bytes");
_Static_assert(offsetof(run_pull_merge, merge) == 12, "run.pull.merge.merge at 12");
_Static_assert(sizeof(run_report_read) == RUN_REPORT_READ_BYTES, "run.report.read is 16 bytes");
_Static_assert(offsetof(run_report_read, met) == 8, "run.report.read.met at 8");
_Static_assert(sizeof(run_patch_check) == RUN_PATCH_CHECK_BYTES, "run.patch.check is 80 bytes");
_Static_assert(offsetof(run_patch_check, report) == 48, "run.patch.check.report at 48");
_Static_assert(sizeof(run_publish_found) == RUN_PUBLISH_FOUND_BYTES, "run.publish.found is 56 bytes");
_Static_assert(offsetof(run_publish_found, head) == 16, "run.publish.found.head at 16");

extern const ev_entry run_patch_ready_entry;
extern const ev_entry run_patch_failed_entry;
extern const ev_entry run_publish_wanted_entry;
extern const ev_entry run_published_entry;
extern const ev_entry run_publish_failed_entry;
extern const ev_entry run_pull_seen_entry;
extern const ev_entry run_pull_merge_entry;
extern const ev_entry run_report_read_entry;
extern const ev_entry run_patch_check_entry;
extern const ev_entry run_publish_found_entry;

#endif
