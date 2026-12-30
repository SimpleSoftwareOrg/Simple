#ifndef LIB_MOD_EXPLORE_EXPLOREPLAN_TESTS_EXPLOREPLAN_STORY_H
#define LIB_MOD_EXPLORE_EXPLOREPLAN_TESTS_EXPLOREPLAN_STORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/explore/exploreplan/exploreplan.h"

enum {
    EXPLOREPLAN_STORY_LINE = 512,
    EXPLOREPLAN_STORY_ENTRIES = 8,
    EXPLOREPLAN_STORY_BYTES = 512
};

typedef struct exploreplan_story_record {
    uint64_t number;
    const ev_entry *entry;
    uint32_t length;
    uint16_t slot;
    unsigned char bytes[EXPLOREPLAN_STORY_BYTES];
} exploreplan_story_record;

__attribute__((warn_unused_result)) size_t exploreplan_story_repeats(core_str_t line, core_str_t *block);
__attribute__((warn_unused_result)) bool exploreplan_story_expand(core_str_t block, size_t place, char room[EXPLOREPLAN_STORY_LINE], core_str_t *line);
__attribute__((warn_unused_result)) bool exploreplan_story_read(core_str_t line, exploreplan_story_record *record);

#endif
