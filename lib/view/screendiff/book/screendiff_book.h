#ifndef LIB_VIEW_SCREENDIFF_BOOK_SCREENDIFF_BOOK_H
#define LIB_VIEW_SCREENDIFF_BOOK_SCREENDIFF_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"
#include "lib/view/screendoc/screendoc.h"

typedef bool (*screendiff_book_standard_fn)(uint8_t kind, core_str_t name, core_str_t *text);

typedef struct screendiff_book_ask {
    const screenbook_book *book;
    const screendoc_rules *rules;
    screendiff_book_standard_fn standard;
    core_str_t before;
    core_str_t after;
    uint8_t kind;
    uint8_t reserved[7];
} screendiff_book_ask;

__attribute__((warn_unused_result)) const screendiff *screendiff_book_read(const screendiff_book_ask *ask, core_arena_t *arena);

#endif
