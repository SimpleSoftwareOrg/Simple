#ifndef LIB_VIEW_PAGEBLOCKS_PAGEBLOCKS_H
#define LIB_VIEW_PAGEBLOCKS_PAGEBLOCKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/drawnsigns/drawnsigns.h"
#include "lib/view/face/face.h"
#include "lib/view/face/face_words.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/pageblocks/bound/pageblocks_bound.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe.h"

enum {
    PAGEBLOCKS_ARENA_BYTES = 1048576,
    PAGEBLOCKS_ANSWER_BYTES = BLOCKPAGE_TEXT_BYTES + 1024,
    PAGEBLOCKS_LINES_BYTES = BLOCKPAGE_TEXT_BYTES + 16384,
    PAGEBLOCKS_KEPT_BYTES = 98304,
    PAGEBLOCKS_TEXT_BYTES = 16384,
    PAGEBLOCKS_OPEN = 12,
    PAGEBLOCKS_VALUES_MAX = 1000,
    PAGEBLOCKS_LINKS = 8,
    PAGEBLOCKS_NEXT = 4,
    PAGEBLOCKS_ASKED_BYTES = 2048,
    PAGEBLOCKS_SOURCES = BLOCKPAGE_BLOCKS * SCREENBLOCK_SOURCES,
    PAGEBLOCKS_NOTES = 12,
    PAGEBLOCKS_ENTRIES = 24,
    PAGEBLOCKS_ANEW = 2,
    PAGEBLOCKS_SOURCE_MS = 1000,
    PAGEBLOCKS_MARK_BYTES = 32,
    PAGEBLOCKS_HOLDS_BYTES = 256,
    PAGEBLOCKS_SAID_BYTES = 114688,
    PAGEBLOCKS_WORDS_BYTES = 1024,
    PAGEBLOCKS_PAGE_WORDS = 2,
    PAGEBLOCKS_PLAIN_BYTES = 1536,
    PAGEBLOCKS_MASKED_BYTES = 4096,
    PAGEBLOCKS_WHOLE_BYTES = 8192,
    PAGEBLOCKS_ROOM_BYTES = 196608,
    PAGEBLOCKS_NOW_BYTES = 40
};

_Static_assert(PAGEBLOCKS_WHOLE_BYTES == SCREENFRAME_ROOM_TEXT, "whole text fits a page string");
_Static_assert(PAGEBLOCKS_ANSWER_BYTES > BLOCKPAGE_TEXT_BYTES, "answer buffer holds a full page text and its closing byte");
_Static_assert(PAGEBLOCKS_LINES_BYTES >= PAGEBLOCKS_ANSWER_BYTES + 1024, "lines buffer holds the header line and a full drawn page");

typedef struct pageblocks_ask {
    const may_asking *asking;
    core_str_t address;
    core_str_t from;
    core_str_t holds;
    int64_t now_utc;
    uint32_t wide;
    bool charts;
    bool late;
    uint8_t reserved[2];
    uint64_t live;
} pageblocks_ask;

typedef struct pageblocks_moment {
    uint64_t store;
    uint64_t now_ms;
    int64_t now_s;
    may_person person;
} pageblocks_moment;

typedef struct pageblocks_block {
    const pageblocks_bound *bound;
    const pageblocks_words *words;
    core_str_t key;
    core_str_t title;
    core_str_t foot;
    core_str_t line;
    core_str_t open;
    core_str_t leads[2];
    pageblocks_value values[PAGEBLOCKS_SETTINGS];
    uint32_t value_count;
    bool folded;
    uint8_t mark;
    bool self_titled;
    uint8_t quiet;
    bool counts;
    bool card;
    bool beside;
    bool aside;
    bool broad;
    uint8_t reserved[3];
} pageblocks_block;

typedef struct pageblocks_plan {
    blockpage_page page;
    pageblocks_block blocks[BLOCKPAGE_BLOCKS];
    pageblocks_value values[SCREENDOC_PARAMETERS_MAX];
    core_str_t thing;
    core_str_t over;
    pageaddress address;
    core_arena_t *room;
    core_arena_t *scratch;
    core_str_t next[PAGEBLOCKS_NEXT];
    uint32_t block_count;
    uint32_t value_count;
    uint32_t next_count;
    uint8_t reserved[4];
} pageblocks_plan;

typedef struct pageblocks_source {
    const face_look *look;
    const json_value_t *arguments;
    core_str_t only;
    core_str_t after;
    uint32_t rows;
    uint32_t classes_left_out;
} pageblocks_source;

typedef struct pageblocks_answer {
    unsigned char *place;
    uint32_t capacity;
    uint32_t bytes;
    uint32_t before;
    bool gone;
    uint8_t reserved[3];
} pageblocks_answer;

typedef enum { PAGEBLOCKS_NO_PAGE = 0, PAGEBLOCKS_PAGE } pageblocks_found;

typedef enum { PAGEBLOCKS_FAILED = 0, PAGEBLOCKS_DENIED, PAGEBLOCKS_READ, PAGEBLOCKS_LATER } pageblocks_state;

