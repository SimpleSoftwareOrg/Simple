#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONTH_SRC_VIEW_MONTH_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONTH_SRC_VIEW_MONTH_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_month/view_month_sheet.h"

enum { VIEW_MONTH_NEWEST = 3, VIEW_MONTH_PASSES = 2, VIEW_MONTH_NIGHTS_SINGLE = 12, VIEW_MONTH_COSTS_SINGLE = 12, VIEW_MONTH_BELOW_SINGLE = 4 };

enum {
    VIEW_MONTH_SHAPE_ROOT = 1,
    VIEW_MONTH_SHAPE_SIDE,
    VIEW_MONTH_SHAPE_UNFINISHED,
    VIEW_MONTH_SHAPE_NIGHT,
    VIEW_MONTH_SHAPE_EARLIER,
    VIEW_MONTH_SHAPE_LINE,
    VIEW_MONTH_SHAPE_MORE,
    VIEW_MONTH_SHAPE_BELOW,
    VIEW_MONTH_SHAPE_MORE_BELOW
};

enum {
    VIEW_MONTH_KEY_ID = 1,
    VIEW_MONTH_KEY_MONTH_DAY,
    VIEW_MONTH_KEY_BEGUN,
    VIEW_MONTH_KEY_SO_FAR,
    VIEW_MONTH_KEY_EMPTY,
    VIEW_MONTH_KEY_RECKONED,
    VIEW_MONTH_KEY_KNOWN,
    VIEW_MONTH_KEY_WHOLE,
    VIEW_MONTH_KEY_ESTIMATED,
    VIEW_MONTH_KEY_BEYOND,
    VIEW_MONTH_KEY_INCOME_WHOLE,
    VIEW_MONTH_KEY_GROSS,
    VIEW_MONTH_KEY_NET,
    VIEW_MONTH_KEY_TIPS,
    VIEW_MONTH_KEY_NIGHTS_COST,
    VIEW_MONTH_KEY_MONTH_COST,
    VIEW_MONTH_KEY_GOODS,
    VIEW_MONTH_KEY_LATER,
    VIEW_MONTH_KEY_LATER_BELOW,
    VIEW_MONTH_KEY_NIGHTS,
    VIEW_MONTH_KEY_INCOME_NIGHTS,
    VIEW_MONTH_KEY_INCOMPLETE,
    VIEW_MONTH_KEY_FURTHER,
    VIEW_MONTH_KEY_OPEN,
    VIEW_MONTH_KEY_OPEN_DAY,
    VIEW_MONTH_KEY_TO_COME,
    VIEW_MONTH_KEY_UNKNOWN,
    VIEW_MONTH_KEY_ABOUT,
    VIEW_MONTH_KEY_GOODS_WHOLE,
    VIEW_MONTH_KEY_SOLD,
    VIEW_MONTH_KEY_COVERED,
    VIEW_MONTH_KEY_NO_PRICE,
    VIEW_MONTH_KEY_NO_RECIPE,
    VIEW_MONTH_KEY_UNCOUNTED,
    VIEW_MONTH_KEY_TO,
    VIEW_MONTH_KEY_SIDE,
    VIEW_MONTH_KEY_NIGHT_DAY,
    VIEW_MONTH_KEY_WHY,
    VIEW_MONTH_KEY_MISSING,
    VIEW_MONTH_KEY_EVENTS,
    VIEW_MONTH_KEY_EVENT,
    VIEW_MONTH_KEY_SECOND_EVENT,
    VIEW_MONTH_KEY_COST,
    VIEW_MONTH_KEY_COSTS,
    VIEW_MONTH_KEY_FINAL,
    VIEW_MONTH_KEY_INCOME,
    VIEW_MONTH_KEY_WITH_VAT,
    VIEW_MONTH_KEY_NAME,
    VIEW_MONTH_KEY_CENTS,
    VIEW_MONTH_KEY_RESULT,
    VIEW_MONTH_KEY_SOURCE,
    VIEW_MONTH_KEY_LINES,
    VIEW_MONTH_KEY_TIPS_UNKNOWN,
    VIEW_MONTH_KEY_ONLY_TILL
};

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
    bool overflow;
} view_month_fold;

__attribute__((warn_unused_result)) uint64_t view_month_folded(const view_month_amounts *amounts, uint32_t single);
__attribute__((warn_unused_result)) bool view_month_stays(uint64_t folded, uint32_t place);
void view_month_sum_fold(const view_month_amounts *amounts, uint64_t folded, view_month_fold *fold);
void view_month_put_fold(rows *builder, const view_month_fold *fold, uint8_t shape);

void view_month_put_words(rows *builder, uint8_t key, const char *words);
void view_month_put_cents(rows *builder, uint8_t key, int64_t cents);
void view_month_put_known(rows *builder, uint8_t key, bool known, int64_t cents);
void view_month_put_switch(rows *builder, uint8_t key, bool holds);
void view_month_put_link(rows *builder, const char *thing, const char *own, size_t length);
void view_month_put_line_name(rows *builder, const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) uint8_t view_month_line_result(const costs_book *book, uint32_t line);

__attribute__((warn_unused_result)) uint32_t view_month_nights(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_rows(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_belows(const costs_month *month);
__attribute__((warn_unused_result)) uint32_t view_month_unknown_lines(const costs_month *month);
__attribute__((warn_unused_result)) bool view_month_empty(const costs_month *month);

void view_month_fill_month(rows *builder, const view_month_sheet_read *read);
void view_month_fill_goods(rows *builder, const costs_month *month);
void view_month_fill_sides(rows *builder, const view_month_sheet_read *read);
void view_month_fill_unfinished(rows *builder, const costs_month *month);
void view_month_fill_nights(rows *builder, const view_month_sheet_read *read);
void view_month_fill_lines(rows *builder, const view_month_sheet_read *read);
void view_month_fill_below(rows *builder, const view_month_sheet_read *read);

#endif
