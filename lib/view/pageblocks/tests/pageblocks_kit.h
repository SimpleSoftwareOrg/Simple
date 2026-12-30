#ifndef LIB_VIEW_PAGEBLOCKS_TESTS_PAGEBLOCKS_KIT_H
#define LIB_VIEW_PAGEBLOCKS_TESTS_PAGEBLOCKS_KIT_H

#include "lib/view/pageblocks/pageblocks.h"

enum { BLOCKS_LOANS = 0, BLOCKS_DAYS, BLOCKS_DUTY, BLOCKS_CASE, BLOCKS_READS };
enum { PART_NEXT = 0, PART_LOANS, PART_TEAM, PART_ALL, PART_CASE, PART_NIGHT, PART_WIDE, PART_GO, PART_BOTH, PART_SET, PART_GIVEN, PART_LINKS,
       PART_EXTRA, PART_CHART, PART_COUNT };
enum { BLOCKS_SHELVES = 1, BLOCKS_MONEY = 2, BLOCKS_READERS = 3, BLOCKS_AREAS = 3 };
enum { BLOCKS_STEPS_MAX = 200, BLOCKS_ASKED_BYTES = 128, BLOCKS_CLASS_ROWS = 9, BLOCKS_WAIT_MS = 10 };

typedef struct blocks_kit_read {
    const char *title;
    const char *hidden;
    const char *reader;
    const char *leads;
    uint32_t reader_repeat;
    uint32_t count;
    uint32_t rest;
    uint32_t readers;
    uint32_t days_lent;
    uint32_t calls;
    uint32_t later;
    uint32_t before;
    uint32_t title_repeat;
    int64_t day;
    pageblocks_state state;
    bool gone;
    bool torn;
    bool same_ids;
    bool careless;
    core_str_t after;
    core_str_t only;
    char asked[BLOCKS_ASKED_BYTES];
    char after_text[BLOCKS_ASKED_BYTES];
    char only_text[BLOCKS_ASKED_BYTES];
} blocks_kit_read;

typedef struct blocks_kit {
    pageblocks_ask ask;
    pageblocks_asks asks;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    blocks_kit_read reads[BLOCKS_READS];
    pageblocks_bound bounds[PART_COUNT];
    pageblocks_block blocks[BLOCKPAGE_BLOCKS + 1];
    pageblocks_value value;
    pageblocks_value second;
    blockpage_link links[PAGEBLOCKS_LINKS + 1];
    uint32_t link_count;
    core_str_t thing;
    core_buf_t lines;
    uint64_t store;
    uint64_t now_ms;
    uint64_t wait_ms;
    uint32_t waits;
    bool nobody;
    bool cut;
    uint8_t reserved[2];
    uint32_t block_count;
    uint32_t steps;
    uint32_t most_calls;
    uint32_t opened;
    uint32_t led;
    const char *closed;
    uint32_t late_after;
    uint32_t arena_most;
    uint32_t arena;
    bool opens;
    bool no_page;
    bool silent;
    bool measures;
} blocks_kit;

extern const char blocks_kit_mark[];
extern const screendoc_rules blocks_kit_documents;

__attribute__((warn_unused_result)) blocks_kit *blocks_kit_begin(void);
void blocks_kit_block(blocks_kit *kit, uint32_t part);
void blocks_kit_give(blocks_kit *kit, uint16_t area);
__attribute__((warn_unused_result)) pageblocks *blocks_kit_look(size_t capacity);
__attribute__((warn_unused_result)) pageblocks *blocks_kit_held(void);
__attribute__((warn_unused_result)) bool blocks_kit_clean(void);
__attribute__((warn_unused_result)) bool blocks_kit_start(blocks_kit *kit);
__attribute__((warn_unused_result)) pageblocks_turn blocks_kit_step(blocks_kit *kit);
__attribute__((warn_unused_result)) pageblocks_turn blocks_kit_run(blocks_kit *kit);
__attribute__((warn_unused_result)) const char *blocks_kit_lines(void);
__attribute__((warn_unused_result)) bool blocks_kit_says(const char *words);
__attribute__((warn_unused_result)) uint32_t blocks_kit_count(const char *words);
__attribute__((warn_unused_result)) bool blocks_kit_leaks(void);
__attribute__((warn_unused_result)) bool blocks_kit_sound(void);
__attribute__((warn_unused_result)) const pageblocks_part *blocks_kit_part(uint32_t part);

#endif
