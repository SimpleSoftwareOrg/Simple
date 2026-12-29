#ifndef SYSTEMS_MONEY_MONEY_VIEW_COSTS_SRC_VIEW_COSTS_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_COSTS_SRC_VIEW_COSTS_PART_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"

enum { VIEW_COSTS_WORDS_BYTES = 160 };

enum {
    VIEW_COSTS_ROW_NIGHT = 1,
    VIEW_COSTS_ROW_GOOD,
    VIEW_COSTS_ROW_LEAD,
    VIEW_COSTS_ROW_WAIT,
    VIEW_COSTS_ROW_SUM,
    VIEW_COSTS_ROW_LAST,
    VIEW_COSTS_ROW_NOTE,
    VIEW_COSTS_ROW_MISSING,
    VIEW_COSTS_ROW_GAP,
    VIEW_COSTS_ROW_LINE,
    VIEW_COSTS_ROW_TOTAL
};

enum {
    VIEW_COSTS_KEY_ID = 1,
    VIEW_COSTS_KEY_DAY,
    VIEW_COSTS_KEY_AMOUNT,
    VIEW_COSTS_KEY_TEXT,
    VIEW_COSTS_KEY_NAME,
    VIEW_COSTS_KEY_ABOUT,
    VIEW_COSTS_KEY_WHY,
    VIEW_COSTS_KEY_HEAD,
    VIEW_COSTS_KEY_HOW
};

typedef struct view_costs_line {
    core_buf_t out;
    char place[VIEW_COSTS_WORDS_BYTES];
} view_costs_line;

void view_costs_open(view_costs_line *line);
void view_costs_say(view_costs_line *line, const char *words);
void view_costs_money(view_costs_line *line, int64_t cents);
void view_costs_count(view_costs_line *line, uint64_t count, const char *one, const char *many);
void view_costs_quarters(view_costs_line *line, uint64_t quarters, const char *one, const char *many);
void view_costs_put(rows *builder, uint8_t key, const view_costs_line *line);
void view_costs_put_words(rows *builder, uint8_t key, const char *words);
void view_costs_put_money(rows *builder, uint8_t key, const char *before, int64_t cents);

__attribute__((warn_unused_result)) uint64_t view_costs_missing_count(const costs_night *night);
void view_costs_fill_left(rows *builder, const view_costs_sheet_read *read);
void view_costs_fill_missing(rows *builder, const view_costs_sheet_read *read);
void view_costs_fill_lines(rows *builder, const view_costs_sheet_read *read);

#endif
