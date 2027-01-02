#ifndef LIB_VIEW_SCREENFILE_SCREENFILE_H
#define LIB_VIEW_SCREENFILE_SCREENFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/face/face.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/pageblocks/bound/pageblocks_bound.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/screendoc/screendoc.h"

enum {
    SCREENFILE_TEXT_BYTES = SCREENDOC_BYTES_MAX,
    SCREENFILE_SCRATCH_BYTES = 393216,
    SCREENFILE_WHY_BYTES = 1024,
    SCREENFILE_NAME_BYTES = 24,
    SCREENFILE_ENTRIES = 12,
    SCREENFILE_VALUES = 8,
    SCREENFILE_MENU_PLACES = 1000
};

enum { SCREENFILE_WIDE = 0, SCREENFILE_NARROW = 1, SCREENFILE_PRESSED = 2 };
enum {
    SCREENFILE_WHEN_ALWAYS = 0,
    SCREENFILE_WHEN_WIDE = 1,
    SCREENFILE_WHEN_NARROW = 2,
    SCREENFILE_WHEN_BROAD = 3,
    SCREENFILE_WHEN_NOT_BROAD = 4
};

typedef enum { SCREENFILE_OWN = 0, SCREENFILE_FULL, SCREENFILE_HALF, SCREENFILE_THIRD, SCREENFILE_BROAD } screenfile_width;

typedef struct screenfile_join {
    const char *read;
    const rows_table *table;
    rows_fill_fn fill;
} screenfile_join;

typedef struct screenfile_program {
    const face_look *const *looks;
    const screenfile_join *joins;
    const may_areas *areas;
    const screendoc_rules *documents;
    const screenblock_rights *rights;
    size_t look_count;
    size_t join_count;
} screenfile_program;

typedef struct screenfile_desk {
    const screenfile_program *program;
    core_arena_t *room;
    core_arena_t *scratch;
    core_buf_t *why;
    bool keeps;
    uint8_t reserved[7];
} screenfile_desk;

typedef struct screenfile_ask {
    core_str_t name;
    core_str_t text;
    uint32_t form;
    uint32_t number;
} screenfile_ask;

typedef enum { SCREENFILE_ELSE = 0, SCREENFILE_VIEWER, SCREENFILE_CLOSED, SCREENFILE_TONIGHT, SCREENFILE_SETTING } screenfile_when;

typedef struct screenfile_calm {
    const char *text;
    const char *setting;
    const char *value;
    uint8_t when;
    uint8_t reserved[7];
} screenfile_calm;

typedef struct screenfile_calms {
    const screenfile_calm *cases;
    uint32_t count;
    uint8_t reserved[4];
} screenfile_calms;

typedef struct screenfile_now {
    const pageblocks_value *values;
    uint32_t value_count;
    bool viewer;
    bool closed;
    bool tonight;
    uint8_t reserved;
} screenfile_now;

typedef struct screenfile_block {
    screenblock_row row;
    screenblock_drawn drawn;
    pageblocks_part part;
    pageblocks_bound bound;
    pageblocks_words words[SCREENBLOCK_SOURCES];
    screenfile_calms calms[SCREENBLOCK_SOURCES];
    bool has_narrow;
    bool has_pressed;
    bool counts;
    uint8_t reserved[5];
} screenfile_block;

typedef struct screenfile_glance {
    const face_look *looks[SCREENBLOCK_SOURCES];
    screenblock_need need;
    uint8_t look_count;
    bool extra[SCREENBLOCK_SOURCES];
    bool beside;
    bool aside;
    bool broad;
    uint8_t reserved[5];
} screenfile_glance;

typedef struct screenfile_value {
    const char *key;
    const char *value;
} screenfile_value;

typedef struct screenfile_entry {
    const char *block;
    const char *title;
    screenfile_value values[SCREENFILE_VALUES];
    uint32_t value_count;
    uint8_t width;
    bool self_titled;
    bool counts;
    uint8_t when;
} screenfile_entry;

typedef struct screenfile_page {
    pageaddress_row address;
    const char *icon;
    const char *short_title;
    const char *menu_with;
    screenblock_need need;
    uint16_t menu_place;
    uint16_t menu_with_place;
    uint32_t entry_count;
    screenfile_entry entries[SCREENFILE_ENTRIES];
} screenfile_page;

__attribute__((warn_unused_result)) const screenfile_block *screenfile_block_read(const screenfile_desk *desk, const screenfile_ask *ask);
__attribute__((warn_unused_result)) bool screenfile_block_check(const screenfile_desk *desk, const screenfile_ask *ask);
__attribute__((warn_unused_result)) const screenfile_page *screenfile_page_read(const screenfile_desk *desk, const screenfile_ask *ask);
__attribute__((warn_unused_result)) bool screenfile_glance_at(const screenfile_desk *desk, const screenfile_ask *ask, screenfile_glance *glance);
__attribute__((warn_unused_result)) const pageblocks_words *screenfile_words_now(const screenfile_block *block, const screenfile_now *now,
                                                                                 core_arena_t *room);

#endif
