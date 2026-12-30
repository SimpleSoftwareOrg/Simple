#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_RULES_DISK_RULES_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_RULES_DISK_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum {
    DISK_PLACE_OTHER = 0,
    DISK_PLACE_WORK = 1,
    DISK_PLACE_RUNS = 2,
    DISK_PLACE_CACHES = 3
} disk_place;

typedef enum {
    DISK_LABEL_UNKNOWN = 0,
    DISK_LABEL_GARBAGE = 1,
    DISK_LABEL_REBUILD = 2,
    DISK_LABEL_KEEP = 3
} disk_label;

typedef enum {
    DISK_REASON_NONE = 0,
    DISK_REASON_NOT_RUN_NUMBER = 1,
    DISK_REASON_NO_LEDGER_ROW = 2,
    DISK_REASON_OLDER_THAN_RUN = 3,
    DISK_REASON_AT_WORK = 4,
    DISK_REASON_DISCARDED = 5,
    DISK_REASON_PULL_MERGED = 6,
    DISK_REASON_PULL_NOT_MERGED = 7,
    DISK_REASON_NOT_PUBLISHED = 8,
    DISK_REASON_FAILED = 9,
    DISK_REASON_FACTORY_NEEDS = 10,
    DISK_REASON_MIRROR_ASIDE = 11,
    DISK_REASON_MIRROR_TOO_NEW = 12,
    DISK_REASON_MIRROR_NOT_WHOLE = 13,
    DISK_REASON_RUN_PREPARING = 14,
    DISK_REASON_REBUILDABLE = 15,
    DISK_REASON_NOT_WHOLE = 16,
    DISK_REASON_CHANGED = 17,
    DISK_REASON_COUNT = 18
} disk_reason;

typedef enum {
    DISK_STAGE_NONE = 0,
    DISK_STAGE_AT_WORK = 1,
    DISK_STAGE_READY = 2,
    DISK_STAGE_PUBLISHED = 3,
    DISK_STAGE_DISCARDED = 4,
    DISK_STAGE_FAILED = 5
} disk_stage;

typedef struct disk_run {
    uint64_t run_id;
    int64_t asked_us;
    uint32_t pull;
    uint8_t pull_state;
    uint8_t stage;
} disk_run;

typedef struct disk_facts {
    core_str_t name;
    uint64_t bytes;
    uint64_t rebuild_bytes;
    int64_t newest_us;
    int64_t now_us;
    uint8_t place;
    bool whole;
    bool changed;
    bool mirror_whole;
    bool run_preparing;
} disk_facts;

typedef struct disk_verdict {
    uint64_t run_id;
    uint8_t label;
    uint8_t reason;
} disk_verdict;

__attribute__((warn_unused_result)) uint64_t disk_rules_run(const disk_facts *facts);
__attribute__((warn_unused_result)) disk_verdict disk_rules_judge(const disk_facts *facts, const disk_run *run);
__attribute__((warn_unused_result)) core_str_t disk_rules_words(uint8_t reason);

#endif
