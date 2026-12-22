#ifndef SYSTEMS_FACTORY_WORK_RUN_PAGE_ROWS_PAGE_ROWS_H
#define SYSTEMS_FACTORY_WORK_RUN_PAGE_ROWS_PAGE_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PAGE_ROWS_WIDTH_MIN = 24, PAGE_ROWS_LINES_MAX = 6, PAGE_ROWS_OURS = '#', PAGE_ROWS_THEIRS = ' ' };

typedef struct page_ask {
    uint32_t part;
    uint32_t width;
    uint32_t bytes;
    uint32_t rows;
} page_ask;

typedef struct page_got {
    uint32_t parts;
    uint32_t rows;
    uint32_t marked;
    uint32_t lines[PAGE_ROWS_LINES_MAX];
} page_got;

typedef struct page_rows {
    core_buf_t *into;
    const page_ask *ask;
    page_got got;
    uint32_t part;
    uint32_t rows;
    uint32_t bytes;
    uint32_t used;
    char mark;
} page_rows;

bool page_rows_telling(core_str_t text);
bool page_rows_ask_ok(const page_ask *ask);
void page_rows_put(page_rows *pen, char mark, core_str_t text);
void page_rows_quote(page_rows *pen, char mark, core_str_t text);
void page_rows_mark(page_rows *pen, uint32_t line);
page_got page_rows_end(const page_rows *pen);

#endif
