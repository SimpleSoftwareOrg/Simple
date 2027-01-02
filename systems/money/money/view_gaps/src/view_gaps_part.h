#ifndef SYSTEMS_MONEY_MONEY_VIEW_GAPS_SRC_VIEW_GAPS_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_GAPS_SRC_VIEW_GAPS_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum {
    VIEW_GAPS_FIRST_MAX = 3,
    VIEW_GAPS_MONTH_BITS = 31,
    VIEW_GAPS_UNIT_NONE = 0,
    VIEW_GAPS_UNIT_HOURS = 1,
    VIEW_GAPS_UNIT_PEOPLE = 2
};

enum {
    VIEW_GAPS_SHAPE_ROOT = 1,
    VIEW_GAPS_SHAPE_FIRST = 2,
    VIEW_GAPS_SHAPE_FIELDS = 3
};

enum {
    VIEW_GAPS_KEY_ID = 1,
    VIEW_GAPS_KEY_KIND,
    VIEW_GAPS_KEY_NAME,
    VIEW_GAPS_KEY_NIGHTS,
    VIEW_GAPS_KEY_FIRST_DAY,
    VIEW_GAPS_KEY_LAST_DAY,
    VIEW_GAPS_KEY_SAME_DAYS,
    VIEW_GAPS_KEY_EACH_CENTS,
    VIEW_GAPS_KEY_EACH_HUNDREDTHS,
    VIEW_GAPS_KEY_TOGETHER_CENTS,
    VIEW_GAPS_KEY_SINCE_DAY,
    VIEW_GAPS_KEY_SUGGESTED,
    VIEW_GAPS_KEY_UNIT,
    VIEW_GAPS_KEY_MONTH_DAY,
    VIEW_GAPS_KEY_PLACE,
    VIEW_GAPS_KEY_OF_COUNT,
    VIEW_GAPS_KEY_MISSING,
    VIEW_GAPS_KEY_TO_GAPS,
    VIEW_GAPS_KEY_TO_MONTH,
    VIEW_GAPS_KEY_VAT_KNOWN,
    VIEW_GAPS_KEY_PER,
    VIEW_GAPS_KEY_ENTRIES,
    VIEW_GAPS_KEY_INCOME,
    VIEW_GAPS_KEY_LABEL = 2,
    VIEW_GAPS_KEY_FIELD_UNIT = 3,
    VIEW_GAPS_KEY_NUMBER = 4,
    VIEW_GAPS_KEY_AMOUNT = 5,
    VIEW_GAPS_KEY_ASKS_VAT = 6,
    VIEW_GAPS_KEY_VAT = 7,
    VIEW_GAPS_KEY_HINT = 8
};

typedef struct view_gaps_span {
    int32_t first_day;
    int32_t last_day;
    uint32_t count;
    bool same_days;
    uint8_t reserved[3];
} view_gaps_span;

__attribute__((warn_unused_result)) uint32_t view_gaps_count(const costs_gaps *gaps);
__attribute__((warn_unused_result)) core_str_t view_gaps_key(const costs_gap *gap);
__attribute__((warn_unused_result)) view_gaps_span view_gaps_measure(const view_gaps_sheet_read *read, const costs_gap *gap);
__attribute__((warn_unused_result)) uint8_t view_gaps_unit_of(const costs_book *book, const costs_gap *gap);

void view_gaps_put_words(rows *builder, uint8_t key, const char *words);
void view_gaps_put_cents(rows *builder, uint8_t key, int64_t cents);
void view_gaps_put_hundredths(rows *builder, uint8_t key, uint64_t quarters);
void view_gaps_put_switch(rows *builder, uint8_t key, bool holds);
void view_gaps_put_line_name(rows *builder, const costs_book *book, uint8_t key, uint32_t line);
void view_gaps_put_event_name(rows *builder, const money_venue_venue *venue, int32_t day);
void view_gaps_put_month_link(rows *builder, uint8_t key, int32_t first, const char *prefix);
void view_gaps_put_name(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, const view_gaps_span *span);
void view_gaps_put_night_hint(rows *builder, const costs_fit_suggestion *sug, bool fractional, const char *unit_word);
void view_gaps_put_night_start(rows *builder, const costs_fit_ask *ask, const char *unit_word);

#endif
