#ifndef SYSTEMS_FACTORY_WORK_RUN_ISSUES_ISSUES_H
#define SYSTEMS_FACTORY_WORK_RUN_ISSUES_ISSUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { ISSUES_ROWS_MAX = 40, ISSUES_TITLE_MAX = 120, ISSUES_NUMBER_MAX = 99999999, ISSUES_DIGITS_MAX = 8 };

enum { ISSUES_TEXT_MAX = 8192, ISSUES_ROW_MAX = ISSUES_DIGITS_MAX + ISSUES_TITLE_MAX + 2 };

typedef struct issues_row {
    core_str_t title;
    uint32_t number;
    uint32_t reserved;
} issues_row;

typedef struct issues_list {
    uint32_t count;
    uint32_t text_bytes;
    char text[ISSUES_TEXT_MAX];
} issues_list;

_Static_assert(ISSUES_ROWS_MAX * ISSUES_ROW_MAX <= ISSUES_TEXT_MAX, "forty full rows fit the text");

void issues_read(const unsigned char *bytes, size_t len, issues_list *list);
size_t issues_next(core_str_t text, size_t from, issues_row *row);
core_str_t issues_title(core_str_t text, uint32_t issue);

#endif
