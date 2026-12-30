#ifndef SYSTEMS_FACTORY_WORK_RUN_LISTING_LISTING_H
#define SYSTEMS_FACTORY_WORK_RUN_LISTING_LISTING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { LISTING_ROWS_MAX = 40, LISTING_TITLE_MAX = 120, LISTING_NUMBER_MAX = 99999999, LISTING_DIGITS_MAX = 8 };

enum { LISTING_TEXT_MAX = 8192, LISTING_ROW_MAX = LISTING_DIGITS_MAX + LISTING_TITLE_MAX + 2 };

typedef struct listing_row {
    core_str_t title;
    uint32_t number;
    uint32_t reserved;
} listing_row;

typedef struct listing_list {
    uint32_t count;
    uint32_t text_bytes;
    char text[LISTING_TEXT_MAX];
} listing_list;

_Static_assert(LISTING_ROWS_MAX * LISTING_ROW_MAX <= LISTING_TEXT_MAX, "forty full rows fit the text");

void listing_read(const unsigned char *bytes, size_t len, listing_list *list);
__attribute__((warn_unused_result)) size_t listing_next(core_str_t text, size_t from, listing_row *row);
__attribute__((warn_unused_result)) core_str_t listing_title(core_str_t text, uint32_t issue);

#endif
