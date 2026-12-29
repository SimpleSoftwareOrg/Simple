#ifndef LIB_DS_FILLRULE_TESTS_FILLRULE_KIT_H
#define LIB_DS_FILLRULE_TESTS_FILLRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/fillrule/fillrule.h"

enum { FILLRULE_KIT_START_S = 1000000, FILLRULE_KIT_FLOOR_MB = 50000 };

static const uint64_t FILLRULE_KIT_MB = 1000000;
static const uint64_t FILLRULE_KIT_SIZE = 1000000000000;

typedef struct fillrule_kit_step {
    uint32_t second;
    uint32_t free_mb;
    uint32_t less_bytes;
    uint32_t full_after_s;
    fillrule_verdict verdict;
} fillrule_kit_step;

typedef struct fillrule_kit_line {
    uint32_t from_s;
    uint32_t until_s;
    uint32_t apart_s;
    uint32_t free_mb;
    uint32_t loss_mb_per_s;
} fillrule_kit_line;

typedef struct fillrule_kit_misses {
    uint32_t verdicts;
    uint32_t times;
} fillrule_kit_misses;

__attribute__((warn_unused_result)) fillrule_answer fillrule_kit_look(fillrule *disk, uint64_t second, uint64_t free);
__attribute__((warn_unused_result)) uint32_t fillrule_kit_walk(fillrule *disk, const fillrule_kit_step *steps, uint32_t count);
__attribute__((warn_unused_result)) fillrule_kit_misses fillrule_kit_follow(fillrule *disk, const fillrule_kit_line *line, fillrule_verdict verdict,
                                                                            uint64_t full_after_s);
__attribute__((warn_unused_result)) bool fillrule_kit_warned(fillrule *disk);
__attribute__((warn_unused_result)) bool fillrule_kit_fast(fillrule *disk);

#endif
