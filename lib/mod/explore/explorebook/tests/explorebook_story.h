#ifndef LIB_MOD_EXPLORE_EXPLOREBOOK_TESTS_EXPLOREBOOK_STORY_H
#define LIB_MOD_EXPLORE_EXPLOREBOOK_TESTS_EXPLOREBOOK_STORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/explore/explorebook/explorebook.h"

enum {
    EXPLOREBOOK_STORY_LINE = 512,
    EXPLOREBOOK_STORY_ENTRIES = 15,
    EXPLOREBOOK_STORY_BYTES = EXPLORE_JUDGED_BYTES + EXPLORE_JUDGED_MOST * EXPLORE_JUDGED_ROW_BYTES
};

typedef struct explorebook_story_record {
    uint64_t number;
    const ev_entry *entry;
    uint32_t length;
    uint16_t slot;
    unsigned char bytes[EXPLOREBOOK_STORY_BYTES];
} explorebook_story_record;

__attribute__((warn_unused_result)) size_t explorebook_story_repeats(core_str_t line, core_str_t *block);
__attribute__((warn_unused_result)) bool explorebook_story_expand(core_str_t block, size_t place, char room[EXPLOREBOOK_STORY_LINE], core_str_t *line);
__attribute__((warn_unused_result)) bool explorebook_story_read(core_str_t line, explorebook_story_record *record);
__attribute__((warn_unused_result)) const ev_field *explorebook_story_field(const ev_entry *entry, const char *name);

#endif
