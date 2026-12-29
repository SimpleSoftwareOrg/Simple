#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONTH_SRC_VIEW_MONTH_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONTH_SRC_VIEW_MONTH_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { VIEW_MONTH_WORDS_BYTES = 160, VIEW_MONTH_NEWEST_NOTES = 3, VIEW_MONTH_SHORT_WEEKDAY = 3 };
enum { VIEW_MONTH_NIGHTS_SINGLE = 12, VIEW_MONTH_COSTS_SINGLE = 12, VIEW_MONTH_BELOW_SINGLE = 4 };

enum {
    VIEW_MONTH_SHAPE_ROOT = 1,
    VIEW_MONTH_SHAPE_GOOD,
    VIEW_MONTH_SHAPE_LEAD,
    VIEW_MONTH_SHAPE_WAIT,
    VIEW_MONTH_SHAPE_ROW,
    VIEW_MONTH_SHAPE_LAST,
    VIEW_MONTH_SHAPE_NOTE,
    VIEW_MONTH_SHAPE_NIGHT,
    VIEW_MONTH_SHAPE_OPEN,
    VIEW_MONTH_SHAPE_LINE,
    VIEW_MONTH_SHAPE_TOTAL,
    VIEW_MONTH_SHAPE_BELOW,
    VIEW_MONTH_SHAPE_SIDE,
    VIEW_MONTH_SHAPE_WARN,
    VIEW_MONTH_SHAPE_NONE,
    VIEW_MONTH_SHAPE_COSTS,
    VIEW_MONTH_SHAPE_EXTRA,
    VIEW_MONTH_SHAPE_SHORT,
    VIEW_MONTH_SHAPE_MISSING,
    VIEW_MONTH_SHAPE_APART,
    VIEW_MONTH_SHAPE_GAP,
    VIEW_MONTH_SHAPE_UNDER,
    VIEW_MONTH_SHAPE_ABOUT,
    VIEW_MONTH_SHAPE_SAID
};

enum {
    VIEW_MONTH_KEY_ID = 1,
    VIEW_MONTH_KEY_MONTH_WORDS,
    VIEW_MONTH_KEY_AMOUNT,
    VIEW_MONTH_KEY_TEXT,
    VIEW_MONTH_KEY_NAME,
    VIEW_MONTH_KEY_DAY,
    VIEW_MONTH_KEY_EVENT,
    VIEW_MONTH_KEY_HOW,
    VIEW_MONTH_KEY_TO
};

typedef struct view_month_line {
    core_buf_t out;
    char place[VIEW_MONTH_WORDS_BYTES];
} view_month_line;

typedef struct view_month_amounts {
    const costs_month *month;
    uint32_t count;
    bool below;
    uint8_t chosen[COSTS_LINES_CAP];
} view_month_amounts;

typedef struct view_month_fold {
    int64_t cents;
    uint32_t count;
    uint32_t unknown;
} view_month_fold;

__attribute__((warn_unused_result)) uint64_t view_month_folded(const view_month_amounts *amounts, uint32_t single);
void view_month_sum_fold(const view_month_amounts *amounts, uint64_t folded, view_month_fold *fold);
void view_month_put_fold(rows *builder, const view_month_fold *fold, bool below);

void view_month_open(view_month_line *line);
void view_month_say(view_month_line *line, const char *words);
void view_month_money(view_month_line *line, int64_t cents);
void view_month_count(view_month_line *line, uint64_t count, const char *one, const char *many);
void view_month_put_row_words(rows *builder, uint8_t shape, const char *words);
__attribute__((warn_unused_result)) const char *view_month_month_name(int32_t first);
void view_month_put(rows *builder, uint8_t key, const view_month_line *line);
void view_month_put_words(rows *builder, uint8_t key, const char *words);
void view_month_put_money(rows *builder, uint8_t key, const char *before, int64_t cents);
void view_month_put_short_day(view_month_line *line, int32_t day);
void view_month_say_long_day(view_month_line *line, int32_t day);
__attribute__((warn_unused_result)) uint32_t view_month_nights(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_rows(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_belows(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_unknown_month_rows(const costs_month *month);
__attribute__((warn_unused_result)) bool view_month_missing(const costs_month *month);
__attribute__((warn_unused_result)) bool view_month_empty(const costs_month *month);
__attribute__((warn_unused_result)) bool view_month_so_far(const costs_month *month);
__attribute__((warn_unused_result)) int64_t view_month_negated(int64_t cents);
__attribute__((warn_unused_result)) core_str_t view_month_line_name(const costs_book *book, uint32_t line);
void view_month_put_line_name(rows *builder, const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) uint8_t view_month_line_result(const costs_book *book, uint32_t line);

void view_month_fill_month(rows *builder, int32_t first);
void view_month_fill_sides(rows *builder, const view_month_sheet_read *read);
void view_month_fill_leading(rows *builder, const view_month_sheet_read *read);
void view_month_fill_last(rows *builder, const view_month_sheet_read *read);
void view_month_fill_rows(rows *builder, const view_month_sheet_read *read);
void view_month_fill_notes(rows *builder, const view_month_sheet_read *read);
void view_month_fill_nights(rows *builder, const view_month_sheet_read *read);
void view_month_fill_lines(rows *builder, const view_month_sheet_read *read);
void view_month_fill_below(rows *builder, const view_month_sheet_read *read);

#endif