typedef enum { PAGEBLOCKS_MORE = 0, PAGEBLOCKS_DONE, PAGEBLOCKS_BROKEN, PAGEBLOCKS_WAITS } pageblocks_turn;

typedef struct pageblocks_rules {
    const pageaddress_row *addresses;
    const screendoc_rules *documents;
    const may_needs *needs;
    const screenblock_need *classes;
    const char *const *class_words;
    const screenframe_letters *letters;
    const drawnsigns_bundle *drawn;
    int32_t base_offset_s;
    uint16_t address_count;
    uint16_t viewer_classes;
} pageblocks_rules;

typedef struct pageblocks_asks_ops {
    bool (*now)(void *context, const pageblocks_ask *ask, pageblocks_moment *moment);
    pageblocks_found (*plan)(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan);
    pageblocks_state (*read)(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer);
    bool (*opened)(void *context, const pageblocks_ask *ask, const pageblocks_source *source);
    bool (*leads)(void *context, const pageblocks_ask *ask, const pageaddress_row *page);
    bool (*late)(void *context);
} pageblocks_asks_ops;

typedef struct pageblocks_asks {
    void *context;
    const pageblocks_asks_ops *ops;
    const pageblocks_rules *rules;
} pageblocks_asks;

typedef struct pageblocks_slot {
    core_str_t after;
    uint64_t since_ms;
    uint32_t from;
    uint32_t bytes;
    uint32_t before;
    uint32_t rest;
    uint8_t state;
    uint8_t phase;
    bool denied;
    bool cut;
    bool gone;
    bool part_only;
    bool ends;
    bool words_cut;
    bool words_changed;
    uint8_t batch;
    bool left_out;
    uint8_t reserved;
    uint8_t handed_bytes[PAGEBLOCKS_HANDED];
    char handed[PAGEBLOCKS_HANDED][SCREENDOC_ARGUMENT_BYTES];
} pageblocks_slot;

typedef struct pageblocks_own {
    pageblocks_ask ask;
    pageblocks_asks asks;
    may_asking asking;
    pageblocks_moment moment;
    uint32_t anew;
    uint32_t opened_count;
    uint8_t opened[PAGEBLOCKS_SOURCES][PAGEBLOCKS_MARK_BYTES];
    char address[BLOCKPAGE_ADDRESS_BYTES + 2];
    char from[BLOCKPAGE_ADDRESS_BYTES + 2];
    char holds[PAGEBLOCKS_HOLDS_BYTES];
} pageblocks_own;

typedef struct pageblocks {
    pageblocks_own own;
    pageblocks_plan plan;
    pageaddress address;
    uint64_t pages_asked[PAGEBLOCKS_PAGE_WORDS];
    uint64_t pages_open[PAGEBLOCKS_PAGE_WORDS];
    core_arena_t arena;
    unsigned char *bytes;
    size_t capacity;
    pageblocks_slot slots[PAGEBLOCKS_SOURCES];
    blockpage_entry entries[PAGEBLOCKS_ENTRIES];
    blockpage_note notes[PAGEBLOCKS_NOTES + 1];
    blockpage_link links[PAGEBLOCKS_LINKS];
    pageblocks_words block_words[PAGEBLOCKS_SOURCES];
    core_arena_t room_left;
    core_buf_t said_text;
    blockpage page;
    uint32_t ends[SCREENDOC_ROWS_MAX];
    uint32_t classes_left_out;
    uint32_t slot_bytes;
    uint32_t unread;
    uint32_t turn;
    uint32_t next;
    uint32_t answered;
    pageblocks_answer held;
    face_words told;
    uint8_t held_state;
    uint8_t phase;
    bool found;
    bool drawn;
    bool signs_lost;
    bool waits;
    uint32_t writing;
    uint32_t drawn_used;
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char answer[PAGEBLOCKS_ANSWER_BYTES];
    unsigned char kept[PAGEBLOCKS_KEPT_BYTES];
    char asked[PAGEBLOCKS_ASKED_BYTES];
    char other[PAGEBLOCKS_ASKED_BYTES];
    char words[PAGEBLOCKS_WORDS_BYTES];
    char plain[PAGEBLOCKS_PLAIN_BYTES];
    char masked[PAGEBLOCKS_MASKED_BYTES];
    char whole_clean[PAGEBLOCKS_WHOLE_BYTES + 1];
    char whole_plain[PAGEBLOCKS_WHOLE_BYTES + 1];
    char missing[BLOCKPAGE_WORDS_BYTES];
    char said[PAGEBLOCKS_SAID_BYTES];
    char today[PAGEBLOCKS_NOW_BYTES];
    char now[PAGEBLOCKS_NOW_BYTES];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char room[PAGEBLOCKS_ROOM_BYTES];
} pageblocks;

__attribute__((warn_unused_result)) bool pageblocks_open(pageblocks *look, void *bytes, size_t capacity);
__attribute__((warn_unused_result)) bool pageblocks_begin(pageblocks *look, const pageblocks_ask *ask, const pageblocks_asks *asks);
__attribute__((warn_unused_result)) pageblocks_turn pageblocks_step(pageblocks *look, core_buf_t *lines);
void pageblocks_drop(pageblocks *look);

#endif
