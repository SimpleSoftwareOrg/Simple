#ifndef LIB_FMT_RESULTSAY_SRC_RESULTSAY_INTERNAL_H
#define LIB_FMT_RESULTSAY_SRC_RESULTSAY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/resultsay/resultsay.h"

enum {
    RESULTSAY_LEFT_ERRORS = 0,
    RESULTSAY_LEFT_RED,
    RESULTSAY_LEFT_GREEN,
    RESULTSAY_LEFT_FILES,
    RESULTSAY_LEFT_RUNNING,
    RESULTSAY_LEFT_LINES,
    RESULTSAY_LEFT_KINDS
};

enum {
    RESULTSAY_ERRORS_END = 1500,
    RESULTSAY_REDS_END = 2700,
    RESULTSAY_BEFORE_END = 2740,
    RESULTSAY_FILES_END = 3060,
    RESULTSAY_MOVE_END = 3090,
    RESULTSAY_GREENS_END = 3400,
    RESULTSAY_RUNNING_END = 3600,
    RESULTSAY_COVER_END = 3901
};

typedef struct resultsay_page {
    core_buf_t *into;
    size_t begin;
    size_t block;
    size_t line;
    size_t limit;
    uint64_t cuts;
    uint64_t left[RESULTSAY_LEFT_KINDS];
    bool cut;
    bool over;
} resultsay_page;

void resultsay_block_begin(resultsay_page *page, size_t limit);

void resultsay_put(resultsay_page *page, core_str_t text);

void resultsay_put_word(resultsay_page *page, const char *word);

void resultsay_put_number(resultsay_page *page, uint64_t number);

void resultsay_line_end(resultsay_page *page);

__attribute__((warn_unused_result)) bool resultsay_block_end(resultsay_page *page);

void resultsay_put_place(resultsay_page *page, const testrows_row *row);

void resultsay_put_errors(resultsay_page *page, resultsay_list list);

void resultsay_put_tests(resultsay_page *page, resultsay_list list, size_t kind, size_t limit);

#endif
