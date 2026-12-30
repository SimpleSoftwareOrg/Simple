#ifndef LIB_VIEW_SCREENDIFF_SCREENDIFF_H
#define LIB_VIEW_SCREENDIFF_SCREENDIFF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SCREENDIFF_LINES = 20, SCREENDIFF_LINE_BYTES = 360, SCREENDIFF_NAME_BYTES = 24, SCREENDIFF_ENTRIES = 12 };

typedef enum { SCREENDIFF_SAME = 0, SCREENDIFF_CHANGED, SCREENDIFF_MOVED, SCREENDIFF_ADDED } screendiff_sort;

typedef enum { SCREENDIFF_OF_PAGE = 0, SCREENDIFF_OF_BLOCK, SCREENDIFF_OF_SETTING, SCREENDIFF_OF_DEED } screendiff_kind;

typedef struct screendiff_name {
    core_str_t name;
    core_str_t key;
    screendiff_kind kind;
    uint8_t reserved[4];
} screendiff_name;

typedef core_str_t (*screendiff_title_fn)(void *context, const screendiff_name *wanted);

typedef struct screendiff_ask {
    core_str_t before;
    core_str_t after;
    screendiff_title_fn title;
    void *context;
    bool page;
    uint8_t reserved[7];
} screendiff_ask;

typedef struct screendiff_line {
    uint16_t bytes;
    uint16_t name_bytes;
    char words[SCREENDIFF_LINE_BYTES];
    char name[SCREENDIFF_NAME_BYTES];
} screendiff_line;

typedef struct screendiff {
    uint32_t count;
    uint32_t weighty;
    uint32_t in_menu;
    uint8_t entries[SCREENDIFF_ENTRIES];
    uint8_t menu;
    bool page;
    uint8_t reserved[2];
    screendiff_line lines[SCREENDIFF_LINES];
} screendiff;

__attribute__((warn_unused_result)) bool screendiff_read(const screendiff_ask *ask, core_arena_t *scratch, screendiff *found);
__attribute__((warn_unused_result)) uint32_t screendiff_shown(const screendiff *found);
__attribute__((warn_unused_result)) core_str_t screendiff_words(const screendiff *found, uint32_t index);
void screendiff_more(const screendiff *found, uint32_t shown, core_buf_t *out);
void screendiff_tell(const screendiff *found, core_buf_t *out);

#endif
