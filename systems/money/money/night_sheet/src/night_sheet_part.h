#ifndef SYSTEMS_MONEY_MONEY_NIGHT_SHEET_SRC_NIGHT_SHEET_PART_H
#define SYSTEMS_MONEY_MONEY_NIGHT_SHEET_SRC_NIGHT_SHEET_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/night_sheet/night_sheet.h"

enum { NIGHT_SHEET_WORDS_BYTES = 128 };

enum {
    NIGHT_SHEET_ROW_NIGHT = 1,
    NIGHT_SHEET_ROW_TOTAL = 2,
    NIGHT_SHEET_ROW_PART = 3,
    NIGHT_SHEET_ROW_PAID = 4,
    NIGHT_SHEET_ROW_TIP = 5,
    NIGHT_SHEET_ROW_NOTE = 6,
    NIGHT_SHEET_ROW_SHIFT = 7,
    NIGHT_SHEET_ROW_REMAINS = 8
};

enum {
    NIGHT_SHEET_KEY_ID = 1,
    NIGHT_SHEET_KEY_DAY = 2,
    NIGHT_SHEET_KEY_AMOUNT = 3,
    NIGHT_SHEET_KEY_TEXT = 4,
    NIGHT_SHEET_KEY_NAME = 5,
    NIGHT_SHEET_KEY_POSITION = 6,
    NIGHT_SHEET_KEY_PERSON = 7,
    NIGHT_SHEET_KEY_TIME = 8,
    NIGHT_SHEET_KEY_PAY = 9
};

typedef struct night_sheet_tally {
    int64_t pay_cents;
    uint32_t staffed;
    uint32_t unknown;
} night_sheet_tally;

typedef struct night_sheet_line {
    core_buf_t out;
    char place[NIGHT_SHEET_WORDS_BYTES];
} night_sheet_line;

void night_sheet_take_event(rows *builder, const money_venue_venue *venue, const money_venue_shifts_event *event,
                            night_sheet_tally *tally);
bool night_sheet_night_known(int32_t night);
int64_t night_sheet_add(int64_t left, int64_t right);
int64_t night_sheet_subtract(int64_t left, int64_t right);
int64_t night_sheet_income_of(const money_sales_shared_night *record);
const money_sales_shared_night *night_sheet_record(const money_sales_shared_sales *sales, int32_t night);

void night_sheet_line_open(night_sheet_line *line);
void night_sheet_line_words(night_sheet_line *line, const char *words);
void night_sheet_line_count(night_sheet_line *line, uint64_t count);
void night_sheet_line_money(night_sheet_line *line, int64_t cents);
void night_sheet_line_put(rows *builder, uint8_t key, const night_sheet_line *line);
void night_sheet_put_words(rows *builder, uint8_t key, const char *words);
void night_sheet_put_row(rows *builder, const night_sheet_read *read);
void night_sheet_put_note(rows *builder, const char *words);
void night_sheet_put_named(rows *builder, uint16_t shape, const char *name, int64_t cents);

#endif
