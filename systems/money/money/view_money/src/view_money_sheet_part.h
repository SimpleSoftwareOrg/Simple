#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_SRC_VIEW_MONEY_SHEET_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_SRC_VIEW_MONEY_SHEET_PART_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"

enum { VIEW_MONEY_SHEET_WORDS_BYTES = 128 };

enum {
    VIEW_MONEY_SHEET_ROW_NIGHT = 1,
    VIEW_MONEY_SHEET_ROW_TOTAL = 2,
    VIEW_MONEY_SHEET_ROW_PART = 3,
    VIEW_MONEY_SHEET_ROW_PAID = 4,
    VIEW_MONEY_SHEET_ROW_TIP = 5,
    VIEW_MONEY_SHEET_ROW_NOTE = 6,
    VIEW_MONEY_SHEET_ROW_MORE = 7
};

enum {
    VIEW_MONEY_SHEET_KEY_ID = 1,
    VIEW_MONEY_SHEET_KEY_DAY = 2,
    VIEW_MONEY_SHEET_KEY_AMOUNT = 3,
    VIEW_MONEY_SHEET_KEY_TEXT = 4,
    VIEW_MONEY_SHEET_KEY_NAME = 5,
    VIEW_MONEY_SHEET_KEY_OPEN = 6,
    VIEW_MONEY_SHEET_KEY_WORDS = 7
};

typedef struct view_money_sheet_line {
    core_buf_t out;
    char place[VIEW_MONEY_SHEET_WORDS_BYTES];
} view_money_sheet_line;

void view_money_sheet_line_open(view_money_sheet_line *line);
void view_money_sheet_line_words(view_money_sheet_line *line, const char *words);
void view_money_sheet_line_money(view_money_sheet_line *line, int64_t cents);
void view_money_sheet_line_put(rows *builder, uint16_t shape, const view_money_sheet_line *line);
void view_money_sheet_put_words(rows *builder, uint8_t key, const char *words);
void view_money_sheet_put_note(rows *builder, const char *words);
void view_money_sheet_put_named(rows *builder, uint16_t shape, const char *name, int64_t cents);

#endif
