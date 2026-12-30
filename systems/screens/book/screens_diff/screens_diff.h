#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_DIFF_SCREENS_DIFF_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_DIFF_SCREENS_DIFF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"
#include "lib/view/screendoc/screendoc.h"

typedef bool (*screens_diff_standard_fn)(uint8_t kind, core_str_t name, core_str_t *text);

typedef struct screens_diff_ask {
    const screenbook_book *book;
    const screendoc_rules *rules;
    screens_diff_standard_fn standard;
    core_str_t before;
    core_str_t after;
    uint8_t kind;
    uint8_t reserved[7];
} screens_diff_ask;

__attribute__((warn_unused_result)) const screendiff *screens_diff_read(const screens_diff_ask *ask, core_arena_t *arena);

#endif
